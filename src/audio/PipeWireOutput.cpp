#include "PipeWireOutput.h"

#include <QMetaObject>
#include <QString>
#include <QtGlobal>

#include <pipewire/pipewire.h>
#include <pipewire/thread-loop.h>
#include <spa/param/audio/format-utils.h>
#include <spa/param/audio/raw-utils.h>
#include <spa/pod/builder.h>
#include <spa/utils/keys.h>
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace {
void report(PipeWireOutput *self, const QString &state, bool usable) {
    QMetaObject::invokeMethod(self, [self, state, usable] {
        emit self->outputStateChanged(state, usable);
    }, Qt::QueuedConnection);
}
} // namespace

PipeWireOutput::PipeWireOutput(Engine &engine, QObject *parent)
    : QObject(parent), engine_(engine) {}

PipeWireOutput::~PipeWireOutput() {
    stop();
    if (loop_) {
        pw_thread_loop_destroy(loop_);
        loop_ = nullptr;
    }
}

void PipeWireOutput::process(void *data) {
    auto *self = static_cast<PipeWireOutput *>(data);
    pw_buffer *buffer = nullptr;
    while ((buffer = pw_stream_dequeue_buffer(self->stream_)) != nullptr) {
        spa_data &data0 = buffer->buffer->datas[0];
        const int bytesPerFrame = int(sizeof(float)) * Engine::kOutputChannels;
        const int frames = data0.data ? int(data0.maxsize) / bytesPerFrame : 0;
        if (frames > 0) {
            self->engine_.render(static_cast<float *>(data0.data), frames);
            data0.chunk->offset = 0;
            data0.chunk->size = frames * bytesPerFrame;
        }
        pw_stream_queue_buffer(self->stream_, buffer);
    }
}

void PipeWireOutput::stateChanged(void *data, pw_stream_state, pw_stream_state state,
                                  const char *error) {
    auto *self = static_cast<PipeWireOutput *>(data);
    const QString name = QString::fromUtf8(pw_stream_state_as_string(state));
    const QString detail = error ? QString::fromUtf8(error) : QString();
    const bool usable = state == PW_STREAM_STATE_STREAMING;
    if (qEnvironmentVariableIsSet("SLBEAT_DEBUG_AUDIO"))
        fprintf(stderr, "PipeWire state: %s%s%s%s\n", qPrintable(name),
                detail.isEmpty() ? "" : " (", qPrintable(detail),
                detail.isEmpty() ? "" : ")");
    report(self, detail.isEmpty() ? name : name + QStringLiteral(": ") + detail, usable);
}

void PipeWireOutput::paramChanged(void *data, uint32_t id, const spa_pod *param) {
    auto *self = static_cast<PipeWireOutput *>(data);
    if (id != SPA_PARAM_Format || !param) return;
    spa_audio_info_raw info{};
    if (spa_format_audio_raw_parse(param, &info) && info.rate > 0) {
        if (qEnvironmentVariableIsSet("SLBEAT_DEBUG_AUDIO"))
            fprintf(stderr, "PipeWire format: rate=%u channels=%u\n", info.rate, info.channels);
        self->engine_.setSampleRate(int(info.rate));
    }
}

bool PipeWireOutput::start(int sampleRate, QString *error) {
    if (stream_) return true;
    static const bool initialized = [] {
        pw_init(nullptr, nullptr);
        return true;
    }();
    Q_UNUSED(initialized);
    if (!loop_) {
        loop_ = pw_thread_loop_new("sl-beat3000-audio", nullptr);
        if (!loop_) {
            if (error) *error = QStringLiteral("Could not create a PipeWire event loop.");
            return false;
        }
    }
    if (pw_thread_loop_start(loop_) < 0) {
        if (error) *error = QStringLiteral("Could not start the PipeWire audio thread.");
        return false;
    }

    pw_thread_loop_lock(loop_);
    auto *properties = pw_properties_new(
        PW_KEY_MEDIA_NAME, "SL Beat3000",
        PW_KEY_MEDIA_TYPE, "Audio",
        PW_KEY_MEDIA_CATEGORY, "Playback",
        PW_KEY_MEDIA_ROLE, "Music",
        PW_KEY_NODE_LATENCY, "1024/48000",
        PW_KEY_APP_NAME, "SL Beat3000",
        nullptr);

    events_ = pw_stream_events{};
    events_.version = PW_VERSION_STREAM_EVENTS;
    events_.state_changed = &stateChanged;
    events_.param_changed = &paramChanged;
    events_.process = &process;

    stream_ = pw_stream_new_simple(pw_thread_loop_get_loop(loop_), "sl-beat3000-playback",
                                   properties, &events_, this);
    if (!stream_) {
        pw_thread_loop_unlock(loop_);
        pw_thread_loop_stop(loop_);
        if (error) *error = QStringLiteral("Could not create a PipeWire playback stream.");
        return false;
    }

    uint8_t formatBuffer[1024];
    spa_pod_builder formatBuilder = SPA_POD_BUILDER_INIT(formatBuffer, sizeof(formatBuffer));
    uint32_t positions[2] = {SPA_AUDIO_CHANNEL_FL, SPA_AUDIO_CHANNEL_FR};
    const spa_pod *format = reinterpret_cast<const spa_pod *>(spa_pod_builder_add_object(
        &formatBuilder, SPA_TYPE_OBJECT_Format, SPA_PARAM_EnumFormat,
        SPA_FORMAT_mediaType, SPA_POD_Id(SPA_MEDIA_TYPE_audio),
        SPA_FORMAT_mediaSubtype, SPA_POD_Id(SPA_MEDIA_SUBTYPE_raw),
        SPA_FORMAT_AUDIO_format, SPA_POD_Id(SPA_AUDIO_FORMAT_F32),
        SPA_FORMAT_AUDIO_rate, SPA_POD_Int(sampleRate),
        SPA_FORMAT_AUDIO_channels, SPA_POD_Int(Engine::kOutputChannels),
        SPA_FORMAT_AUDIO_position,
        SPA_POD_Array(sizeof(uint32_t), SPA_TYPE_Id, 2, positions)));

    const spa_pod *params[1] = {format};
    const auto flags = static_cast<pw_stream_flags>(
        PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS | PW_STREAM_FLAG_RT_PROCESS);
    const int result = pw_stream_connect(stream_, PW_DIRECTION_OUTPUT, PW_ID_ANY,
                                         flags, params, 1);
    if (result >= 0) pw_stream_set_active(stream_, true);
    pw_thread_loop_unlock(loop_);

    if (result < 0) {
        stop();
        if (error) *error = QString::fromUtf8(strerror(-result));
        return false;
    }
    return true;
}

void PipeWireOutput::stop() {
    if (!loop_) return;
    pw_thread_loop_lock(loop_);
    if (stream_) {
        pw_stream_destroy(stream_);
        stream_ = nullptr;
    }
    pw_thread_loop_unlock(loop_);
    pw_thread_loop_stop(loop_);
}
