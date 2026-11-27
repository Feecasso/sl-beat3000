#pragma once

#include "Engine.h"

#include <QObject>

#include <pipewire/stream.h>

struct pw_thread_loop;
struct spa_pod;

// Native PipeWire playback stream. The process callback renders directly into
// PipeWire buffers; no Qt, allocation, or blocking calls occur in that path.
class PipeWireOutput : public QObject {
    Q_OBJECT
public:
    explicit PipeWireOutput(Engine &engine, QObject *parent = nullptr);
    ~PipeWireOutput() override;

    bool start(int sampleRate, QString *error);
    void stop();
    bool active() const { return stream_ != nullptr; }

signals:
    void outputStateChanged(const QString &state, bool usable);

private:
    static void process(void *data);
    static void stateChanged(void *data, pw_stream_state oldState,
                             pw_stream_state state, const char *error);
    static void paramChanged(void *data, uint32_t id, const spa_pod *param);

    Engine &engine_;
    pw_thread_loop *loop_ = nullptr;
    pw_stream *stream_ = nullptr;
    pw_stream_events events_{}; // Must outlive the stream's listener hook.
};
