#pragma once

#include <QObject>

class Tests : public QObject {
    Q_OBJECT
private slots:
    // Project model and persistence
    void projectRoundTrip();
    void projectLegacyMigration();
    void projectMalformed();
    void projectAtomicSave();
    void projectOversize();
    void projectAutomationRoundTrip();
    void projectV3AutomationMigration();

    // Audio engine
    void engineDeterministicAndAudible();
    void engineSilenceWhenStopped();
    void engineMuteSolo();
    void engineVelocity();
    void engineTempoChangesTiming();
    void engineLoopWrap();
    void enginePatternSwitch();
    void engineSongModeClips();
    void engineMixerAndPan();
    void engineAutomationChangesMixerVolume();
    void engineAutomationChannelGain();

    // Offline export
    void wavExportDeterministic();
    void wavExportOverwritePolicy();
    void wavExportInvalidBars();
    void wavMatchesEngineRender();

    // UI-facing backend
    void backendUndoRedoAndDirty();
    void backendSaveLoad();
    void backendExport();
    void backendAutosaveRecovery();
    void backendRecoveryCannotOverwriteProject();
    void backendSaveClearsRecovery();
    void backendRejectsMalformed();
    void backendPianoRollAndPatterns();
    void backendPlaylistAndSongMode();
    void backendMixerAndChannels();
    void backendAutomationCurve();

    // QML wiring
    void qmlAutomationEditor();
};
