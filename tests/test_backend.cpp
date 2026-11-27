#include "tests.h"

#include "../src/AppBackend.h"

#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>
#include <cmath>

namespace {
QString autosavePath() {
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
           QStringLiteral("/autosave.slb");
}

void isolateAudioAndStorage(const QTemporaryDir &dir) {
    qputenv("SLBEAT_NO_AUDIO", "1");
    qputenv("XDG_DATA_HOME", dir.path().toUtf8());
    QStandardPaths::setTestModeEnabled(true);
    QFile::remove(autosavePath());
}
} // namespace

void Tests::backendUndoRedoAndDirty() {
    QTemporaryDir dir;
    isolateAudioAndStorage(dir);
    AppBackend backend;
    QVERIFY(!backend.dirty());
    QVERIFY(!backend.canUndo());

    backend.toggleStep(0, 3);
    QVERIFY(backend.stepOn(0, 3));
    QVERIFY(backend.dirty());
    QVERIFY(backend.canUndo());

    backend.undo();
    QVERIFY(!backend.stepOn(0, 3));
    QVERIFY(backend.canRedo());
    backend.redo();
    QVERIFY(backend.stepOn(0, 3));

    backend.setTempo(180);
    QCOMPARE(backend.tempo(), 180);
    backend.setLoopBars(3);
    QCOMPARE(backend.loopBars(), 3);
}

void Tests::backendSaveLoad() {
    QTemporaryDir dir;
    isolateAudioAndStorage(dir);
    const QUrl url = QUrl::fromLocalFile(dir.filePath("project.slb"));
    {
        AppBackend backend;
        backend.toggleStep(2, 7);
        backend.setStepVelocity(2, 7, 117);
        QVERIFY(backend.save(url, false));
        QVERIFY(!backend.dirty());
        QCOMPARE(backend.projectPath(), url.toLocalFile());
    }
    AppBackend loaded;
    QVERIFY(loaded.load(url));
    QVERIFY(loaded.stepOn(2, 7));
    QCOMPARE(loaded.velocity(2, 7), 117);
    QVERIFY(!loaded.hasRecovery());
}

void Tests::backendExport() {
    QTemporaryDir dir;
    isolateAudioAndStorage(dir);
    AppBackend backend;
    backend.toggleStep(0, 0);
    const QString path = dir.filePath("export.wav");
    QVERIFY(backend.exportWav(QUrl::fromLocalFile(path), 1, false));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QVERIFY(file.size() > 44);
}

void Tests::backendAutosaveRecovery() {
    QTemporaryDir dir;
    isolateAudioAndStorage(dir);
    {
        AppBackend worker;
        worker.toggleStep(1, 5);
        worker.autosaveNow();
    }
    AppBackend recovered;
    QVERIFY(recovered.hasRecovery());
    QVERIFY(recovered.restoreRecovery());
    QVERIFY(recovered.stepOn(1, 5));
    QVERIFY(recovered.dirty());
    QVERIFY(!recovered.hasRecovery());
}

void Tests::backendRecoveryCannotOverwriteProject() {
    QTemporaryDir dir;
    isolateAudioAndStorage(dir);
    {
        AppBackend worker;
        worker.toggleStep(1, 9);
        worker.autosaveNow();
    }

    AppBackend recovered;
    QVERIFY(recovered.hasRecovery());
    QVERIFY(recovered.restoreRecovery());
    QVERIFY(recovered.stepOn(1, 9));
    QVERIFY(recovered.dirty());
    QVERIFY(recovered.projectPath().isEmpty());
    QVERIFY(!recovered.saveCurrent());
}

void Tests::backendSaveClearsRecovery() {
    QTemporaryDir dir;
    isolateAudioAndStorage(dir);
    AppBackend backend;
    backend.autosaveNow();
    QVERIFY(backend.hasRecovery());

    const QUrl url = QUrl::fromLocalFile(dir.filePath("project.slb"));
    QVERIFY(backend.save(url, false));
    QVERIFY(!backend.hasRecovery());
    QVERIFY(!QFile::exists(autosavePath()));
}

void Tests::backendRejectsMalformed() {
    QTemporaryDir dir;
    isolateAudioAndStorage(dir);
    AppBackend backend;
    const QString path = dir.filePath("bad.slb");
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("{\"format\":\"other\"}");
    file.close();
    QVERIFY(!backend.load(QUrl::fromLocalFile(path)));
    QVERIFY(backend.status().contains("Invalid project"));
}

void Tests::backendPianoRollAndPatterns() {
    QTemporaryDir dir;
    isolateAudioAndStorage(dir);
    AppBackend backend;
    QVERIFY(backend.addPattern());
    QCOMPARE(backend.patternCount(), 2);
    QCOMPARE(backend.activePattern(), 1);
    QVERIFY(backend.addNote(3, 0, 4, 64, 100));
    QCOMPARE(backend.noteCount(), 1);
    QCOMPARE(backend.noteChannel(0), 3);
    QCOMPARE(backend.notePitch(0), 64);
    backend.setNotePitch(0, 67);
    QCOMPARE(backend.notePitch(0), 67);
    backend.setNoteLength(0, 8);
    QCOMPARE(backend.noteLength(0), 8);
    QVERIFY(backend.duplicatePattern());
    QCOMPARE(backend.patternCount(), 3);
    QCOMPARE(backend.noteCount(), 1);
    backend.removeNote(0);
    QCOMPARE(backend.noteCount(), 0);
    backend.selectPattern(0);
    QCOMPARE(backend.activePattern(), 0);
}

void Tests::backendPlaylistAndSongMode() {
    QTemporaryDir dir;
    isolateAudioAndStorage(dir);
    AppBackend backend;
    QVERIFY(backend.addClip(1, 0, 0, 2));
    QCOMPARE(backend.clipCount(), 1);
    QCOMPARE(backend.clipTrack(0), 1);
    QCOMPARE(backend.clipLengthBars(0), 2);
    backend.resizeClip(0, 4);
    QCOMPARE(backend.clipLengthBars(0), 4);
    backend.moveClip(0, 2, 3);
    QCOMPARE(backend.clipTrack(0), 2);
    QCOMPARE(backend.clipStartBar(0), 3);
    backend.toggleClipMute(0);
    QVERIFY(backend.clipMute(0));
    backend.setSongMode(true);
    QVERIFY(backend.songMode());
    backend.removeClip(0);
    QCOMPARE(backend.clipCount(), 0);
}

void Tests::backendMixerAndChannels() {
    QTemporaryDir dir;
    isolateAudioAndStorage(dir);
    AppBackend backend;
    QVERIFY(backend.addChannel());
    QCOMPARE(backend.channelCount(), 5);
    backend.setChannelPan(4, -0.5);
    QCOMPARE(backend.channelPan(4), -0.5);
    backend.setMixerVolume(1, 0.6);
    QVERIFY(std::abs(backend.mixerVolume(1) - 0.6) < 0.000001);
    backend.toggleMixerMute(1);
    QVERIFY(backend.mixerMute(1));
    backend.toggleMixerSolo(2);
    QVERIFY(backend.mixerSolo(2));
    backend.setChannelMixerTrack(4, 2);
    QCOMPARE(backend.channelMixerTrack(4), 2);
}
