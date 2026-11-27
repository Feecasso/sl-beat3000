#include "tests.h"

#include "../src/audio/Engine.h"
#include "../src/audio/WavExporter.h"

#include <QtTest>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include <sndfile.h>

namespace {
QByteArray readFile(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QByteArray();
    return file.readAll();
}
} // namespace

void Tests::wavExportDeterministic() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    Pattern pattern;
    pattern.channels[0].on[0] = true;
    pattern.channels[1].on[4] = true;
    pattern.tempo = 128;

    QString error;
    const QString first = dir.filePath(QStringLiteral("first.wav"));
    const QString second = dir.filePath(QStringLiteral("second.wav"));
    QVERIFY2(WavExporter::render(pattern, first, 1, false, &error), qPrintable(error));
    QVERIFY2(WavExporter::render(pattern, second, 1, false, &error), qPrintable(error));

    const QByteArray a = readFile(first);
    const QByteArray b = readFile(second);
    QVERIFY(!a.isEmpty());
    QCOMPARE(a, b);

    SF_INFO info{};
    SNDFILE *file = sf_open(qPrintable(first), SFM_READ, &info);
    QVERIFY(file != nullptr);
    QCOMPARE(info.samplerate, 48000);
    QCOMPARE(info.channels, Engine::kOutputChannels);
    QCOMPARE(info.format & SF_FORMAT_TYPEMASK, SF_FORMAT_WAV);
    QCOMPARE(info.format & SF_FORMAT_SUBMASK, SF_FORMAT_PCM_16);
    QVERIFY(info.frames > 0);
    sf_close(file);
}

void Tests::wavExportOverwritePolicy() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("bounce.wav"));

    Pattern pattern;
    pattern.channels[0].on[0] = true;

    QString error;
    QVERIFY2(WavExporter::render(pattern, path, 1, false, &error), qPrintable(error));
    const QByteArray original = readFile(path);
    QVERIFY(!original.isEmpty());

    QVERIFY(!WavExporter::render(pattern, path, 1, false, &error));
    QVERIFY(!error.isEmpty());
    QCOMPARE(readFile(path), original);

    QVERIFY2(WavExporter::render(pattern, path, 1, true, &error), qPrintable(error));
    QCOMPARE(readFile(path), original); // Same render, same bytes.
}

void Tests::wavExportInvalidBars() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    Pattern pattern;
    QString error;
    QVERIFY(!WavExporter::render(pattern, dir.filePath(QStringLiteral("zero.wav")), 0, true, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!WavExporter::render(pattern, dir.filePath(QStringLiteral("many.wav")), 17, true, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!WavExporter::render(pattern, QString(), 1, true, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("zero.wav"))));
}

void Tests::wavMatchesEngineRender() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("bounce.wav"));

    Pattern pattern;
    pattern.channels[0].on[0] = true;
    pattern.channels[1].on[4] = true;
    pattern.channels[2].on[8] = true;
    pattern.channels[3].on[12] = true;
    pattern.tempo = 140;

    constexpr int sampleRate = 48000;
    constexpr int bars = 1;
    const double stepFrames = double(sampleRate) * 15.0 / double(pattern.tempo);
    const int frames = int(std::lround(stepFrames * kStepsPerBar * bars));

    // Render with the same offline Engine settings and chunk size as the exporter.
    Engine engine(sampleRate);
    engine.applyPattern(pattern);
    engine.setPlaying(true);
    std::vector<float> expected(size_t(frames) * Engine::kOutputChannels, 0.0f);
    constexpr int chunkFrames = 4096;
    for (int done = 0; done < frames; done += chunkFrames) {
        const int chunk = std::min(chunkFrames, frames - done);
        engine.render(expected.data() + size_t(done) * Engine::kOutputChannels, chunk);
    }

    QString error;
    QVERIFY2(WavExporter::render(pattern, path, bars, false, &error, sampleRate), qPrintable(error));

    SF_INFO info{};
    SNDFILE *file = sf_open(qPrintable(path), SFM_READ, &info);
    QVERIFY(file != nullptr);
    QCOMPARE(info.frames, sf_count_t(frames));
    std::vector<float> decoded(size_t(frames) * Engine::kOutputChannels);
    QCOMPARE(sf_readf_float(file, decoded.data(), frames), sf_count_t(frames));
    sf_close(file);

    // PCM16 uses a 32767 full-scale multiplier, so a float sample can differ
    // by up to roughly one quantization step (1/32768) after decoding. Allow
    // a little more for rounding and clamping at full scale.
    constexpr float tolerance = 0.0001f;
    for (size_t i = 0; i < expected.size(); ++i) {
        if (std::fabs(decoded[i] - expected[i]) > tolerance) {
            QFAIL(qPrintable(QStringLiteral("sample %1: WAV %2, engine %3")
                                 .arg(i)
                                 .arg(decoded[i])
                                 .arg(expected[i])));
        }
    }
}
