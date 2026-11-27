#include "tests.h"

#include "../src/audio/Engine.h"

#include <QtTest>
#include <algorithm>
#include <cmath>
#include <vector>

namespace {
std::vector<float> renderPattern(const Pattern &pattern, int frames, int rate = 48000) {
    Engine engine(rate);
    engine.applyPattern(pattern);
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

int firstAttack(const std::vector<float> &samples, int from, float threshold = 0.03f) {
    for (int i = from; i < int(samples.size() / Engine::kOutputChannels); ++i) {
        if (std::fabs(samples[i * 2]) > threshold || std::fabs(samples[i * 2 + 1]) > threshold)
            return i;
    }
    return -1;
}
} // namespace

void Tests::engineDeterministicAndAudible() {
    Pattern pattern;
    pattern.channels[0].on[0] = true;
    pattern.channels[1].on[4] = true;
    const auto a = renderPattern(pattern, 20000);
    const auto b = renderPattern(pattern, 20000);
    QVERIFY(a == b);
    QVERIFY(peak(a) > 0.1f);
}

void Tests::engineSilenceWhenStopped() {
    Pattern pattern;
    pattern.channels[0].on[0] = true;
    Engine engine;
    engine.applyPattern(pattern);
    std::vector<float> samples(8192, 1.0f);
    engine.render(samples.data(), int(samples.size() / Engine::kOutputChannels));
    for (float value : samples) QCOMPARE(value, 0.0f);
}

void Tests::engineMuteSolo() {
    Pattern pattern;
    pattern.channels[0].on[0] = true;
    QVERIFY(peak(renderPattern(pattern, 4000)) > 0.1f);

    pattern.channels[0].mute = true;
    QVERIFY(peak(renderPattern(pattern, 4000)) < 0.000001f);

    pattern.channels[0].mute = false;
    pattern.channels[1].solo = true;
    QVERIFY(peak(renderPattern(pattern, 4000)) < 0.000001f);
}

void Tests::engineVelocity() {
    Pattern quiet;
    quiet.channels[0].on[0] = true;
    quiet.channels[0].velocity[0] = 24;
    Pattern loud = quiet;
    loud.channels[0].velocity[0] = 120;
    const float quietPeak = peak(renderPattern(quiet, 4000));
    const float loudPeak = peak(renderPattern(loud, 4000));
    QVERIFY(quietPeak > 0.0f);
    QVERIFY(loudPeak > quietPeak * 2.0f);
}

void Tests::engineTempoChangesTiming() {
    Pattern pattern;
    pattern.channels[1].on[1] = true; // A snare hit one 16th note in.
    pattern.tempo = 120;
    const int slow = firstAttack(renderPattern(pattern, 12000), 1);
    pattern.tempo = 240;
    const int fast = firstAttack(renderPattern(pattern, 12000), 1);
    QVERIFY(slow > 5000 && slow < 7000);
    QVERIFY(fast > 2500 && fast < 3500);
    QVERIFY(fast < slow);
}

void Tests::engineLoopWrap() {
    Pattern pattern;
    pattern.channels[0].on[0] = true; // Kick on the downbeat of every bar.
    const auto samples = renderPattern(pattern, 150000);
    const int secondHit = firstAttack(samples, 80000, 0.05f);
    QVERIFY(secondHit > 94000 && secondHit < 98000);
}
