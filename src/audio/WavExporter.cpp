#include "WavExporter.h"

#include "Engine.h"

#include <QFile>
#include <QObject>
#include <algorithm>
#include <cmath>
#include <vector>
#include <sndfile.h>

namespace {
void fail(QString *error, const QString &text) {
    if (error) *error = text;
}
} // namespace

namespace WavExporter {

bool render(const Song &song, const QString &path, int bars,
            bool allowOverwrite, QString *error, int sampleRate) {
    if (path.isEmpty()) {
        fail(error, QObject::tr("Choose a local WAV filename."));
        return false;
    }
    if (bars < 1 || bars > 16) {
        fail(error, QObject::tr("Export length must be 1 to 16 bars."));
        return false;
    }
    if (!allowOverwrite && QFile::exists(path)) {
        fail(error, QObject::tr("That WAV already exists. Choose another name."));
        return false;
    }

    const int rate = std::clamp(sampleRate, 8000, 192000);
    SF_INFO info{};
    info.samplerate = rate;
    info.channels = Engine::kOutputChannels;
    info.format = SF_FORMAT_WAV | SF_FORMAT_PCM_16;

    SNDFILE *file = sf_open(path.toUtf8().constData(), SFM_WRITE, &info);
    if (!file) {
        fail(error, QObject::tr("Could not create WAV: %1").arg(QString::fromLatin1(sf_strerror(nullptr))));
        return false;
    }

    Engine engine(rate);
    engine.applySong(song);
    engine.setPlaying(true);
    const double stepFrames = double(rate) * 15.0 / double(std::clamp(song.tempo, 40, 240));
    const int stepsPerBar = song.patterns[song.activePattern].stepsPerBar;
    const int totalFrames = std::max(1, int(std::lround(stepFrames * stepsPerBar * bars)));

    constexpr int kChunkFrames = 4096;
    std::vector<float> buffer(size_t(kChunkFrames) * Engine::kOutputChannels);
    int written = 0;
    bool ok = true;
    while (written < totalFrames) {
        const int chunk = std::min(kChunkFrames, totalFrames - written);
        engine.render(buffer.data(), chunk);
        const auto count = sf_writef_float(file, buffer.data(), chunk);
        if (count != chunk) {
            fail(error, QObject::tr("WAV write failed: %1").arg(QString::fromLatin1(sf_strerror(file))));
            ok = false;
            break;
        }
        written += chunk;
    }
    if (sf_close(file) != 0 && ok) {
        fail(error, QObject::tr("Could not finalize WAV file."));
        ok = false;
    }
    return ok;
}

} // namespace WavExporter
