#pragma once

#include "../core/Pattern.h"

#include <array>
#include <atomic>

// Real-time-safe song renderer. No allocation, locking, Qt calls, or file I/O
// happen in render(); the same code drives live output and WAV export.
class Engine {
public:
    static constexpr int kOutputChannels = 2;

    explicit Engine(int sampleRate = 48000);

    void applySong(const Song &song);
    void applyPattern(const Song &song) { applySong(song); }
    void setSampleRate(int sampleRate);
    void setPlaying(bool playing);
    void rewind();

    bool playing() const { return playing_.load(std::memory_order_relaxed); }
    int position() const { return position_.load(std::memory_order_relaxed); }
    int sampleRate() const { return sampleRate_.load(std::memory_order_relaxed); }
    float meter(int track) const;

    // Fills interleaved 32-bit float stereo frames. Safe to call from an
    // audio callback or from an offline renderer.
    void render(float *interleaved, int frames);

private:
    static float noiseAt(int channel, int frame);
    static float voice(int instrument, int pitch, int ageFrames, int velocity,
                       int lengthFrames, int sampleRate);
    static bool probabilityPasses(int pattern, int note, int step, int percent);
    float automationValue(int clip, int stepWithin) const;

    std::atomic<bool> playing_{false};
    std::atomic<int> sampleRate_{48000};
    std::atomic<int> tempo_{120};
    std::atomic<int> loopSteps_{16};
    std::atomic<int> position_{0};
    std::atomic<bool> rewind_{false};
    std::atomic<int> mode_{0}; // 0 = pattern, 1 = song.
    std::atomic<int> activePattern_{0};
    std::atomic<int> mixerTrackCount_{5};

    std::array<std::atomic<int>, kMaxPatterns> noteCounts_{};
    std::array<std::atomic<int>, kMaxPatterns> stepsPerBar_{};
    std::array<std::atomic<int>, kMaxPatterns> swing_{};
    std::array<std::array<std::array<std::atomic<int>, kMaxNotesPerStep>, kMaxSteps>,
               kMaxPatterns> noteSlots_{};
    std::array<std::array<std::atomic<int>, kMaxActivePatternsPerStep>,
               kTimelineSteps> clipSlots_{};

    std::array<std::atomic<int>, kMaxTotalNotes> noteChannel_{};
    std::array<std::atomic<int>, kMaxTotalNotes> noteStart_{};
    std::array<std::atomic<int>, kMaxTotalNotes> noteLength_{};
    std::array<std::atomic<int>, kMaxTotalNotes> notePitch_{};
    std::array<std::atomic<int>, kMaxTotalNotes> noteVelocity_{};
    std::array<std::atomic<int>, kMaxTotalNotes> noteProbability_{};

    std::array<std::atomic<int>, kMaxChannels> instrument_{};
    std::array<std::atomic<int>, kMaxChannels> baseNote_{};
    std::array<std::atomic<int>, kMaxChannels> mixerTrack_{};
    std::array<std::atomic<float>, kMaxChannels> gains_{};
    std::array<std::atomic<float>, kMaxChannels> pans_{};
    std::array<std::atomic<bool>, kMaxChannels> mutes_{};
    std::array<std::atomic<bool>, kMaxChannels> solos_{};

    std::array<std::atomic<float>, kMaxMixerTracks> mixerVolumes_{};
    std::array<std::atomic<float>, kMaxMixerTracks> mixerPans_{};
    std::array<std::atomic<bool>, kMaxMixerTracks> mixerMutes_{};
    std::array<std::atomic<bool>, kMaxMixerTracks> mixerSolos_{};
    std::array<std::atomic<float>, kMaxMixerTracks> meterL_{};
    std::array<std::atomic<float>, kMaxMixerTracks> meterR_{};

    std::atomic<int> autoClipCount_{0};
    std::array<std::atomic<int>, kMaxAutomationClips> autoType_{};
    std::array<std::atomic<int>, kMaxAutomationClips> autoIndex_{};
    std::array<std::atomic<int>, kMaxAutomationClips> autoStart_{};
    std::array<std::atomic<int>, kMaxAutomationClips> autoLength_{};
    std::array<std::atomic<int>, kMaxAutomationClips> autoPointCount_{};
    std::array<std::atomic<int>, kMaxAutomationClips * kMaxAutomationPoints>
        autoPointStep_{};
    std::array<std::atomic<int>, kMaxAutomationClips * kMaxAutomationPoints>
        autoPointValue_{};

    // Only accessed by whichever thread calls render(). Offline rendering uses
    // its own Engine instance, so this never needs synchronization.
    double phase_ = 0.0;
};
