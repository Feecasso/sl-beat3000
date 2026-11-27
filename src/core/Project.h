#pragma once

#include "Pattern.h"

#include <QByteArray>
#include <QString>
#include <optional>

namespace Project {
inline constexpr int kMaxFileBytes = 4 * 1024 * 1024;
inline constexpr int kCurrentVersion = 2;

QByteArray serialize(const Pattern &pattern);
// Returns std::nullopt and fills error for any malformed or unsupported file.
std::optional<Pattern> parse(const QByteArray &bytes, QString *error, int *version = nullptr);
bool writeAtomic(const QString &path, const Pattern &pattern, bool allowOverwrite,
                 QString *error);
} // namespace Project
