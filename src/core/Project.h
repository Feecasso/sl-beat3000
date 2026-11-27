#pragma once

#include "Pattern.h"

#include <QByteArray>
#include <QString>
#include <optional>

namespace Project {
inline constexpr int kMaxFileBytes = 8 * 1024 * 1024;
inline constexpr int kCurrentVersion = 3;

QByteArray serialize(const Song &song);
// Returns std::nullopt and fills error for any malformed or unsupported file.
std::optional<Song> parse(const QByteArray &bytes, QString *error, int *version = nullptr);
bool writeAtomic(const QString &path, const Song &song, bool allowOverwrite,
                  QString *error);
} // namespace Project
