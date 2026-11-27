#include "AppBackend.h"

#include "audio/WavExporter.h"
#include "core/Project.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
float clampFloat(double value, float low, float high) {
    return float(std::clamp(value, double(low), double(high)));
}

int clampInt(int value, int low, int high) {
    return std::clamp(value, low, high);
}
} // namespace

AppBackend::AppBackend(QObject *parent)
    : QObject(parent), engine_(48000), output_(engine_) {
    audioDisabled_ = qEnvironmentVariableIsSet("SLBEAT_NO_AUDIO");
    connect(&output_, &PipeWireOutput::outputStateChanged, this,
            [this](const QString &state, bool usable) {
                setStatus(usable ? QStringLiteral("PipeWire: %1").arg(state)
                                 : QStringLiteral("Audio problem: %1").arg(state));
                emit outputChanged();
            });

    if (audioDisabled_) {
        setStatus(QStringLiteral("Audio disabled for automated GUI checks; transport is silent."));
    } else {
        QString error;
        if (output_.start(48000, &error))
            setStatus(QStringLiteral("Starting PipeWire playback stream…"));
        else
            setStatus(QStringLiteral("Audio unavailable: %1").arg(error));
    }

    playheadTimer_.setInterval(40);
    connect(&playheadTimer_, &QTimer::timeout, this, [this] {
        const int position = engine_.position();
        if (position != lastPlayhead_) {
            lastPlayhead_ = position;
            emit playheadChanged();
        }
    });
    playheadTimer_.start();

    meterTimer_.setInterval(90);
    connect(&meterTimer_, &QTimer::timeout, this, [this] {
        if (engine_.playing()) emit changed();
    });
    meterTimer_.start();

    applyAudio();
    checkRecovery();
}

AppBackend::~AppBackend() {
    engine_.setPlaying(false);
}

void AppBackend::setStatus(const QString &text) {
    if (status_ == text) return;
    status_ = text;
    emit statusChanged();
}

void AppBackend::markDirty() {
    if (!dirty_) {
        dirty_ = true;
        emit dirtyChanged();
    }
}

void AppBackend::pushUndo() {
    undo_.push_back(song_);
    if (undo_.size() > 40) undo_.erase(undo_.begin());
    redo_.clear();
    emit historyChanged();
}

void AppBackend::applyAudio() {
    engine_.applySong(song_);
}

void AppBackend::applySong(const Song &song) {
    song_ = song;
    applyAudio();
    emit changed();
    emit playheadChanged();
}

int AppBackend::noteAt(int channel, int step) const {
    if (!validChannel(channel) || step < 0 || step >= stepsPerBar()) return -1;
    const auto &pattern = song_.patterns[song_.activePattern];
    for (int i = 0; i < pattern.noteCount; ++i) {
        const auto &note = pattern.notes[i];
        if (note.channel == channel && note.start == step) return i;
    }
    return -1;
}

bool AppBackend::stepOn(int channel, int step) const {
    return noteAt(channel, step) >= 0;
}

int AppBackend::velocity(int channel, int step) const {
    const int index = noteAt(channel, step);
    return index < 0 ? 0 : song_.patterns[song_.activePattern].notes[index].velocity;
}

QString AppBackend::channelName(int channel) const {
    return validChannel(channel) ? song_.channels[channel].name : QString();
}

double AppBackend::channelGain(int channel) const {
    return validChannel(channel) ? double(song_.channels[channel].gain) : 0.0;
}

double AppBackend::channelPan(int channel) const {
    return validChannel(channel) ? double(song_.channels[channel].pan) : 0.0;
}

bool AppBackend::channelMute(int channel) const {
    return validChannel(channel) && song_.channels[channel].mute;
}

bool AppBackend::channelSolo(int channel) const {
    return validChannel(channel) && song_.channels[channel].solo;
}

int AppBackend::channelInstrument(int channel) const {
    return validChannel(channel) ? song_.channels[channel].instrument : -1;
}

int AppBackend::channelMixerTrack(int channel) const {
    return validChannel(channel) ? song_.channels[channel].mixerTrack : -1;
}

int AppBackend::channelBaseNote(int channel) const {
    return validChannel(channel) ? song_.channels[channel].baseNote : -1;
}

QString AppBackend::patternName(int pattern) const {
    return validPattern(pattern) ? song_.patterns[pattern].name : QString();
}

int AppBackend::patternSteps(int pattern) const {
    return validPattern(pattern) ? song_.patterns[pattern].stepsPerBar : 0;
}

int AppBackend::patternSwing(int pattern) const {
    return validPattern(pattern) ? song_.patterns[pattern].swing : 0;
}

int AppBackend::noteCount() const {
    return validPattern(song_.activePattern) ? song_.patterns[song_.activePattern].noteCount : 0;
}

int AppBackend::noteChannel(int index) const {
    return index >= 0 && index < noteCount()
               ? song_.patterns[song_.activePattern].notes[index].channel : -1;
}

int AppBackend::noteStart(int index) const {
    return index >= 0 && index < noteCount()
               ? song_.patterns[song_.activePattern].notes[index].start : -1;
}

int AppBackend::noteLength(int index) const {
    return index >= 0 && index < noteCount()
               ? song_.patterns[song_.activePattern].notes[index].length : 0;
}

int AppBackend::notePitch(int index) const {
    return index >= 0 && index < noteCount()
               ? song_.patterns[song_.activePattern].notes[index].pitch : -1;
}

int AppBackend::noteVelocity(int index) const {
    return index >= 0 && index < noteCount()
               ? song_.patterns[song_.activePattern].notes[index].velocity : 0;
}

int AppBackend::noteProbability(int index) const {
    return index >= 0 && index < noteCount()
               ? song_.patterns[song_.activePattern].notes[index].probability : 0;
}

int AppBackend::clipCount() const { return song_.clipCount; }

int AppBackend::clipTrack(int index) const {
    return validClip(index) ? song_.clips[index].track : -1;
}

int AppBackend::clipType(int index) const {
    return validClip(index) ? song_.clips[index].type : -1;
}

int AppBackend::clipPattern(int index) const {
    return validClip(index) ? song_.clips[index].pattern : -1;
}

int AppBackend::clipStartBar(int index) const {
    return validClip(index) ? song_.clips[index].startBar : -1;
}

int AppBackend::clipLengthBars(int index) const {
    return validClip(index) ? song_.clips[index].lengthBars : 0;
}

int AppBackend::clipColor(int index) const {
    return validClip(index) ? song_.clips[index].color : 0;
}

bool AppBackend::clipMute(int index) const {
    return validClip(index) && song_.clips[index].mute;
}

QString AppBackend::mixerName(int track) const {
    return validMixerTrack(track) ? song_.mixer[track].name : QString();
}

double AppBackend::mixerVolume(int track) const {
    return validMixerTrack(track) ? double(song_.mixer[track].volume) : 0.0;
}

double AppBackend::mixerPan(int track) const {
    return validMixerTrack(track) ? double(song_.mixer[track].pan) : 0.0;
}

bool AppBackend::mixerMute(int track) const {
    return validMixerTrack(track) && song_.mixer[track].mute;
}

bool AppBackend::mixerSolo(int track) const {
    return validMixerTrack(track) && song_.mixer[track].solo;
}

double AppBackend::meter(int track) const {
    return double(engine_.meter(track));
}

bool AppBackend::fileExists(const QUrl &url) const {
    const QString path = url.toLocalFile();
    return !path.isEmpty() && QFile::exists(path);
}

void AppBackend::toggleStep(int channel, int step) {
    if (!validChannel(channel) || step < 0 || step >= stepsPerBar()) return;
    pushUndo();
    auto &pattern = song_.patterns[song_.activePattern];
    const int index = noteAt(channel, step);
    if (index >= 0) {
        for (int i = index + 1; i < pattern.noteCount; ++i)
            pattern.notes[i - 1] = pattern.notes[i];
        --pattern.noteCount;
    } else if (pattern.noteCount < kMaxNotesPerPattern) {
        auto &note = pattern.notes[pattern.noteCount++];
        note.channel = channel;
        note.start = step;
        note.length = 1;
        note.pitch = song_.channels[channel].baseNote;
        note.velocity = 96;
        note.probability = 100;
    }
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::setStepVelocity(int channel, int step, int value) {
    const int index = noteAt(channel, step);
    if (index < 0) return;
    setNoteVelocity(index, value);
}

bool AppBackend::addNote(int channel, int start, int length, int pitch, int velocity) {
    if (!validChannel(channel) || !validPattern(song_.activePattern)) return false;
    const int steps = stepsPerBar();
    if (start < 0 || start >= steps || length < 1 || start + length > steps ||
        pitch < 0 || pitch > 127 || velocity < 1 || velocity > 127)
        return false;
    pushUndo();
    auto &pattern = song_.patterns[song_.activePattern];
    int index = noteAt(channel, start);
    if (index < 0 && pattern.noteCount >= kMaxNotesPerPattern) {
        undo_.pop_back();
        emit historyChanged();
        return false;
    }
    if (index < 0) index = pattern.noteCount++;
    auto &note = pattern.notes[index];
    note.channel = channel;
    note.start = start;
    note.length = length;
    note.pitch = pitch;
    note.velocity = quint8(velocity);
    note.probability = 100;
    applyAudio();
    markDirty();
    emit changed();
    return true;
}

void AppBackend::removeNote(int index) {
    if (index < 0 || index >= noteCount()) return;
    pushUndo();
    auto &pattern = song_.patterns[song_.activePattern];
    for (int i = index + 1; i < pattern.noteCount; ++i)
        pattern.notes[i - 1] = pattern.notes[i];
    --pattern.noteCount;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::setNotePitch(int index, int pitch) {
    if (index < 0 || index >= noteCount() || pitch < 0 || pitch > 127) return;
    auto &note = song_.patterns[song_.activePattern].notes[index];
    if (note.pitch == pitch) return;
    pushUndo();
    note.pitch = pitch;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::setNoteLength(int index, int length) {
    if (index < 0 || index >= noteCount()) return;
    auto &note = song_.patterns[song_.activePattern].notes[index];
    const int clamped = clampInt(length, 1, stepsPerBar() - note.start);
    if (note.length == clamped) return;
    pushUndo();
    note.length = clamped;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::setNoteVelocity(int index, int value) {
    if (index < 0 || index >= noteCount()) return;
    auto &note = song_.patterns[song_.activePattern].notes[index];
    const auto clamped = quint8(clampInt(value, 1, 127));
    if (note.velocity == clamped) return;
    pushUndo();
    note.velocity = clamped;
    applyAudio();
    markDirty();
    emit changed();
}

bool AppBackend::addChannel() {
    if (song_.channelCount >= kMaxChannels) return false;
    pushUndo();
    const int index = song_.channelCount++;
    if (song_.channelCount >= song_.mixerTrackCount &&
        song_.mixerTrackCount < kMaxMixerTracks) {
        const int track = song_.mixerTrackCount++;
        song_.mixer[track].name = QStringLiteral("Insert %1").arg(track);
    }
    auto &channel = song_.channels[index];
    channel = ChannelState{};
    channel.name = defaultChannelName(index);
    channel.instrument = int(InstrumentType::Subtractive);
    channel.baseNote = 60;
    channel.mixerTrack = std::min(index + 1, song_.mixerTrackCount - 1);
    channel.pan = (index % 2 == 0) ? -0.12f : 0.12f;
    channel.color = index % 8;
    applyAudio();
    markDirty();
    emit changed();
    return true;
}

void AppBackend::removeChannel(int channel) {
    if (!validChannel(channel) || song_.channelCount <= 1) return;
    pushUndo();
    for (int i = channel + 1; i < song_.channelCount; ++i)
        song_.channels[i - 1] = song_.channels[i];
    --song_.channelCount;
    for (int p = 0; p < song_.patternCount; ++p) {
        auto &pattern = song_.patterns[p];
        int kept = 0;
        for (int i = 0; i < pattern.noteCount; ++i) {
            auto note = pattern.notes[i];
            if (note.channel == channel) continue;
            if (note.channel > channel) --note.channel;
            pattern.notes[kept++] = note;
        }
        pattern.noteCount = kept;
    }
    for (int i = 0; i < song_.channelCount; ++i)
        song_.channels[i].mixerTrack = std::min(i + 1, song_.mixerTrackCount - 1);
    for (int i = 0; i < song_.clipCount; ++i) {
        auto &clip = song_.clips[i];
        if (clip.type != int(ClipType::Automation) ||
            clip.automationType < int(AutomationTarget::ChannelGain))
            continue;
        if (clip.automationIndex == channel)
            clip.automationIndex = std::min(channel, song_.channelCount - 1);
        else if (clip.automationIndex > channel)
            --clip.automationIndex;
    }
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::renameChannel(int channel, const QString &name) {
    if (!validChannel(channel) || name.isEmpty() || name.size() > 64) return;
    if (song_.channels[channel].name == name) return;
    pushUndo();
    song_.channels[channel].name = name;
    markDirty();
    emit changed();
}

void AppBackend::setChannelGain(int channel, double value) {
    if (!validChannel(channel) || !std::isfinite(value)) return;
    const auto clamped = clampFloat(value, 0.0f, 1.0f);
    if (song_.channels[channel].gain == clamped) return;
    const bool continuingEdit = gainEditChannel_ == channel &&
                                lastGainChange_.isValid() && lastGainChange_.elapsed() < 800;
    if (!continuingEdit) pushUndo();
    gainEditChannel_ = channel;
    lastGainChange_.restart();
    song_.channels[channel].gain = clamped;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::setChannelPan(int channel, double value) {
    if (!validChannel(channel) || !std::isfinite(value)) return;
    const auto clamped = clampFloat(value, -1.0f, 1.0f);
    if (song_.channels[channel].pan == clamped) return;
    pushUndo();
    song_.channels[channel].pan = clamped;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::toggleMute(int channel) {
    if (!validChannel(channel)) return;
    pushUndo();
    song_.channels[channel].mute = !song_.channels[channel].mute;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::toggleSolo(int channel) {
    if (!validChannel(channel)) return;
    pushUndo();
    song_.channels[channel].solo = !song_.channels[channel].solo;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::setChannelInstrument(int channel, int instrument) {
    if (!validChannel(channel) || instrument < 0 ||
        instrument > int(InstrumentType::Bass))
        return;
    if (song_.channels[channel].instrument == instrument) return;
    pushUndo();
    song_.channels[channel].instrument = instrument;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::setChannelMixerTrack(int channel, int track) {
    if (!validChannel(channel) || track < 1 || track >= song_.mixerTrackCount) return;
    if (song_.channels[channel].mixerTrack == track) return;
    pushUndo();
    song_.channels[channel].mixerTrack = track;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::setChannelBaseNote(int channel, int pitch) {
    if (!validChannel(channel) || pitch < 0 || pitch > 127) return;
    if (song_.channels[channel].baseNote == pitch) return;
    pushUndo();
    song_.channels[channel].baseNote = pitch;
    markDirty();
    emit changed();
}

bool AppBackend::addPattern() {
    if (song_.patternCount >= kMaxPatterns) return false;
    pushUndo();
    const int index = song_.patternCount++;
    song_.patterns[index] = PatternState{};
    song_.patterns[index].name = QStringLiteral("Pattern %1").arg(index + 1);
    song_.patterns[index].stepsPerBar = stepsPerBar();
    song_.activePattern = index;
    applyAudio();
    markDirty();
    emit changed();
    return true;
}

bool AppBackend::duplicatePattern() {
    if (song_.patternCount >= kMaxPatterns) return false;
    pushUndo();
    const int index = song_.patternCount++;
    song_.patterns[index] = song_.patterns[song_.activePattern];
    song_.patterns[index].name = QStringLiteral("%1 copy").arg(
        song_.patterns[song_.activePattern].name);
    song_.activePattern = index;
    applyAudio();
    markDirty();
    emit changed();
    return true;
}

void AppBackend::selectPattern(int pattern) {
    if (!validPattern(pattern) || song_.activePattern == pattern) return;
    pushUndo();
    song_.activePattern = pattern;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::renamePattern(int pattern, const QString &name) {
    if (!validPattern(pattern) || name.isEmpty() || name.size() > 64) return;
    if (song_.patterns[pattern].name == name) return;
    pushUndo();
    song_.patterns[pattern].name = name;
    markDirty();
    emit changed();
}

void AppBackend::setStepsPerBar(int steps) {
    const int clamped = clampInt(steps, 4, kMaxSteps);
    const int aligned = std::max(4, clamped - clamped % 4);
    auto &pattern = song_.patterns[song_.activePattern];
    if (pattern.stepsPerBar == aligned) return;
    pushUndo();
    pattern.stepsPerBar = aligned;
    int kept = 0;
    for (int i = 0; i < pattern.noteCount; ++i) {
        auto note = pattern.notes[i];
        if (note.start >= aligned) continue;
        note.length = std::min(note.length, aligned - note.start);
        pattern.notes[kept++] = note;
    }
    pattern.noteCount = kept;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::setSwing(int value) {
    const int clamped = clampInt(value, 0, 60);
    auto &pattern = song_.patterns[song_.activePattern];
    if (pattern.swing == clamped) return;
    pushUndo();
    pattern.swing = clamped;
    applyAudio();
    markDirty();
    emit changed();
}

bool AppBackend::addClip(int track, int pattern, int startBar, int lengthBars) {
    if (track < 1 || track >= song_.mixerTrackCount || !validPattern(pattern) ||
        startBar < 0 || startBar >= 256 || lengthBars < 1 || startBar + lengthBars > 256 ||
        song_.clipCount >= kMaxPlaylistClips)
        return false;
    for (int i = 0; i < song_.clipCount; ++i) {
        const auto &clip = song_.clips[i];
        if (clip.track == track && clip.startBar == startBar &&
            clip.pattern == pattern && clip.type == int(ClipType::Pattern))
            return false;
    }
    pushUndo();
    auto &clip = song_.clips[song_.clipCount++];
    clip = PlaylistClip{};
    clip.track = track;
    clip.type = int(ClipType::Pattern);
    clip.pattern = pattern;
    clip.startBar = startBar;
    clip.lengthBars = std::min(lengthBars, 256 - startBar);
    clip.color = pattern % 8;
    applyAudio();
    markDirty();
    emit changed();
    return true;
}

bool AppBackend::addAutomationClip(int track, int startBar, int lengthBars,
                                   int targetType, int targetIndex) {
    if (track < 1 || track >= song_.mixerTrackCount || startBar < 0 ||
        startBar >= 256 || lengthBars < 1 || startBar + lengthBars > 256 ||
        song_.clipCount >= kMaxPlaylistClips)
        return false;
    if (targetType < int(AutomationTarget::MixerVolume) ||
        targetType > int(AutomationTarget::ChannelPan))
        return false;
    const bool mixerTarget = targetType <= int(AutomationTarget::MixerPan);
    const int limit = mixerTarget ? song_.mixerTrackCount : song_.channelCount;
    if (targetIndex < 0 || targetIndex >= limit) return false;
    int automationClips = 0;
    for (int i = 0; i < song_.clipCount; ++i)
        if (song_.clips[i].type == int(ClipType::Automation)) ++automationClips;
    if (automationClips >= kMaxAutomationClips) return false;
    for (int i = 0; i < song_.clipCount; ++i) {
        const auto &clip = song_.clips[i];
        if (clip.type == int(ClipType::Automation) && clip.track == track &&
            clip.startBar == startBar && clip.automationType == targetType &&
            clip.automationIndex == targetIndex)
            return false;
    }
    pushUndo();
    auto &clip = song_.clips[song_.clipCount++];
    clip = PlaylistClip{};
    clip.track = track;
    clip.type = int(ClipType::Automation);
    clip.startBar = startBar;
    clip.lengthBars = std::min(lengthBars, 256 - startBar);
    clip.color = 7;
    clip.automationType = targetType;
    clip.automationIndex = targetIndex;

    // Start with a flat curve at the target's current value so a placed clip
    // is immediately usable and does not silently jump to another setting.
    double percent = 50.0;
    switch (targetType) {
    case int(AutomationTarget::MixerVolume):
        percent = mixerVolume(targetIndex) / 1.5 * 100.0;
        break;
    case int(AutomationTarget::MixerPan):
        percent = (mixerPan(targetIndex) + 1.0) * 50.0;
        break;
    case int(AutomationTarget::ChannelGain):
        percent = channelGain(targetIndex) * 100.0;
        break;
    case int(AutomationTarget::ChannelPan):
        percent = (channelPan(targetIndex) + 1.0) * 50.0;
        break;
    }
    const quint8 flat = quint8(clampInt(int(std::lround(percent)), 0, 100));
    clip.automationPointCount = 2;
    clip.automationPoints[0] = {0, flat};
    clip.automationPoints[1] = {clip.lengthBars * kTimelineStepsPerBar - 1, flat};

    applyAudio();
    markDirty();
    emit changed();
    return true;
}

int AppBackend::automationType(int index) const {
    return validClip(index) ? song_.clips[index].automationType : -1;
}

int AppBackend::automationIndex(int index) const {
    return validClip(index) ? song_.clips[index].automationIndex : -1;
}

int AppBackend::automationPointCount(int index) const {
    return validClip(index) ? song_.clips[index].automationPointCount : 0;
}

int AppBackend::automationPointStep(int index, int point) const {
    if (!validClip(index) || point < 0 || point >= automationPointCount(index)) return -1;
    return song_.clips[index].automationPoints[point].step;
}

int AppBackend::automationPointValue(int index, int point) const {
    if (!validClip(index) || point < 0 || point >= automationPointCount(index)) return -1;
    return song_.clips[index].automationPoints[point].value;
}

bool AppBackend::addAutomationPoint(int index, int step, int value) {
    if (!validClip(index) || song_.clips[index].type != int(ClipType::Automation)) return false;
    auto &clip = song_.clips[index];
    if (step < 0 || step >= clip.lengthBars * kTimelineStepsPerBar ||
        value < 0 || value > 100)
        return false;
    for (int point = 0; point < clip.automationPointCount; ++point) {
        if (clip.automationPoints[point].step == step) {
            setAutomationPointValue(index, step, value);
            return true;
        }
    }
    if (clip.automationPointCount >= kMaxAutomationPoints) return false;
    pushUndo();
    int insert = clip.automationPointCount;
    for (int point = 0; point < clip.automationPointCount; ++point) {
        if (clip.automationPoints[point].step > step) {
            insert = point;
            break;
        }
    }
    for (int point = clip.automationPointCount; point > insert; --point)
        clip.automationPoints[point] = clip.automationPoints[point - 1];
    clip.automationPoints[insert].step = step;
    clip.automationPoints[insert].value = quint8(value);
    ++clip.automationPointCount;
    applyAudio();
    markDirty();
    emit changed();
    return true;
}

bool AppBackend::setAutomationPoint(int index, int point, int step, int value) {
    if (!validClip(index) || song_.clips[index].type != int(ClipType::Automation))
        return false;
    auto &clip = song_.clips[index];
    if (point < 0 || point >= clip.automationPointCount || step < 0 ||
        step >= clip.lengthBars * kTimelineStepsPerBar || value < 0 || value > 100)
        return false;
    if (point > 0 && step <= clip.automationPoints[point - 1].step) return false;
    if (point + 1 < clip.automationPointCount &&
        step >= clip.automationPoints[point + 1].step)
        return false;
    auto &stored = clip.automationPoints[point];
    if (stored.step == step && stored.value == quint8(value)) return true;
    pushUndo();
    stored.step = step;
    stored.value = quint8(value);
    applyAudio();
    markDirty();
    emit changed();
    return true;
}

void AppBackend::setAutomationPointValue(int index, int step, int value) {
    if (!validClip(index) || song_.clips[index].type != int(ClipType::Automation)) return;
    auto &clip = song_.clips[index];
    const int clamped = clampInt(value, 0, 100);
    for (int point = 0; point < clip.automationPointCount; ++point) {
        if (clip.automationPoints[point].step != step) continue;
        if (clip.automationPoints[point].value == clamped) return;
        pushUndo();
        clip.automationPoints[point].value = quint8(clamped);
        applyAudio();
        markDirty();
        emit changed();
        return;
    }
}

void AppBackend::removeAutomationPoint(int index, int step) {
    if (!validClip(index) || song_.clips[index].type != int(ClipType::Automation)) return;
    auto &clip = song_.clips[index];
    for (int point = 0; point < clip.automationPointCount; ++point) {
        if (clip.automationPoints[point].step != step) continue;
        pushUndo();
        for (int i = point + 1; i < clip.automationPointCount; ++i)
            clip.automationPoints[i - 1] = clip.automationPoints[i];
        --clip.automationPointCount;
        applyAudio();
        markDirty();
        emit changed();
        return;
    }
}

bool AppBackend::setAutomationTarget(int index, int targetType, int targetIndex) {
    if (!validClip(index) ||
        song_.clips[index].type != int(ClipType::Automation) ||
        targetType < int(AutomationTarget::MixerVolume) ||
        targetType > int(AutomationTarget::ChannelPan))
        return false;
    const bool mixerTarget = targetType <= int(AutomationTarget::MixerPan);
    const int limit = mixerTarget ? song_.mixerTrackCount : song_.channelCount;
    if (targetIndex < 0 || targetIndex >= limit) return false;
    auto &clip = song_.clips[index];
    if (clip.automationType == targetType && clip.automationIndex == targetIndex)
        return true;
    for (int i = 0; i < song_.clipCount; ++i) {
        const auto &other = song_.clips[i];
        if (i != index && other.type == int(ClipType::Automation) &&
            other.track == clip.track && other.startBar == clip.startBar &&
            other.automationType == targetType && other.automationIndex == targetIndex)
            return false;
    }
    pushUndo();
    clip.automationType = targetType;
    clip.automationIndex = targetIndex;
    applyAudio();
    markDirty();
    emit changed();
    return true;
}

void AppBackend::removeClip(int index) {
    if (!validClip(index)) return;
    pushUndo();
    for (int i = index + 1; i < song_.clipCount; ++i)
        song_.clips[i - 1] = song_.clips[i];
    --song_.clipCount;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::resizeClip(int index, int lengthBars) {
    if (!validClip(index)) return;
    auto &clip = song_.clips[index];
    const int maxBars = 256 - clip.startBar;
    const int clamped = clampInt(lengthBars, 1, maxBars);
    if (clip.lengthBars == clamped) return;
    pushUndo();
    clip.lengthBars = clamped;
    if (clip.type == int(ClipType::Automation)) {
        const int maxStep = clamped * kTimelineStepsPerBar - 1;
        int kept = 0;
        for (int point = 0; point < clip.automationPointCount; ++point) {
            if (clip.automationPoints[point].step > maxStep) continue;
            clip.automationPoints[kept++] = clip.automationPoints[point];
        }
        clip.automationPointCount = kept;
    }
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::moveClip(int index, int track, int startBar) {
    if (!validClip(index) || track < 1 || track >= song_.mixerTrackCount ||
        startBar < 0 || startBar + song_.clips[index].lengthBars > 256)
        return;
    auto &clip = song_.clips[index];
    if (clip.track == track && clip.startBar == startBar) return;
    pushUndo();
    clip.track = track;
    clip.startBar = startBar;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::setClipPattern(int index, int pattern) {
    if (!validClip(index) || !validPattern(pattern)) return;
    auto &clip = song_.clips[index];
    if (clip.pattern == pattern && clip.type == int(ClipType::Pattern)) return;
    pushUndo();
    clip.type = int(ClipType::Pattern);
    clip.pattern = pattern;
    clip.color = pattern % 8;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::toggleClipMute(int index) {
    if (!validClip(index)) return;
    pushUndo();
    song_.clips[index].mute = !song_.clips[index].mute;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::setMixerVolume(int track, double value) {
    if (!validMixerTrack(track) || !std::isfinite(value)) return;
    const auto clamped = clampFloat(value, 0.0f, 1.5f);
    if (song_.mixer[track].volume == clamped) return;
    pushUndo();
    song_.mixer[track].volume = clamped;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::setMixerPan(int track, double value) {
    if (!validMixerTrack(track) || !std::isfinite(value)) return;
    const auto clamped = clampFloat(value, -1.0f, 1.0f);
    if (song_.mixer[track].pan == clamped) return;
    pushUndo();
    song_.mixer[track].pan = clamped;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::toggleMixerMute(int track) {
    if (!validMixerTrack(track)) return;
    pushUndo();
    song_.mixer[track].mute = !song_.mixer[track].mute;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::toggleMixerSolo(int track) {
    if (!validMixerTrack(track)) return;
    pushUndo();
    song_.mixer[track].solo = !song_.mixer[track].solo;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::renameMixerTrack(int track, const QString &name) {
    if (!validMixerTrack(track) || name.isEmpty() || name.size() > 64) return;
    if (song_.mixer[track].name == name) return;
    pushUndo();
    song_.mixer[track].name = name;
    markDirty();
    emit changed();
}

void AppBackend::setSongMode(bool enabled) {
    if (song_.songMode == enabled) return;
    pushUndo();
    song_.songMode = enabled;
    engine_.rewind();
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::setTempo(int value) {
    const int clamped = clampInt(value, 40, 240);
    if (song_.tempo == clamped) return;
    pushUndo();
    song_.tempo = clamped;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::setLoopBars(int value) {
    const int clamped = clampInt(value, 1, 16);
    if (song_.loopBars == clamped) return;
    pushUndo();
    song_.loopBars = clamped;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::beginGainEdit(int channel) {
    if (!validChannel(channel) || gainEditChannel_ == channel) return;
    gainEditChannel_ = channel;
    pushUndo();
}

void AppBackend::endGainEdit() {
    gainEditChannel_ = -1;
}

void AppBackend::togglePlayback() {
    if (!audioDisabled_ && !output_.active()) {
        QString error;
        if (!output_.start(48000, &error)) {
            setStatus(QStringLiteral("Audio unavailable: %1").arg(error));
            return;
        }
    }
    engine_.setPlaying(!engine_.playing());
    setStatus(engine_.playing() ? QStringLiteral("Playing") : QStringLiteral("Stopped"));
    emit changed();
    emit playheadChanged();
}

void AppBackend::stop() {
    engine_.setPlaying(false);
    setStatus(QStringLiteral("Stopped"));
    emit changed();
    emit playheadChanged();
}

void AppBackend::undo() {
    if (undo_.empty()) return;
    redo_.push_back(song_);
    applySong(undo_.back());
    undo_.pop_back();
    markDirty();
    emit historyChanged();
    setStatus(QStringLiteral("Undo"));
}

void AppBackend::redo() {
    if (redo_.empty()) return;
    undo_.push_back(song_);
    applySong(redo_.back());
    redo_.pop_back();
    markDirty();
    emit historyChanged();
    setStatus(QStringLiteral("Redo"));
}

bool AppBackend::save(const QUrl &url, bool allowOverwrite) {
    const QString path = url.toLocalFile();
    QString error;
    if (!Project::writeAtomic(path, song_, allowOverwrite, &error)) {
        setStatus(QStringLiteral("Save failed: %1").arg(error));
        return false;
    }
    currentPath_ = QUrl::fromLocalFile(path);
    dirty_ = false;
    emit dirtyChanged();
    emit pathChanged();
    clearRecovery();
    setStatus(QStringLiteral("Saved %1").arg(path));
    return true;
}

bool AppBackend::saveCurrent() {
    if (currentPath_.isEmpty()) {
        setStatus(QStringLiteral("Use Save As to choose a project file first."));
        return false;
    }
    return save(currentPath_, true);
}

bool AppBackend::load(const QUrl &url) {
    const QString path = url.toLocalFile();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > Project::kMaxFileBytes) {
        setStatus(QStringLiteral("Could not read project or file is too large."));
        return false;
    }
    QString error;
    int version = 0;
    const auto parsed = Project::parse(file.readAll(), &error, &version);
    if (!parsed) {
        setStatus(QStringLiteral("Invalid project: %1").arg(error));
        return false;
    }
    engine_.setPlaying(false);
    undo_.clear();
    redo_.clear();
    emit historyChanged();
    applySong(*parsed);
    currentPath_ = QUrl::fromLocalFile(path);
    dirty_ = false;
    emit dirtyChanged();
    emit pathChanged();
    clearRecovery();
    setStatus(version < Project::kCurrentVersion
                  ? QStringLiteral("Loaded a legacy project; saving will upgrade it.")
                  : QStringLiteral("Project loaded."));
    return true;
}

bool AppBackend::exportWav(const QUrl &url, int bars, bool allowOverwrite) {
    QString error;
    if (!WavExporter::render(song_, url.toLocalFile(), bars, allowOverwrite, &error)) {
        setStatus(QStringLiteral("Export failed: %1").arg(error));
        return false;
    }
    setStatus(QStringLiteral("WAV exported to %1").arg(url.toLocalFile()));
    return true;
}

QString AppBackend::recoveryPath() const {
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return directory.isEmpty() ? QString() : directory + QStringLiteral("/autosave.slb");
}

void AppBackend::checkRecovery() {
    const QString path = recoveryPath();
    if (path.isEmpty() || !QFile::exists(path)) return;
    QFile file(path);
    QString error;
    if (file.open(QIODevice::ReadOnly) && Project::parse(file.readAll(), &error)) {
        recoveryAvailable_ = true;
        emit recoveryChanged();
    }
}

void AppBackend::clearRecovery() {
    const QString path = recoveryPath();
    if (!path.isEmpty()) QFile::remove(path);
    if (recoveryAvailable_) {
        recoveryAvailable_ = false;
        emit recoveryChanged();
    }
}

void AppBackend::autosaveNow() {
    const QString path = recoveryPath();
    if (path.isEmpty() || !QDir().mkpath(QFileInfo(path).absolutePath())) {
        setStatus(QStringLiteral("Autosave location is unavailable."));
        return;
    }
    QString error;
    if (!Project::writeAtomic(path, song_, true, &error)) {
        setStatus(QStringLiteral("Autosave failed: %1").arg(error));
        return;
    }
    if (!recoveryAvailable_) {
        recoveryAvailable_ = true;
        emit recoveryChanged();
    }
    setStatus(QStringLiteral("Autosaved recovery copy."));
}

bool AppBackend::restoreRecovery() {
    const QString path = recoveryPath();
    QFile file(path);
    QString error;
    if (!file.open(QIODevice::ReadOnly)) {
        setStatus(QStringLiteral("No recovery file is available."));
        return false;
    }
    const auto parsed = Project::parse(file.readAll(), &error);
    file.close();
    if (!parsed) {
        setStatus(QStringLiteral("Recovery file is invalid: %1").arg(error));
        return false;
    }
    applySong(*parsed);
    markDirty();
    currentPath_ = QUrl();
    emit pathChanged();
    clearRecovery();
    setStatus(QStringLiteral("Recovered unsaved work. Use Save As to choose a file."));
    return true;
}

void AppBackend::dismissRecovery() {
    const QString path = recoveryPath();
    if (!path.isEmpty()) QFile::remove(path);
    recoveryAvailable_ = false;
    emit recoveryChanged();
}
