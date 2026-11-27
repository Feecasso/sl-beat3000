#pragma once

#include "../core/Pattern.h"

#include <array>
#include <atomic>

// Real-time-safe pattern renderer. No allocation, locking, Qt calls, or file
// I/O happen in render(); the same code drives live output and WAV export.
class Engine {
public:
    static constexpr int kOutputChannels = 2;

    explicit Engine(int sampleRate = 48000);

    void applyPattern(const Pattern &pattern);
    void setSampleRate(int sampleRate);
    void setPlaying(bool playing);
    void rewind();

    bool playing() const { return playing_.load(std::memory_order_relaxed); }
    int position() const { return position_.load(std::memory_order_relaxed); }
    int sampleRate() const { return sampleRate_.load(std::memory_order_relaxed); }
    int loopSteps() const { return loopSteps_.load(std::memory_order_relaxed); }

    // Fills interleaved 32-bit float stereo frames. Safe to call from an
    // audio callback or from an offline renderer.
    void render(float *interleaved, int frames);

private:
    static float noiseAt(int channel, int frame);
    static float voice(int channel, int ageFrames, int velocity, int sampleRate);

    std::atomic<uint64_t> gates_{0};
    std::array<std::atomic<quint8>, kMaxSteps> velocity_{};
    std::array<std::atomic<float>, kChannelCount> gains_{};
    std::array<std::atomic<bool>, kChannelCount> mutes_{};
    std::array<std::atomic<bool>, kChannelCount> solos_{};
    std::atomic<bool> playing_{false};
    std::atomic<int> sampleRate_{48000};
    std::atomic<int> tempo_{120};
    std::atomic<int> loopSteps_{kStepsPerBar};
    std::atomic<int> position_{0};
    std::atomic<bool> rewind_{false};

    // Only accessed by whichever thread calls render(). Offline rendering uses
    // its own Engine instance, so this never needs synchronization.
    double phase_ = 0.0;
};
