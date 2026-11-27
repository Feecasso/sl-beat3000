#include "Engine.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
constexpr float kPi2 = 6.28318530717958647692f;
constexpr float kPan[kChannelCount] = {0.0f, 0.15f, -0.35f, 0.35f};

int clampInt(int value, int low, int high) {
    return std::clamp(value, low, high);
}
} // namespace

Engine::Engine(int sampleRate) {
    setSampleRate(sampleRate);
    for (auto &gain : gains_) gain.store(0.85f, std::memory_order_relaxed);
}

void Engine::applyPattern(const Pattern &pattern) {
    uint64_t gates = 0;
    for (int c = 0; c < kChannelCount; ++c) {
        const auto &channel = pattern.channels[c];
        for (int i = 0; i < kStepsPerBar; ++i) {
            const int index = c * kStepsPerBar + i;
            velocity_[index].store(channel.velocity[i], std::memory_order_relaxed);
            if (channel.on[i]) gates |= (uint64_t{1} << index);
        }
        gains_[c].store(channel.gain, std::memory_order_relaxed);
        mutes_[c].store(channel.mute, std::memory_order_relaxed);
        solos_[c].store(channel.solo, std::memory_order_relaxed);
    }
    gates_.store(gates, std::memory_order_release);
    tempo_.store(clampInt(pattern.tempo, 40, 240), std::memory_order_relaxed);
    loopSteps_.store(clampInt(pattern.loopBars, 1, 4) * kStepsPerBar,
                     std::memory_order_relaxed);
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
    // phase_ is render-thread-owned; request the reset instead of writing it
    // from the UI thread.
    rewind_.store(true, std::memory_order_relaxed);
}

float Engine::noiseAt(int channel, int frame) {
    if (frame < 0) return 0.0f;
    uint32_t x = uint32_t(frame) * 747796405u + uint32_t(channel + 1) * 2891336453u;
    x = ((x >> ((x >> 28u) + 4u)) ^ x) * 277803737u;
    return float((x >> 9u) & 0xffffu) / 32768.0f - 1.0f;
}

float Engine::voice(int channel, int ageFrames, int velocity, int sampleRate) {
    if (ageFrames < 0) return 0.0f;
    const float t = float(ageFrames) / float(sampleRate);
    const float limit = channel == 0 ? 0.55f : channel == 1 ? 0.35f :
                        channel == 2 ? 0.14f : 0.65f;
    if (t > limit) return 0.0f;
    const float amplitude = float(velocity) / 127.0f;
    const float noise = noiseAt(channel, ageFrames) - noiseAt(channel, ageFrames - 1);

    switch (channel) {
    case 0: { // Kick: original pitch-dropping sine with a short click.
        const float phase = kPi2 * (48.0f * t + 950.0f * (1.0f - std::exp(-t * 30.0f)) / 30.0f);
        const float click = noiseAt(channel, ageFrames) * std::exp(-t * 220.0f) * 0.12f;
        return amplitude * 0.95f * (std::sin(phase) * std::exp(-t * 15.0f) + click);
    }
    case 1: { // Snare: original noise burst plus a tuned body.
        const float body = std::sin(kPi2 * 190.0f * t) * 0.35f;
        return amplitude * 0.62f * (noise * 0.85f + body) * std::exp(-t * 22.0f);
    }
    case 2: // Closed hat: differentiated noise, fast decay.
        return amplitude * 0.32f * noise * std::exp(-t * 68.0f);
    case 3: // Open hat: differentiated noise, longer decay.
        return amplitude * 0.30f * noise * std::exp(-t * 13.0f);
    default:
        return 0.0f;
    }
}

void Engine::render(float *interleaved, int frames) {
    if (frames <= 0 || !interleaved) return;

    const int sampleRate = sampleRate_.load(std::memory_order_relaxed);
    const int bpm = clampInt(tempo_.load(std::memory_order_relaxed), 40, 240);
    const int loop = clampInt(loopSteps_.load(std::memory_order_relaxed),
                              kStepsPerBar, kMaxSteps);
    const uint64_t gates = gates_.load(std::memory_order_acquire);
    const bool playing = playing_.load(std::memory_order_relaxed);

    bool anySolo = false;
    bool audible[kChannelCount]{};
    float gains[kChannelCount]{};
    for (int c = 0; c < kChannelCount; ++c)
        anySolo = anySolo || solos_[c].load(std::memory_order_relaxed);
    for (int c = 0; c < kChannelCount; ++c) {
        audible[c] = !mutes_[c].load(std::memory_order_relaxed) &&
                     (!anySolo || solos_[c].load(std::memory_order_relaxed));
        gains[c] = audible[c] ? gains_[c].load(std::memory_order_relaxed) : 0.0f;
    }

    int position = position_.load(std::memory_order_relaxed);
    const double stepFrames = double(sampleRate) * 15.0 / double(bpm);
    const double increment = 1.0 / stepFrames;
    double phase = phase_;
    if (rewind_.exchange(false, std::memory_order_relaxed)) {
        phase = 0.0;
        position = 0;
        position_.store(0, std::memory_order_relaxed);
    }

    for (int frame = 0; frame < frames; ++frame) {
        float left = 0.0f;
        float right = 0.0f;
        if (playing) {
            const int previous = (position + loop - 1) % loop;
            const int twoPrevious = (position + loop - 2) % loop;
            const int threePrevious = (position + loop - 3) % loop;
            for (int c = 0; c < kChannelCount; ++c) {
                if (gains[c] == 0.0f) continue;
                const int base = c * kStepsPerBar;
                const bool current = (gates & (uint64_t{1} << (base + position))) != 0;
                const bool prev = (gates & (uint64_t{1} << (base + previous))) != 0;
                const bool prev2 = (gates & (uint64_t{1} << (base + twoPrevious))) != 0;
                const bool prev3 = (gates & (uint64_t{1} << (base + threePrevious))) != 0;
                float value = 0.0f;
                if (current)
                    value += voice(c, int(phase * stepFrames), velocity_[base + position].load(std::memory_order_relaxed), sampleRate);
                if (prev)
                    value += voice(c, int((1.0 + phase) * stepFrames), velocity_[base + previous].load(std::memory_order_relaxed), sampleRate);
                if (prev2)
                    value += voice(c, int((2.0 + phase) * stepFrames), velocity_[base + twoPrevious].load(std::memory_order_relaxed), sampleRate);
                if (prev3)
                    value += voice(c, int((3.0 + phase) * stepFrames), velocity_[base + threePrevious].load(std::memory_order_relaxed), sampleRate);
                value *= gains[c] * 0.92f;
                left += value * (1.0f - kPan[c]);
                right += value * (1.0f + kPan[c]);
            }
        }
        left = std::clamp(left, -1.0f, 1.0f);
        right = std::clamp(right, -1.0f, 1.0f);
        interleaved[frame * 2] = left;
        interleaved[frame * 2 + 1] = right;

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
