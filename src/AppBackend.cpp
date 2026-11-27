#include "AppBackend.h"

#include "audio/WavExporter.h"
#include "core/Project.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QObject>
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
bool validChannel(int channel) { return channel >= 0 && channel < kChannelCount; }
bool validStep(int index) { return index >= 0 && index < kStepsPerBar; }
} // namespace

AppBackend::AppBackend(QObject *parent)
    : QObject(parent), engine_(48000), output_(engine_) {
    audioDisabled_ = qEnvironmentVariableIsSet("SLBEAT_NO_AUDIO");
    connect(&output_, &PipeWireOutput::outputStateChanged, this,
            [this](const QString &state, bool usable) {
                setStatus(usable ? QStringLiteral("PipeWire: %1").arg(state)
                                 : QStringLiteral("Audio problem: %1").arg(state));
                emit outputChanged();
            });

    if (audioDisabled_) {
        setStatus(QStringLiteral("Audio disabled for automated GUI checks; transport is silent."));
    } else {
        QString error;
        if (output_.start(48000, &error))
            setStatus(QStringLiteral("Starting PipeWire playback stream…"));
        else
            setStatus(QStringLiteral("Audio unavailable: %1").arg(error));
    }

    playheadTimer_.setInterval(40);
    connect(&playheadTimer_, &QTimer::timeout, this, [this] {
        const int position = engine_.position();
        if (position != lastPlayhead_) {
            lastPlayhead_ = position;
            emit playheadChanged();
        }
    });
    playheadTimer_.start();
    checkRecovery();
}

AppBackend::~AppBackend() {
    engine_.setPlaying(false);
}

void AppBackend::setStatus(const QString &text) {
    if (status_ == text) return;
    status_ = text;
    emit statusChanged();
}

void AppBackend::markDirty() {
    if (!dirty_) {
        dirty_ = true;
        emit dirtyChanged();
    }
}

void AppBackend::pushUndo() {
    undo_.push_back(pattern_);
    if (undo_.size() > 100) undo_.erase(undo_.begin());
    redo_.clear();
    emit historyChanged();
}

void AppBackend::applyAudio() {
    engine_.applyPattern(pattern_);
}

void AppBackend::applyPattern(const Pattern &pattern) {
    pattern_ = pattern;
    applyAudio();
    emit changed();
    emit playheadChanged();
}

bool AppBackend::stepOn(int channel, int index) const {
    return validChannel(channel) && validStep(index) && pattern_.channels[channel].on[index];
}

int AppBackend::velocity(int channel, int index) const {
    return validChannel(channel) && validStep(index)
               ? pattern_.channels[channel].velocity[index] : 0;
}

QString AppBackend::channelName(int channel) const {
    return validChannel(channel) ? pattern_.channels[channel].name : QString();
}

bool AppBackend::channelMute(int channel) const {
    return validChannel(channel) && pattern_.channels[channel].mute;
}

bool AppBackend::channelSolo(int channel) const {
    return validChannel(channel) && pattern_.channels[channel].solo;
}

double AppBackend::channelGain(int channel) const {
    return validChannel(channel) ? double(pattern_.channels[channel].gain) : 0.0;
}

bool AppBackend::fileExists(const QUrl &url) const {
    const QString path = url.toLocalFile();
    return !path.isEmpty() && QFile::exists(path);
}

void AppBackend::beginGainEdit(int channel) {
    if (!validChannel(channel) || gainEditChannel_ == channel) return;
    gainEditChannel_ = channel;
    pushUndo();
}

void AppBackend::endGainEdit() {
    gainEditChannel_ = -1;
}

void AppBackend::toggleStep(int channel, int index) {
    if (!validChannel(channel) || !validStep(index)) return;
    pushUndo();
    auto &step = pattern_.channels[channel].on[index];
    step = !step;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::setVelocity(int channel, int index, int value) {
    if (!validChannel(channel) || !validStep(index)) return;
    const auto clamped = quint8(std::clamp(value, 1, 127));
    if (pattern_.channels[channel].velocity[index] == clamped) return;
    pushUndo();
    pattern_.channels[channel].velocity[index] = clamped;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::toggleMute(int channel) {
    if (!validChannel(channel)) return;
    pushUndo();
    auto &mute = pattern_.channels[channel].mute;
    mute = !mute;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::toggleSolo(int channel) {
    if (!validChannel(channel)) return;
    pushUndo();
    auto &solo = pattern_.channels[channel].solo;
    solo = !solo;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::setChannelGain(int channel, double value) {
    if (!validChannel(channel) || !std::isfinite(value)) return;
    const auto clamped = float(std::clamp(value, 0.0, 1.0));
    if (pattern_.channels[channel].gain == clamped) return;
    const bool continuingEdit = gainEditChannel_ == channel &&
                                lastGainChange_.isValid() && lastGainChange_.elapsed() < 800;
    if (!continuingEdit) pushUndo();
    gainEditChannel_ = channel;
    lastGainChange_.restart();
    pattern_.channels[channel].gain = clamped;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::setTempo(int value) {
    const int clamped = std::clamp(value, 40, 240);
    if (pattern_.tempo == clamped) return;
    pushUndo();
    pattern_.tempo = clamped;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::setLoopBars(int value) {
    const int clamped = std::clamp(value, 1, 4);
    if (pattern_.loopBars == clamped) return;
    pushUndo();
    pattern_.loopBars = clamped;
    applyAudio();
    markDirty();
    emit changed();
}

void AppBackend::togglePlayback() {
    if (!audioDisabled_ && !output_.active()) {
        QString error;
        if (!output_.start(48000, &error)) {
            setStatus(QStringLiteral("Audio unavailable: %1").arg(error));
            return;
        }
    }
    engine_.setPlaying(!engine_.playing());
    setStatus(engine_.playing() ? QStringLiteral("Playing") : QStringLiteral("Stopped"));
    emit changed();
    emit playheadChanged();
}

void AppBackend::stop() {
    engine_.setPlaying(false);
    setStatus(QStringLiteral("Stopped"));
    emit changed();
    emit playheadChanged();
}

void AppBackend::undo() {
    if (undo_.empty()) return;
    redo_.push_back(pattern_);
    applyPattern(undo_.back());
    undo_.pop_back();
    markDirty();
    emit historyChanged();
    setStatus(QStringLiteral("Undo"));
}

void AppBackend::redo() {
    if (redo_.empty()) return;
    undo_.push_back(pattern_);
    applyPattern(redo_.back());
    redo_.pop_back();
    markDirty();
    emit historyChanged();
    setStatus(QStringLiteral("Redo"));
}

bool AppBackend::save(const QUrl &url, bool allowOverwrite) {
    const QString path = url.toLocalFile();
    QString error;
    if (!Project::writeAtomic(path, pattern_, allowOverwrite, &error)) {
        setStatus(QStringLiteral("Save failed: %1").arg(error));
        return false;
    }
    currentPath_ = QUrl::fromLocalFile(path);
    dirty_ = false;
    emit dirtyChanged();
    emit pathChanged();
    clearRecovery();
    setStatus(QStringLiteral("Saved %1").arg(path));
    return true;
}

bool AppBackend::saveCurrent() {
    if (currentPath_.isEmpty()) {
        setStatus(QStringLiteral("Use Save As to choose a project file first."));
        return false;
    }
    return save(currentPath_, true);
}

bool AppBackend::load(const QUrl &url) {
    const QString path = url.toLocalFile();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > Project::kMaxFileBytes) {
        setStatus(QStringLiteral("Could not read project or file is too large."));
        return false;
    }
    QString error;
    int version = 0;
    const auto parsed = Project::parse(file.readAll(), &error, &version);
    if (!parsed) {
        setStatus(QStringLiteral("Invalid project: %1").arg(error));
        return false;
    }
    engine_.setPlaying(false);
    undo_.clear();
    redo_.clear();
    emit historyChanged();
    applyPattern(*parsed);
    currentPath_ = QUrl::fromLocalFile(path);
    dirty_ = false;
    emit dirtyChanged();
    emit pathChanged();
    clearRecovery();
    setStatus(version == 1 ? QStringLiteral("Loaded a version 1 project; saving will upgrade it.")
                           : QStringLiteral("Project loaded."));
    return true;
}

bool AppBackend::exportWav(const QUrl &url, int bars, bool allowOverwrite) {
    QString error;
    if (!WavExporter::render(pattern_, url.toLocalFile(), bars, allowOverwrite, &error)) {
        setStatus(QStringLiteral("Export failed: %1").arg(error));
        return false;
    }
    setStatus(QStringLiteral("WAV exported to %1").arg(url.toLocalFile()));
    return true;
}

QString AppBackend::recoveryPath() const {
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return directory.isEmpty() ? QString() : directory + QStringLiteral("/autosave.slb");
}

void AppBackend::checkRecovery() {
    const QString path = recoveryPath();
    if (path.isEmpty() || !QFile::exists(path)) return;
    QFile file(path);
    QString error;
    if (file.open(QIODevice::ReadOnly) && Project::parse(file.readAll(), &error)) {
        recoveryAvailable_ = true;
        emit recoveryChanged();
    }
}

void AppBackend::clearRecovery() {
    const QString path = recoveryPath();
    if (!path.isEmpty()) QFile::remove(path);
    if (recoveryAvailable_) {
        recoveryAvailable_ = false;
        emit recoveryChanged();
    }
}

void AppBackend::autosaveNow() {
    const QString path = recoveryPath();
    if (path.isEmpty() || !QDir().mkpath(QFileInfo(path).absolutePath())) {
        setStatus(QStringLiteral("Autosave location is unavailable."));
        return;
    }
    QString error;
    if (!Project::writeAtomic(path, pattern_, true, &error)) {
        setStatus(QStringLiteral("Autosave failed: %1").arg(error));
        return;
    }
    if (!recoveryAvailable_) {
        recoveryAvailable_ = true;
        emit recoveryChanged();
    }
    setStatus(QStringLiteral("Autosaved recovery copy."));
}

bool AppBackend::restoreRecovery() {
    const QString path = recoveryPath();
    QFile file(path);
    QString error;
    if (!file.open(QIODevice::ReadOnly)) {
        setStatus(QStringLiteral("No recovery file is available."));
        return false;
    }
    const auto parsed = Project::parse(file.readAll(), &error);
    file.close();
    if (!parsed) {
        setStatus(QStringLiteral("Recovery file is invalid: %1").arg(error));
        return false;
    }
    applyPattern(*parsed);
    markDirty();
    // Recovered work has no trustworthy destination path. Clearing it prevents
    // a later Ctrl+S from overwriting whichever project happened to be open.
    currentPath_ = QUrl();
    emit pathChanged();
    clearRecovery();
    setStatus(QStringLiteral("Recovered unsaved work. Use Save As to choose a file."));
    return true;
}

void AppBackend::dismissRecovery() {
    const QString path = recoveryPath();
    if (!path.isEmpty()) QFile::remove(path);
    recoveryAvailable_ = false;
    emit recoveryChanged();
}
