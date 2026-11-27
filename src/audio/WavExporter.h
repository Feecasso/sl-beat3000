#pragma once

#include "../core/Pattern.h"

#include <QString>

namespace WavExporter {
// Deterministic offline render using the same Engine and voices as playback.
// Writes a 16-bit PCM WAV at the requested sample rate.
bool render(const Pattern &pattern, const QString &path, int bars,
            bool allowOverwrite, QString *error, int sampleRate = 48000);
} // namespace WavExporter
