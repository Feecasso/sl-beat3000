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
void addNote(Song &song, int channel, int start, int pitch) {
    auto &notes = song.patterns[0];
    auto &note = notes.notes[notes.noteCount++];
    note.channel = channel;
    note.start = start;
    note.length = 1;
    note.pitch = pitch;
    note.velocity = 96;
    note.probability = 100;
}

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

    Song song;
    addNote(song, 0, 0, 36);
    addNote(song, 1, 4, 38);
    song.tempo = 128;

    QString error;
    const QString first = dir.filePath(QStringLiteral("first.wav"));
    const QString second = dir.filePath(QStringLiteral("second.wav"));
    QVERIFY2(WavExporter::render(song, first, 1, false, &error), qPrintable(error));
    QVERIFY2(WavExporter::render(song, second, 1, false, &error), qPrintable(error));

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

    Song song;
    addNote(song, 0, 0, 36);

    QString error;
    QVERIFY2(WavExporter::render(song, path, 1, false, &error), qPrintable(error));
    const QByteArray original = readFile(path);
    QVERIFY(!original.isEmpty());

    QVERIFY(!WavExporter::render(song, path, 1, false, &error));
    QVERIFY(!error.isEmpty());
    QCOMPARE(readFile(path), original);

    QVERIFY2(WavExporter::render(song, path, 1, true, &error), qPrintable(error));
    QCOMPARE(readFile(path), original);
}

void Tests::wavExportInvalidBars() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    Song song;
    QString error;
    QVERIFY(!WavExporter::render(song, dir.filePath(QStringLiteral("zero.wav")), 0, true, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!WavExporter::render(song, dir.filePath(QStringLiteral("many.wav")), 17, true, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!WavExporter::render(song, QString(), 1, true, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("zero.wav"))));
}

void Tests::wavMatchesEngineRender() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("bounce.wav"));

    Song song;
    addNote(song, 0, 0, 36);
    addNote(song, 1, 4, 38);
    addNote(song, 2, 8, 42);
    addNote(song, 3, 12, 60);
    song.tempo = 140;

    constexpr int sampleRate = 48000;
    constexpr int bars = 1;
    const double stepFrames = double(sampleRate) * 15.0 / double(song.tempo);
    const int frames = int(std::lround(stepFrames * song.patterns[0].stepsPerBar * bars));

    Engine engine(sampleRate);
    engine.applySong(song);
    engine.setPlaying(true);
    std::vector<float> expected(size_t(frames) * Engine::kOutputChannels, 0.0f);
    constexpr int chunkFrames = 4096;
    for (int done = 0; done < frames; done += chunkFrames) {
        const int chunk = std::min(chunkFrames, frames - done);
        engine.render(expected.data() + size_t(done) * Engine::kOutputChannels, chunk);
    }

    QString error;
    QVERIFY2(WavExporter::render(song, path, bars, false, &error, sampleRate), qPrintable(error));

    SF_INFO info{};
    SNDFILE *file = sf_open(qPrintable(path), SFM_READ, &info);
    QVERIFY(file != nullptr);
    QCOMPARE(info.frames, sf_count_t(frames));
    std::vector<float> decoded(size_t(frames) * Engine::kOutputChannels);
    QCOMPARE(sf_readf_float(file, decoded.data(), frames), sf_count_t(frames));
    sf_close(file);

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
