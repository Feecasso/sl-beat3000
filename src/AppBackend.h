#pragma once

#include "audio/Engine.h"
#include "audio/PipeWireOutput.h"
#include "core/Pattern.h"

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <vector>

// UI-facing controller. Owns the authoritative Song, a lock-free audio engine
// mirror, undo history, persistence, autosave, and offline export.
class AppBackend : public QObject {
    Q_OBJECT
    Q_PROPERTY(int tempo READ tempo WRITE setTempo NOTIFY changed)
    Q_PROPERTY(int loopBars READ loopBars WRITE setLoopBars NOTIFY changed)
    Q_PROPERTY(int channelCount READ channelCount NOTIFY changed)
    Q_PROPERTY(int patternCount READ patternCount NOTIFY changed)
    Q_PROPERTY(int activePattern READ activePattern NOTIFY changed)
    Q_PROPERTY(bool songMode READ songMode NOTIFY changed)
    Q_PROPERTY(int stepsPerBar READ stepsPerBar NOTIFY changed)
    Q_PROPERTY(int mixerTrackCount READ mixerTrackCount NOTIFY changed)
    Q_PROPERTY(bool playing READ playing NOTIFY changed)
    Q_PROPERTY(int playhead READ playhead NOTIFY playheadChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool dirty READ dirty NOTIFY dirtyChanged)
    Q_PROPERTY(bool outputReady READ outputReady NOTIFY outputChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    Q_PROPERTY(bool hasRecovery READ hasRecovery NOTIFY recoveryChanged)
    Q_PROPERTY(QString projectPath READ projectPath NOTIFY pathChanged)

public:
    explicit AppBackend(QObject *parent = nullptr);
    ~AppBackend() override;

    int tempo() const { return song_.tempo; }
    int loopBars() const { return song_.loopBars; }
    int channelCount() const { return song_.channelCount; }
    int patternCount() const { return song_.patternCount; }
    int activePattern() const { return song_.activePattern; }
    bool songMode() const { return song_.songMode; }
    int stepsPerBar() const { return song_.patterns[song_.activePattern].stepsPerBar; }
    int mixerTrackCount() const { return song_.mixerTrackCount; }
    bool playing() const { return engine_.playing(); }
    int playhead() const { return engine_.position(); }
    QString status() const { return status_; }
    bool dirty() const { return dirty_; }
    bool outputReady() const { return audioDisabled_ || output_.active(); }
    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    bool hasRecovery() const { return recoveryAvailable_; }
    QString projectPath() const { return currentPath_.toLocalFile(); }

    Q_INVOKABLE bool stepOn(int channel, int step) const;
    Q_INVOKABLE int velocity(int channel, int step) const;
    Q_INVOKABLE QString channelName(int channel) const;
    Q_INVOKABLE double channelGain(int channel) const;
    Q_INVOKABLE double channelPan(int channel) const;
    Q_INVOKABLE bool channelMute(int channel) const;
    Q_INVOKABLE bool channelSolo(int channel) const;
    Q_INVOKABLE int channelInstrument(int channel) const;
    Q_INVOKABLE int channelMixerTrack(int channel) const;
    Q_INVOKABLE int channelBaseNote(int channel) const;

    Q_INVOKABLE QString patternName(int pattern) const;
    Q_INVOKABLE int patternSteps(int pattern) const;
    Q_INVOKABLE int patternSwing(int pattern) const;

    Q_INVOKABLE int noteCount() const;
    Q_INVOKABLE int noteChannel(int index) const;
    Q_INVOKABLE int noteStart(int index) const;
    Q_INVOKABLE int noteLength(int index) const;
    Q_INVOKABLE int notePitch(int index) const;
    Q_INVOKABLE int noteVelocity(int index) const;
    Q_INVOKABLE int noteProbability(int index) const;

    Q_INVOKABLE int clipCount() const;
    Q_INVOKABLE int clipTrack(int index) const;
    Q_INVOKABLE int clipType(int index) const;
    Q_INVOKABLE int clipPattern(int index) const;
    Q_INVOKABLE int clipStartBar(int index) const;
    Q_INVOKABLE int clipLengthBars(int index) const;
    Q_INVOKABLE int clipColor(int index) const;
    Q_INVOKABLE bool clipMute(int index) const;

    Q_INVOKABLE QString mixerName(int track) const;
    Q_INVOKABLE double mixerVolume(int track) const;
    Q_INVOKABLE double mixerPan(int track) const;
    Q_INVOKABLE bool mixerMute(int track) const;
    Q_INVOKABLE bool mixerSolo(int track) const;
    Q_INVOKABLE double meter(int track) const;
    Q_INVOKABLE bool fileExists(const QUrl &url) const;

    Q_INVOKABLE void toggleStep(int channel, int step);
    Q_INVOKABLE void setStepVelocity(int channel, int step, int value);
    Q_INVOKABLE bool addNote(int channel, int start, int length, int pitch, int velocity);
    Q_INVOKABLE void removeNote(int index);
    Q_INVOKABLE void setNotePitch(int index, int pitch);
    Q_INVOKABLE void setNoteLength(int index, int length);
    Q_INVOKABLE void setNoteVelocity(int index, int value);

    Q_INVOKABLE bool addChannel();
    Q_INVOKABLE void removeChannel(int channel);
    Q_INVOKABLE void renameChannel(int channel, const QString &name);
    Q_INVOKABLE void setChannelGain(int channel, double value);
    Q_INVOKABLE void setChannelPan(int channel, double value);
    Q_INVOKABLE void toggleMute(int channel);
    Q_INVOKABLE void toggleSolo(int channel);
    Q_INVOKABLE void setChannelInstrument(int channel, int instrument);
    Q_INVOKABLE void setChannelMixerTrack(int channel, int track);
    Q_INVOKABLE void setChannelBaseNote(int channel, int pitch);

    Q_INVOKABLE bool addPattern();
    Q_INVOKABLE bool duplicatePattern();
    Q_INVOKABLE void selectPattern(int pattern);
    Q_INVOKABLE void renamePattern(int pattern, const QString &name);
    Q_INVOKABLE void setStepsPerBar(int steps);
    Q_INVOKABLE void setSwing(int value);

    Q_INVOKABLE bool addClip(int track, int pattern, int startBar, int lengthBars);
    Q_INVOKABLE bool addAutomationClip(int track, int startBar, int lengthBars,
                                       int targetType, int targetIndex);
    Q_INVOKABLE int automationType(int index) const;
    Q_INVOKABLE int automationIndex(int index) const;
    Q_INVOKABLE int automationPointCount(int index) const;
    Q_INVOKABLE int automationPointStep(int index, int point) const;
    Q_INVOKABLE int automationPointValue(int index, int point) const;
    Q_INVOKABLE bool addAutomationPoint(int index, int step, int value);
    Q_INVOKABLE bool setAutomationPoint(int index, int point, int step, int value);
    Q_INVOKABLE void setAutomationPointValue(int index, int step, int value);
    Q_INVOKABLE void removeAutomationPoint(int index, int step);
    Q_INVOKABLE bool setAutomationTarget(int index, int targetType, int targetIndex);
    Q_INVOKABLE void removeClip(int index);
    Q_INVOKABLE void resizeClip(int index, int lengthBars);
    Q_INVOKABLE void moveClip(int index, int track, int startBar);
    Q_INVOKABLE void setClipPattern(int index, int pattern);
    Q_INVOKABLE void toggleClipMute(int index);

    Q_INVOKABLE void setMixerVolume(int track, double value);
    Q_INVOKABLE void setMixerPan(int track, double value);
    Q_INVOKABLE void toggleMixerMute(int track);
    Q_INVOKABLE void toggleMixerSolo(int track);
    Q_INVOKABLE void renameMixerTrack(int track, const QString &name);
    Q_INVOKABLE void setSongMode(bool enabled);

    Q_INVOKABLE void beginGainEdit(int channel);
    Q_INVOKABLE void endGainEdit();
    Q_INVOKABLE void togglePlayback();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();

    Q_INVOKABLE bool save(const QUrl &url, bool allowOverwrite = false);
    Q_INVOKABLE bool saveCurrent();
    Q_INVOKABLE bool load(const QUrl &url);
    Q_INVOKABLE bool exportWav(const QUrl &url, int bars, bool allowOverwrite);
    Q_INVOKABLE void autosaveNow();
    Q_INVOKABLE bool restoreRecovery();
    Q_INVOKABLE void dismissRecovery();

public slots:
    void setTempo(int value);
    void setLoopBars(int value);

signals:
    void changed();
    void playheadChanged();
    void statusChanged();
    void dirtyChanged();
    void outputChanged();
    void historyChanged();
    void recoveryChanged();
    void pathChanged();

private:
    int noteAt(int channel, int step) const;
    bool validChannel(int channel) const { return channel >= 0 && channel < song_.channelCount; }
    bool validPattern(int pattern) const { return pattern >= 0 && pattern < song_.patternCount; }
    bool validClip(int index) const { return index >= 0 && index < song_.clipCount; }
    bool validMixerTrack(int track) const {
        return track >= 0 && track < song_.mixerTrackCount;
    }
    void setStatus(const QString &text);
    void markDirty();
    void pushUndo();
    void applySong(const Song &song);
    void applyAudio();
    QString recoveryPath() const;
    void checkRecovery();
    void clearRecovery();

    Song song_;
    Engine engine_;
    PipeWireOutput output_;
    QTimer playheadTimer_;
    QTimer meterTimer_;
    QUrl currentPath_;
    std::vector<Song> undo_;
    std::vector<Song> redo_;
    QString status_;
    bool dirty_ = false;
    bool recoveryAvailable_ = false;
    bool audioDisabled_ = false;
    int lastPlayhead_ = -1;
    int gainEditChannel_ = -1;
    QElapsedTimer lastGainChange_;
};
