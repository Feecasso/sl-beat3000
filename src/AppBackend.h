#pragma once

#include "audio/Engine.h"
#include "audio/PipeWireOutput.h"
#include "core/Pattern.h"

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <vector>

// UI-facing controller. Owns the authoritative Pattern, a lock-free audio
// engine mirror, undo history, persistence, autosave, and offline export.
class AppBackend : public QObject {
    Q_OBJECT
    Q_PROPERTY(int tempo READ tempo WRITE setTempo NOTIFY changed)
    Q_PROPERTY(int loopBars READ loopBars WRITE setLoopBars NOTIFY changed)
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

    int tempo() const { return pattern_.tempo; }
    int loopBars() const { return pattern_.loopBars; }
    bool playing() const { return engine_.playing(); }
    int playhead() const { return engine_.position(); }
    QString status() const { return status_; }
    bool dirty() const { return dirty_; }
    bool outputReady() const { return audioDisabled_ || output_.active(); }
    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    bool hasRecovery() const { return recoveryAvailable_; }
    QString projectPath() const { return currentPath_.toLocalFile(); }

    Q_INVOKABLE bool stepOn(int channel, int index) const;
    Q_INVOKABLE int velocity(int channel, int index) const;
    Q_INVOKABLE QString channelName(int channel) const;
    Q_INVOKABLE bool channelMute(int channel) const;
    Q_INVOKABLE bool channelSolo(int channel) const;
    Q_INVOKABLE double channelGain(int channel) const;
    Q_INVOKABLE bool fileExists(const QUrl &url) const;

    Q_INVOKABLE void beginGainEdit(int channel);
    Q_INVOKABLE void endGainEdit();
    Q_INVOKABLE void toggleStep(int channel, int index);
    Q_INVOKABLE void setVelocity(int channel, int index, int value);
    Q_INVOKABLE void toggleMute(int channel);
    Q_INVOKABLE void toggleSolo(int channel);
    Q_INVOKABLE void setChannelGain(int channel, double value);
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
    void setStatus(const QString &text);
    void markDirty();
    void pushUndo();
    void applyPattern(const Pattern &pattern);
    void applyAudio();
    QString recoveryPath() const;
    void checkRecovery();
    void clearRecovery();

    Pattern pattern_;
    Engine engine_;
    PipeWireOutput output_;
    QTimer playheadTimer_;
    QUrl currentPath_;
    std::vector<Pattern> undo_;
    std::vector<Pattern> redo_;
    QString status_;
    bool dirty_ = false;
    bool recoveryAvailable_ = false;
    bool audioDisabled_ = false;
    int lastPlayhead_ = -1;
    int gainEditChannel_ = -1;
    QElapsedTimer lastGainChange_;
};
