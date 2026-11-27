#include "tests.h"

#include "../src/AppBackend.h"

#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

namespace {
QString autosavePath() {
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
           "/autosave.slb";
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
}

void Tests::backendSaveLoad() {
    QTemporaryDir dir;
    isolateAudioAndStorage(dir);
    const QUrl url = QUrl::fromLocalFile(dir.filePath("project.slb"));
    AppBackend backend;
    backend.toggleStep(0, 2);
    backend.setTempo(133);
    backend.setLoopBars(2);
    QVERIFY(backend.save(url, false));
    QVERIFY(!backend.dirty());
    QVERIFY(!backend.save(url, false));

    AppBackend other;
    QVERIFY(other.load(url));
    QCOMPARE(other.tempo(), 133);
    QCOMPARE(other.loopBars(), 2);
    QVERIFY(other.stepOn(0, 2));
    QVERIFY(!other.dirty());
}

void Tests::backendExport() {
    QTemporaryDir dir;
    isolateAudioAndStorage(dir);
    AppBackend backend;
    backend.toggleStep(0, 0);
    const QUrl url = QUrl::fromLocalFile(dir.filePath("beat.wav"));
    QVERIFY(backend.exportWav(url, 1, false));
    QFile file(url.toLocalFile());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QVERIFY(file.size() > 44);
}

void Tests::backendAutosaveRecovery() {
    QTemporaryDir dir;
    isolateAudioAndStorage(dir);
    {
        AppBackend backend;
        backend.toggleStep(1, 7);
        backend.setTempo(151);
        backend.autosaveNow();
    }
    AppBackend recovered;
    QVERIFY(recovered.hasRecovery());
    QVERIFY(recovered.restoreRecovery());
    QVERIFY(recovered.stepOn(1, 7));
    QCOMPARE(recovered.tempo(), 151);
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
    QVERIFY(!recovered.saveCurrent()); // Must not overwrite an unrelated project.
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
    backend.toggleStep(2, 5);
    const QString path = dir.filePath("bad.slb");
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("{\"format\":\"sl-beat3000\",\"version\":2,\"tempo\":999}");
    file.close();
    QVERIFY(!backend.load(QUrl::fromLocalFile(path)));
    QVERIFY(backend.stepOn(2, 5));
    QVERIFY(backend.tempo() == 120);
}
