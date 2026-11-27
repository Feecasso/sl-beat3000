#include "tests.h"

#include "../src/audio/Engine.h"

#include <QtTest>
#include <algorithm>
#include <cmath>
#include <vector>

namespace {
void addNote(Song &song, int pattern, int channel, int start, int pitch,
             quint8 velocity = 96, int length = 1) {
    auto &notes = song.patterns[pattern];
    auto &note = notes.notes[notes.noteCount++];
    note.channel = channel;
    note.start = start;
    note.length = length;
    note.pitch = pitch;
    note.velocity = velocity;
    note.probability = 100;
}

std::vector<float> renderPattern(const Song &song, int frames, int rate = 48000) {
    Engine engine(rate);
    engine.applySong(song);
    engine.setPlaying(true);
    std::vector<float> out(size_t(frames) * Engine::kOutputChannels, 0.0f);
    engine.render(out.data(), frames);
    return out;
}

float peak(const std::vector<float> &samples, int from = 0) {
    float result = 0.0f;
    for (int i = from; i < int(samples.size() / Engine::kOutputChannels); ++i) {
        result = std::max(result, std::fabs(samples[i * 2]));
        result = std::max(result, std::fabs(samples[i * 2 + 1]));
    }
    return result;
}

float peakRange(const std::vector<float> &samples, int from, int to) {
    float result = 0.0f;
    for (int i = from; i < to && i < int(samples.size() / Engine::kOutputChannels); ++i) {
        result = std::max(result, std::fabs(samples[i * 2]));
        result = std::max(result, std::fabs(samples[i * 2 + 1]));
    }
    return result;
}

int firstAttack(const std::vector<float> &samples, int from, float threshold = 0.03f) {
    for (int i = from; i < int(samples.size() / Engine::kOutputChannels); ++i) {
        if (std::fabs(samples[i * 2]) > threshold || std::fabs(samples[i * 2 + 1]) > threshold)
            return i;
    }
    return -1;
}
} // namespace

void Tests::engineDeterministicAndAudible() {
    Song song;
    addNote(song, 0, 0, 0, 36);
    addNote(song, 0, 1, 4, 38);
    const auto a = renderPattern(song, 20000);
    const auto b = renderPattern(song, 20000);
    QVERIFY(a == b);
    QVERIFY(peak(a) > 0.1f);
}

void Tests::engineSilenceWhenStopped() {
    Song song;
    addNote(song, 0, 0, 0, 36);
    Engine engine;
    engine.applySong(song);
    std::vector<float> samples(8192, 1.0f);
    engine.render(samples.data(), int(samples.size() / Engine::kOutputChannels));
    for (float value : samples) QCOMPARE(value, 0.0f);
}

void Tests::engineMuteSolo() {
    Song song;
    addNote(song, 0, 0, 0, 36);
    QVERIFY(peak(renderPattern(song, 4000)) > 0.1f);

    song.channels[0].mute = true;
    QVERIFY(peak(renderPattern(song, 4000)) < 0.000001f);

    song.channels[0].mute = false;
    song.channels[1].solo = true;
    QVERIFY(peak(renderPattern(song, 4000)) < 0.000001f);
}

void Tests::engineVelocity() {
    Song quiet;
    addNote(quiet, 0, 0, 0, 36, 24);
    Song loud = quiet;
    loud.patterns[0].notes[0].velocity = 120;
    const float quietPeak = peak(renderPattern(quiet, 4000));
    const float loudPeak = peak(renderPattern(loud, 4000));
    QVERIFY(quietPeak > 0.0f);
    QVERIFY(loudPeak > quietPeak * 2.0f);
}

void Tests::engineTempoChangesTiming() {
    Song song;
    addNote(song, 0, 1, 1, 38); // Snare one 16th note in.
    song.tempo = 120;
    const int slow = firstAttack(renderPattern(song, 12000), 1);
    song.tempo = 240;
    const int fast = firstAttack(renderPattern(song, 12000), 1);
    QVERIFY(slow > 5000 && slow < 7000);
    QVERIFY(fast > 2500 && fast < 3500);
    QVERIFY(fast < slow);
}

void Tests::engineLoopWrap() {
    Song song;
    addNote(song, 0, 0, 0, 36); // Kick on every downbeat.
    const auto samples = renderPattern(song, 150000);
    const int secondHit = firstAttack(samples, 80000, 0.05f);
    QVERIFY(secondHit > 94000 && secondHit < 98000);
}

void Tests::enginePatternSwitch() {
    Song song;
    addNote(song, 0, 0, 0, 36);
    song.patternCount = 2;
    song.patterns[1].name = QStringLiteral("Other");
    addNote(song, 1, 3, 0, 64, 110, 8);
    song.activePattern = 0;
    const auto first = renderPattern(song, 12000);
    song.activePattern = 1;
    const auto second = renderPattern(song, 12000);
    QVERIFY(first != second);
    QVERIFY(peak(first) > 0.1f);
    QVERIFY(peak(second) > 0.05f);
}

void Tests::engineSongModeClips() {
    Song song;
    song.songMode = true;
    song.loopBars = 2;
    addNote(song, 0, 0, 0, 36);
    song.patternCount = 2;
    song.patterns[1].name = QStringLiteral("Bar 2");
    addNote(song, 1, 1, 0, 38);
    auto &firstClip = song.clips[song.clipCount++];
    firstClip.track = 1;
    firstClip.pattern = 0;
    firstClip.startBar = 0;
    firstClip.lengthBars = 1;
    auto &secondClip = song.clips[song.clipCount++];
    secondClip.track = 1;
    secondClip.pattern = 1;
    secondClip.startBar = 1;
    secondClip.lengthBars = 1;

    const auto samples = renderPattern(song, 200000);
    QVERIFY(firstAttack(samples, 0, 0.05f) >= 0);
    const int secondBar = firstAttack(samples, 80000, 0.05f);
    QVERIFY(secondBar > 94000 && secondBar < 98000);
}

void Tests::engineAutomationChangesMixerVolume() {
    Song song;
    song.songMode = true;
    song.tempo = 120;
    for (int step = 0; step < 16; step += 4)
        addNote(song, 0, 0, step, 36, 127);
    auto &patternClip = song.clips[song.clipCount++];
    patternClip.track = 1;
    patternClip.pattern = 0;
    patternClip.startBar = 0;
    patternClip.lengthBars = 1;
    auto &automation = song.clips[song.clipCount++];
    automation.track = 1;
    automation.type = int(ClipType::Automation);
    automation.startBar = 0;
    automation.lengthBars = 1;
    automation.automationType = int(AutomationTarget::MixerVolume);
    automation.automationIndex = 1;
    automation.automationPointCount = 2;
    automation.automationPoints[0] = {0, 0};
    automation.automationPoints[1] = {4, 100};

    const auto samples = renderPattern(song, 96000);
    QVERIFY(peakRange(samples, 0, 6000) < 0.000001f);
    QVERIFY(peakRange(samples, 6000, 96000) > 0.1f);
}

void Tests::engineAutomationChannelGain() {
    Song song;
    song.songMode = true;
    song.tempo = 120;
    for (int step = 0; step < 16; step += 4)
        addNote(song, 0, 0, step, 36, 127);
    auto &patternClip = song.clips[song.clipCount++];
    patternClip.track = 1;
    patternClip.pattern = 0;
    patternClip.startBar = 0;
    patternClip.lengthBars = 1;
    auto &automation = song.clips[song.clipCount++];
    automation.track = 1;
    automation.type = int(ClipType::Automation);
    automation.startBar = 0;
    automation.lengthBars = 1;
    automation.automationType = int(AutomationTarget::ChannelGain);
    automation.automationIndex = 0;
    automation.automationPointCount = 2;
    automation.automationPoints[0] = {0, 0};
    automation.automationPoints[1] = {4, 100};

    const auto samples = renderPattern(song, 96000);
    QVERIFY(peakRange(samples, 0, 6000) < 0.000001f);
    QVERIFY(peakRange(samples, 6000, 96000) > 0.05f);
}

void Tests::engineMixerAndPan() {
    Song song;
    addNote(song, 0, 0, 0, 36);
    song.channels[0].pan = -0.9f;
    const auto panned = renderPattern(song, 4000);
    float left = 0.0f;
    float right = 0.0f;
    for (int i = 0; i < 4000; ++i) {
        left = std::max(left, std::fabs(panned[size_t(i) * 2]));
        right = std::max(right, std::fabs(panned[size_t(i) * 2 + 1]));
    }
    QVERIFY(left > right * 1.5f);

    song.mixer[1].mute = true;
    QVERIFY(peak(renderPattern(song, 4000)) < 0.000001f);
}
