#include "Engine.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float kPi2 = 6.28318530717958647692f;

int clampInt(int value, int low, int high) {
    return std::clamp(value, low, high);
}

float clampFloat(float value, float low, float high) {
    return std::clamp(value, low, high);
}
} // namespace

Engine::Engine(int sampleRate) {
    setSampleRate(sampleRate);
    for (auto &slot : noteSlots_)
        for (auto &step : slot)
            for (auto &value : step) value.store(-1, std::memory_order_relaxed);
    for (auto &step : clipSlots_)
        for (auto &value : step) value.store(-1, std::memory_order_relaxed);
    for (auto &gain : gains_) gain.store(0.85f, std::memory_order_relaxed);
    for (auto &volume : mixerVolumes_) volume.store(0.8f, std::memory_order_relaxed);
}

void Engine::applySong(const Song &song) {
    tempo_.store(clampInt(song.tempo, 40, 240), std::memory_order_relaxed);
    loopSteps_.store(clampInt(song.loopBars * 16, 4, kTimelineSteps),
                     std::memory_order_relaxed);
    mode_.store(song.songMode ? 1 : 0, std::memory_order_relaxed);
    activePattern_.store(clampInt(song.activePattern, 0, song.patternCount - 1),
                         std::memory_order_relaxed);
    mixerTrackCount_.store(clampInt(song.mixerTrackCount, 2, kMaxMixerTracks),
                           std::memory_order_relaxed);

    for (auto &slot : noteSlots_)
        for (auto &step : slot)
            for (auto &value : step) value.store(-1, std::memory_order_relaxed);
    for (auto &step : clipSlots_)
        for (auto &value : step) value.store(-1, std::memory_order_relaxed);

    for (int c = 0; c < kMaxChannels; ++c) {
        const bool exists = c < song.channelCount;
        const auto &channel = song.channels[c];
        instrument_[c].store(exists ? clampInt(channel.instrument, 0, 7) : 0,
                             std::memory_order_relaxed);
        baseNote_[c].store(exists ? clampInt(channel.baseNote, 0, 127) : 60,
                           std::memory_order_relaxed);
        gains_[c].store(exists ? clampFloat(channel.gain, 0.0f, 1.0f) : 0.0f,
                        std::memory_order_relaxed);
        pans_[c].store(exists ? clampFloat(channel.pan, -1.0f, 1.0f) : 0.0f,
                       std::memory_order_relaxed);
        mixerTrack_[c].store(exists ? clampInt(channel.mixerTrack, 1, song.mixerTrackCount - 1)
                                    : kMasterTrack,
                             std::memory_order_relaxed);
        mutes_[c].store(exists && channel.mute, std::memory_order_relaxed);
        solos_[c].store(exists && channel.solo, std::memory_order_relaxed);
    }
    for (int t = 0; t < kMaxMixerTracks; ++t) {
        const bool exists = t < song.mixerTrackCount;
        const auto &track = song.mixer[t];
        mixerVolumes_[t].store(exists ? clampFloat(track.volume, 0.0f, 1.5f) : 0.0f,
                               std::memory_order_relaxed);
        mixerPans_[t].store(exists ? clampFloat(track.pan, -1.0f, 1.0f) : 0.0f,
                            std::memory_order_relaxed);
        mixerMutes_[t].store(exists && track.mute, std::memory_order_relaxed);
        mixerSolos_[t].store(exists && track.solo, std::memory_order_relaxed);
        meterL_[t].store(0.0f, std::memory_order_relaxed);
        meterR_[t].store(0.0f, std::memory_order_relaxed);
    }

    for (int p = 0; p < kMaxPatterns; ++p) {
        const bool exists = p < song.patternCount;
        const auto &pattern = song.patterns[p];
        const int steps = exists ? clampInt(pattern.stepsPerBar, 4, kMaxSteps) : 16;
        stepsPerBar_[p].store(steps, std::memory_order_relaxed);
        swing_[p].store(exists ? clampInt(pattern.swing, 0, 60) : 0,
                        std::memory_order_relaxed);
        const int count = exists ? clampInt(pattern.noteCount, 0, kMaxNotesPerPattern) : 0;
        noteCounts_[p].store(count, std::memory_order_relaxed);

        for (int i = 0; i < count; ++i) {
            const auto &note = pattern.notes[i];
            // Notes are mirrored into a pattern-owned region so two patterns
            // cannot overwrite each other's voice parameters.
            const int index = p * kMaxNotesPerPattern + i;
            noteChannel_[index].store(clampInt(note.channel, 0, song.channelCount - 1),
                                      std::memory_order_relaxed);
            noteStart_[index].store(clampInt(note.start, 0, steps - 1),
                                    std::memory_order_relaxed);
            noteLength_[index].store(clampInt(note.length, 1, steps),
                                     std::memory_order_relaxed);
            notePitch_[index].store(clampInt(note.pitch, 0, 127), std::memory_order_relaxed);
            noteVelocity_[index].store(clampInt(note.velocity, 1, 127),
                                       std::memory_order_relaxed);
            noteProbability_[index].store(clampInt(note.probability, 1, 100),
                                          std::memory_order_relaxed);
            const int start = clampInt(note.start, 0, steps - 1);
            for (int slot = 0; slot < kMaxNotesPerStep; ++slot) {
                if (noteSlots_[p][start][slot].load(std::memory_order_relaxed) < 0) {
                    noteSlots_[p][start][slot].store(index, std::memory_order_relaxed);
                    break;
                }
            }
        }
    }

    const int active = activePattern_.load(std::memory_order_relaxed);
    if (!song.songMode) {
        for (int step = 0; step < kTimelineSteps; ++step)
            clipSlots_[step][0].store(active, std::memory_order_relaxed);
        loopSteps_.store(clampInt(stepsPerBar_[active].load(std::memory_order_relaxed) *
                                      song.loopBars, 4, kTimelineSteps),
                         std::memory_order_relaxed);
    } else {
        for (int i = 0; i < std::min(song.clipCount, kMaxPlaylistClips); ++i) {
            const auto &clip = song.clips[i];
            if (clip.type != int(ClipType::Pattern) || clip.mute) continue;
            if (clip.pattern < 0 || clip.pattern >= song.patternCount) continue;
            const int lastBar = std::min(256, clip.startBar + clip.lengthBars);
            for (int bar = std::max(0, clip.startBar); bar < lastBar; ++bar) {
                for (int beat = 0; beat < 16; ++beat) {
                    const int step = bar * 16 + beat;
                    if (step >= kTimelineSteps) break;
                    bool found = false;
                    int freeSlot = -1;
                    for (int slot = 0; slot < kMaxActivePatternsPerStep; ++slot) {
                        const int value = clipSlots_[step][slot].load(std::memory_order_relaxed);
                        if (value == clip.pattern) {
                            found = true;
                            break;
                        }
                        if (value < 0 && freeSlot < 0) freeSlot = slot;
                    }
                    if (!found && freeSlot >= 0)
                        clipSlots_[step][freeSlot].store(clip.pattern,
                                                         std::memory_order_relaxed);
                }
            }
        }
    }

    int automationClips = 0;
    for (int i = 0; i < kMaxAutomationClips; ++i) autoPointCount_[i].store(0);
    for (int i = 0; i < std::min(song.clipCount, kMaxPlaylistClips); ++i) {
        const auto &clip = song.clips[i];
        if (clip.type != int(ClipType::Automation) || clip.mute ||
            automationClips >= kMaxAutomationClips)
            continue;
        const int index = automationClips++;
        autoType_[index].store(clampInt(clip.automationType, 0, 3),
                               std::memory_order_relaxed);
        autoIndex_[index].store(clip.automationIndex, std::memory_order_relaxed);
        autoStart_[index].store(clip.startBar * kTimelineStepsPerBar,
                                std::memory_order_relaxed);
        autoLength_[index].store(clip.lengthBars * kTimelineStepsPerBar,
                                 std::memory_order_relaxed);
        for (int point = 0; point < std::min(clip.automationPointCount,
                                             kMaxAutomationPoints); ++point) {
            const int slot = index * kMaxAutomationPoints + point;
            autoPointStep_[slot].store(clip.automationPoints[point].step,
                                       std::memory_order_relaxed);
            autoPointValue_[slot].store(clip.automationPoints[point].value,
                                        std::memory_order_relaxed);
        }
        autoPointCount_[index].store(clip.automationPointCount,
                                     std::memory_order_relaxed);
    }
    autoClipCount_.store(automationClips, std::memory_order_relaxed);
}

float Engine::automationValue(int clip, int stepWithin) const {
    const int count = autoPointCount_[clip].load(std::memory_order_relaxed);
    if (count <= 0) return -1.0f;
    const int base = clip * kMaxAutomationPoints;
    const auto valueAt = [this, base](int point) {
        return float(autoPointValue_[base + point].load(std::memory_order_relaxed));
    };
    if (stepWithin <= autoPointStep_[base].load(std::memory_order_relaxed))
        return valueAt(0);
    for (int point = 0; point < count - 1; ++point) {
        const int leftStep = autoPointStep_[base + point].load(std::memory_order_relaxed);
        const int rightStep = autoPointStep_[base + point + 1].load(std::memory_order_relaxed);
        if (stepWithin > rightStep) continue;
        const float span = float(std::max(1, rightStep - leftStep));
        const float mix = float(stepWithin - leftStep) / span;
        return valueAt(point) * (1.0f - mix) + valueAt(point + 1) * mix;
    }
    return valueAt(count - 1);
}

void Engine::setSampleRate(int sampleRate) {
    sampleRate_.store(clampInt(sampleRate, 8000, 192000), std::memory_order_relaxed);
}

void Engine::setPlaying(bool playing) {
    if (playing && !playing_.exchange(true, std::memory_order_relaxed))
        rewind_.store(true, std::memory_order_relaxed);
    if (!playing) rewind();
}

void Engine::rewind() {
    position_.store(0, std::memory_order_relaxed);
    rewind_.store(true, std::memory_order_relaxed);
}

float Engine::meter(int track) const {
    if (track < 0 || track >= kMaxMixerTracks) return 0.0f;
    return std::max(meterL_[track].load(std::memory_order_relaxed),
                    meterR_[track].load(std::memory_order_relaxed));
}

float Engine::noiseAt(int channel, int frame) {
    if (frame < 0) return 0.0f;
    uint32_t x = uint32_t(frame) * 747796405u + uint32_t(channel + 1) * 2891336453u;
    x = ((x >> ((x >> 28u) + 4u)) ^ x) * 277803737u;
    return float((x >> 9u) & 0xffffu) / 32768.0f - 1.0f;
}

float Engine::voice(int instrument, int pitch, int ageFrames, int velocity,
                    int lengthFrames, int sampleRate) {
    if (ageFrames < 0 || velocity < 1) return 0.0f;
    const float t = float(ageFrames) / float(sampleRate);
    const float amplitude = float(velocity) / 127.0f;
    const float frequency = 440.0f * std::pow(2.0f, float(pitch - 69) / 12.0f);
    const float phase = kPi2 * frequency * t;
    const float release = clampFloat(float(lengthFrames - ageFrames) /
                                     std::max(1, sampleRate / 50), 0.0f, 1.0f);
    const float noise = noiseAt(pitch, ageFrames) - noiseAt(pitch, ageFrames - 1);

    switch (InstrumentType(instrument)) {
    case InstrumentType::Kick: {
        if (t > 0.55f) return 0.0f;
        const float drop = 900.0f * (1.0f - std::exp(-t * 30.0f)) / 30.0f;
        const float body = std::sin(kPi2 * (48.0f * t + drop)) * std::exp(-t * 15.0f);
        const float click = noiseAt(pitch, ageFrames) * std::exp(-t * 220.0f) * 0.12f;
        return amplitude * 0.95f * (body + click);
    }
    case InstrumentType::Snare: {
        if (t > 0.35f) return 0.0f;
        const float body = std::sin(kPi2 * 190.0f * t) * 0.35f;
        return amplitude * 0.62f * (noise * 0.85f + body) * std::exp(-t * 22.0f);
    }
    case InstrumentType::ClosedHat:
        if (t > 0.14f) return 0.0f;
        return amplitude * 0.32f * noise * std::exp(-t * 68.0f);
    case InstrumentType::OpenHat:
        if (t > 0.65f) return 0.0f;
        return amplitude * 0.30f * noise * std::exp(-t * 13.0f);
    case InstrumentType::Subtractive: {
        const float envelope = std::min(1.0f, t * 180.0f) * std::exp(-t * 2.2f) * release;
        const float saw = 2.0f * std::fmod(frequency * t, 1.0f) - 1.0f;
        return amplitude * 0.32f * envelope * (std::sin(phase) * 0.7f + saw * 0.3f);
    }
    case InstrumentType::FM: {
        const float envelope = std::min(1.0f, t * 220.0f) * std::exp(-t * 2.8f) * release;
        const float modulator = 3.0f * std::sin(phase * 2.0f) * std::exp(-t * 4.0f);
        return amplitude * 0.30f * envelope * std::sin(phase + modulator);
    }
    case InstrumentType::Additive: {
        float value = 0.0f;
        for (int harmonic = 1; harmonic <= 4; ++harmonic)
            value += std::sin(phase * harmonic) / float(harmonic * harmonic);
        const float envelope = std::min(1.0f, t * 200.0f) * std::exp(-t * 2.0f) * release;
        return amplitude * 0.26f * envelope * value;
    }
    case InstrumentType::Bass: {
        const float envelope = std::min(1.0f, t * 260.0f) * std::exp(-t * 1.6f) * release;
        const float square = std::sin(phase) >= 0.0f ? 1.0f : -1.0f;
        const float sub = std::sin(phase * 0.5f);
        return amplitude * 0.30f * envelope * (square * 0.35f + sub * 0.65f);
    }
    }
    return 0.0f;
}

bool Engine::probabilityPasses(int pattern, int note, int step, int percent) {
    if (percent >= 100) return true;
    uint32_t x = uint32_t(pattern + 1) * 2654435761u ^
                 uint32_t(note + 1) * 2246822519u ^
                 uint32_t(step + 1) * 3266489917u;
    x ^= x >> 16u;
    return int(x % 100u) < percent;
}

void Engine::render(float *interleaved, int frames) {
    if (frames <= 0 || !interleaved) return;

    const int sampleRate = sampleRate_.load(std::memory_order_relaxed);
    const int bpm = clampInt(tempo_.load(std::memory_order_relaxed), 40, 240);
    const int loop = clampInt(loopSteps_.load(std::memory_order_relaxed), 4, kTimelineSteps);
    const bool playing = playing_.load(std::memory_order_relaxed);
    const int mixerTracks = clampInt(mixerTrackCount_.load(std::memory_order_relaxed),
                                     2, kMaxMixerTracks);

    bool anySolo = false;
    float channelGain[kMaxChannels]{};
    float channelPan[kMaxChannels]{};
    bool channelAudible[kMaxChannels]{};
    int channelTrack[kMaxChannels]{};
    int instrument[kMaxChannels]{};
    for (int c = 0; c < kMaxChannels; ++c)
        anySolo = anySolo || solos_[c].load(std::memory_order_relaxed);
    for (int c = 0; c < kMaxChannels; ++c) {
        const bool audible = !mutes_[c].load(std::memory_order_relaxed) &&
                             (!anySolo || solos_[c].load(std::memory_order_relaxed));
        channelAudible[c] = audible;
        channelGain[c] = audible ? gains_[c].load(std::memory_order_relaxed) : 0.0f;
        channelPan[c] = pans_[c].load(std::memory_order_relaxed);
        channelTrack[c] = clampInt(mixerTrack_[c].load(std::memory_order_relaxed),
                                   1, mixerTracks - 1);
        instrument[c] = instrument_[c].load(std::memory_order_relaxed);
    }

    bool mixerSolo = false;
    float mixerVolume[kMaxMixerTracks]{};
    float mixerPan[kMaxMixerTracks]{};
    bool mixerAudible[kMaxMixerTracks]{};
    for (int t = 1; t < mixerTracks; ++t)
        mixerSolo = mixerSolo || mixerSolos_[t].load(std::memory_order_relaxed);
    for (int t = 0; t < mixerTracks; ++t) {
        mixerAudible[t] = !mixerMutes_[t].load(std::memory_order_relaxed) &&
                          (t == kMasterTrack || !mixerSolo ||
                           mixerSolos_[t].load(std::memory_order_relaxed));
        mixerVolume[t] = mixerAudible[t]
                             ? mixerVolumes_[t].load(std::memory_order_relaxed) : 0.0f;
        mixerPan[t] = mixerPans_[t].load(std::memory_order_relaxed);
    }

    // Working copies refreshed at step boundaries from the base values above
    // plus any active automation clips. Both arrays are render-thread-owned.
    float workChannelGain[kMaxChannels]{};
    float workChannelPan[kMaxChannels]{};
    float workMixerVolume[kMaxMixerTracks]{};
    float workMixerPan[kMaxMixerTracks]{};

    int position = position_.load(std::memory_order_relaxed);
    const double stepFrames = double(sampleRate) * 15.0 / double(bpm);
    const double increment = 1.0 / stepFrames;
    double phase = phase_;
    if (rewind_.exchange(false, std::memory_order_relaxed)) {
        phase = 0.0;
        position = 0;
        position_.store(0, std::memory_order_relaxed);
    }

    int lastAutomationStep = -1;
    for (int frame = 0; frame < frames; ++frame) {
        float channelSample[kMaxChannels]{};
        if (playing) {
            const int timelineStep = position % loop;
            if (timelineStep != lastAutomationStep) {
                lastAutomationStep = timelineStep;
                for (int c = 0; c < kMaxChannels; ++c) {
                    workChannelGain[c] = channelGain[c];
                    workChannelPan[c] = channelPan[c];
                }
                for (int t = 0; t < kMaxMixerTracks; ++t) {
                    workMixerVolume[t] = mixerVolume[t];
                    workMixerPan[t] = mixerPan[t];
                }
                const int automationClips = autoClipCount_.load(std::memory_order_relaxed);
                for (int clip = 0; clip < automationClips; ++clip) {
                    const int start = autoStart_[clip].load(std::memory_order_relaxed);
                    const int length = autoLength_[clip].load(std::memory_order_relaxed);
                    if (timelineStep < start || timelineStep >= start + length) continue;
                    const float value = automationValue(clip, timelineStep - start);
                    if (value < 0.0f) continue;
                    const int target = autoIndex_[clip].load(std::memory_order_relaxed);
                    switch (autoType_[clip].load(std::memory_order_relaxed)) {
                    case int(AutomationTarget::MixerVolume):
                        if (target >= 0 && target < mixerTracks)
                            workMixerVolume[target] = mixerAudible[target]
                                                          ? value / 100.0f * 1.5f : 0.0f;
                        break;
                    case int(AutomationTarget::MixerPan):
                        if (target >= 0 && target < mixerTracks)
                            workMixerPan[target] = value / 100.0f * 2.0f - 1.0f;
                        break;
                    case int(AutomationTarget::ChannelGain):
                        if (target >= 0 && target < kMaxChannels)
                            workChannelGain[target] = channelAudible[target]
                                                          ? value / 100.0f : 0.0f;
                        break;
                    case int(AutomationTarget::ChannelPan):
                        if (target >= 0 && target < kMaxChannels)
                            workChannelPan[target] = value / 100.0f * 2.0f - 1.0f;
                        break;
                    }
                }
            }
            for (int slot = 0; slot < kMaxActivePatternsPerStep; ++slot) {
                const int pattern = clipSlots_[timelineStep][slot].load(std::memory_order_relaxed);
                if (pattern < 0 || pattern >= kMaxPatterns) continue;
                const int steps = clampInt(stepsPerBar_[pattern].load(std::memory_order_relaxed),
                                           4, kMaxSteps);
                const int swing = clampInt(swing_[pattern].load(std::memory_order_relaxed),
                                           0, 60);
                const int patternStep = timelineStep % steps;
                const double swingOffset = (patternStep % 2 == 1 && swing > 0)
                                               ? stepFrames * double(swing) / 200.0 : 0.0;
                for (int back = 0; back < 8; ++back) {
                    const int noteStep = (patternStep - back + steps) % steps;
                    for (int noteSlot = 0; noteSlot < kMaxNotesPerStep; ++noteSlot) {
                        const int index = noteSlots_[pattern][noteStep][noteSlot]
                                              .load(std::memory_order_relaxed);
                        if (index < 0 || index >= kMaxTotalNotes) continue;
                        if (noteStart_[index].load(std::memory_order_relaxed) != noteStep ||
                            back >= noteLength_[index].load(std::memory_order_relaxed))
                            continue;
                        const int percent = noteProbability_[index].load(std::memory_order_relaxed);
                        if (!probabilityPasses(pattern, index, noteStep, percent)) continue;
                        const int age = int((double(back) + phase) * stepFrames - swingOffset);
                        if (age < 0) continue;
                        const int channel = clampInt(
                            noteChannel_[index].load(std::memory_order_relaxed), 0,
                            kMaxChannels - 1);
                        if (workChannelGain[channel] == 0.0f) continue;
                        const int pitch = notePitch_[index].load(std::memory_order_relaxed);
                        const int velocity = noteVelocity_[index].load(std::memory_order_relaxed);
                        const int lengthFrames = int(double(
                            noteLength_[index].load(std::memory_order_relaxed)) * stepFrames);
                        channelSample[channel] += voice(instrument[channel], pitch, age,
                                                        velocity, lengthFrames, sampleRate);
                    }
                }
            }
        }

        float trackL[kMaxMixerTracks]{};
        float trackR[kMaxMixerTracks]{};
        for (int c = 0; c < kMaxChannels; ++c) {
            const float value = channelSample[c] * workChannelGain[c];
            if (value == 0.0f) continue;
            const int track = channelTrack[c];
            const float pan = workChannelPan[c];
            trackL[track] += value * (1.0f - pan * 0.5f);
            trackR[track] += value * (1.0f + pan * 0.5f);
        }

        float left = 0.0f;
        float right = 0.0f;
        for (int t = 1; t < mixerTracks; ++t) {
            const float gain = workMixerVolume[t];
            const float pan = workMixerPan[t];
            const float l = trackL[t] * gain * (1.0f - pan * 0.5f);
            const float r = trackR[t] * gain * (1.0f + pan * 0.5f);
            left += l;
            right += r;
            meterL_[t].store(clampFloat(std::max(meterL_[t].load(std::memory_order_relaxed) *
                                                     0.995f, std::fabs(l)), 0.0f, 1.0f),
                             std::memory_order_relaxed);
            meterR_[t].store(clampFloat(std::max(meterR_[t].load(std::memory_order_relaxed) *
                                                     0.995f, std::fabs(r)), 0.0f, 1.0f),
                             std::memory_order_relaxed);
        }
        left += trackL[kMasterTrack];
        right += trackR[kMasterTrack];
        left *= workMixerVolume[kMasterTrack] * (1.0f - workMixerPan[kMasterTrack] * 0.5f);
        right *= workMixerVolume[kMasterTrack] * (1.0f + workMixerPan[kMasterTrack] * 0.5f);
        meterL_[kMasterTrack].store(clampFloat(std::fabs(left), 0.0f, 1.0f),
                                    std::memory_order_relaxed);
        meterR_[kMasterTrack].store(clampFloat(std::fabs(right), 0.0f, 1.0f),
                                    std::memory_order_relaxed);

        interleaved[frame * 2] = clampFloat(left, -1.0f, 1.0f);
        interleaved[frame * 2 + 1] = clampFloat(right, -1.0f, 1.0f);

        if (playing) {
            phase += increment;
            while (phase >= 1.0) {
                phase -= 1.0;
                position = (position + 1) % loop;
                position_.store(position, std::memory_order_relaxed);
            }
        }
    }
    phase_ = phase;
}
