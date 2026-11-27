#include "Project.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QSaveFile>
#include <cmath>
#include <set>

namespace {
void fail(QString *error, const QString &text) {
    if (error) *error = text;
}

bool isInteger(const QJsonValue &value) {
    return value.isDouble() && std::isfinite(value.toDouble()) &&
           value.toDouble() == std::floor(value.toDouble());
}

QJsonObject reservedObject(const QByteArray &bytes) {
    if (bytes.isEmpty()) return {};
    QJsonParseError error{};
    const auto doc = QJsonDocument::fromJson(bytes, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) return {};
    return doc.object();
}
} // namespace

namespace Project {

QByteArray serialize(const Pattern &pattern) {
    QJsonArray channels;
    for (int c = 0; c < kChannelCount; ++c) {
        const auto &channel = pattern.channels[c];
        QJsonArray steps;
        for (int i = 0; i < kStepsPerBar; ++i) {
            steps.append(QJsonObject{{"on", channel.on[i]},
                                      {"velocity", int(channel.velocity[i])}});
        }
        channels.append(QJsonObject{{"name", channel.name},
                                     {"gain", double(channel.gain)},
                                     {"mute", channel.mute},
                                     {"solo", channel.solo},
                                     {"steps", steps}});
    }

    QJsonObject root = reservedObject(pattern.reserved);
    root.insert("format", "sl-beat3000");
    root.insert("version", kCurrentVersion);
    root.insert("tempo", pattern.tempo);
    root.insert("loopBars", pattern.loopBars);
    root.insert("channels", channels);
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

std::optional<Pattern> parse(const QByteArray &bytes, QString *error, int *version) {
    if (version) *version = 0;
    if (bytes.isEmpty() || bytes.size() > kMaxFileBytes) {
        fail(error, QObject::tr("Project is empty or too large."));
        return std::nullopt;
    }
    QJsonParseError parseError{};
    const auto doc = QJsonDocument::fromJson(bytes, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        fail(error, QObject::tr("Project is not valid JSON."));
        return std::nullopt;
    }
    const auto root = doc.object();
    if (root.value("format").toString() != "sl-beat3000") {
        fail(error, QObject::tr("Unrecognized project format."));
        return std::nullopt;
    }
    const auto versionValue = root.value("version");
    if (!isInteger(versionValue) || (versionValue.toInt() != 1 && versionValue.toInt() != 2)) {
        fail(error, QObject::tr("Unsupported project version."));
        return std::nullopt;
    }
    const int fileVersion = versionValue.toInt();

    Pattern result;
    const auto tempoValue = root.value("tempo");
    if (!isInteger(tempoValue) || tempoValue.toInt() < 40 || tempoValue.toInt() > 240) {
        fail(error, QObject::tr("Tempo must be an integer from 40 to 240 BPM."));
        return std::nullopt;
    }
    result.tempo = tempoValue.toInt();

    if (fileVersion == 1) {
        const auto rows = root.value("steps").toArray();
        if (rows.size() != kChannelCount) {
            fail(error, QObject::tr("Expected four step rows."));
            return std::nullopt;
        }
        for (int c = 0; c < kChannelCount; ++c) {
            const auto row = rows[c].toArray();
            if (!rows[c].isArray() || row.size() != kStepsPerBar) {
                fail(error, QObject::tr("Each row must contain 16 steps."));
                return std::nullopt;
            }
            for (int i = 0; i < kStepsPerBar; ++i) {
                if (!row[i].isBool()) {
                    fail(error, QObject::tr("Step values must be true or false."));
                    return std::nullopt;
                }
                result.channels[c].on[i] = row[i].toBool();
            }
        }
    } else {
        const auto loopValue = root.value("loopBars");
        if (!isInteger(loopValue) || loopValue.toInt() < 1 || loopValue.toInt() > 4) {
            fail(error, QObject::tr("Loop length must be an integer from 1 to 4 bars."));
            return std::nullopt;
        }
        result.loopBars = loopValue.toInt();

        const auto channels = root.value("channels");
        const QJsonArray channelArray = channels.toArray();
        if (!channels.isArray() || channelArray.size() != kChannelCount) {
            fail(error, QObject::tr("Project must contain four channels."));
            return std::nullopt;
        }
        for (int c = 0; c < kChannelCount; ++c) {
            if (!channelArray[c].isObject()) {
                fail(error, QObject::tr("Channel %1 is not an object.").arg(c + 1));
                return std::nullopt;
            }
            const QJsonObject object = channelArray[c].toObject();
            const auto name = object.value("name");
            const auto gain = object.value("gain");
            const auto mute = object.value("mute");
            const auto solo = object.value("solo");
            const auto steps = object.value("steps");
            const QJsonArray stepArray = steps.toArray();
            if (!name.isString() || name.toString().size() > 64 ||
                !gain.isDouble() || !std::isfinite(gain.toDouble()) ||
                gain.toDouble() < 0.0 || gain.toDouble() > 1.0 ||
                !mute.isBool() || !solo.isBool() ||
                !steps.isArray() || stepArray.size() != kStepsPerBar) {
                fail(error, QObject::tr("Channel %1 has invalid fields.").arg(c + 1));
                return std::nullopt;
            }
            auto &channel = result.channels[c];
            channel.name = name.toString();
            channel.gain = float(gain.toDouble());
            channel.mute = mute.toBool();
            channel.solo = solo.toBool();
            for (int i = 0; i < kStepsPerBar; ++i) {
                if (!stepArray[i].isObject()) {
                    fail(error, QObject::tr("Step %1 of channel %2 is invalid.").arg(i + 1).arg(c + 1));
                    return std::nullopt;
                }
                const QJsonObject step = stepArray[i].toObject();
                const auto on = step.value("on");
                const auto velocity = step.value("velocity");
                if (!on.isBool() || !isInteger(velocity) ||
                    velocity.toInt() < 1 || velocity.toInt() > 127) {
                    fail(error, QObject::tr("Step %1 of channel %2 has an invalid on/velocity value.").arg(i + 1).arg(c + 1));
                    return std::nullopt;
                }
                channel.on[i] = on.toBool();
                channel.velocity[i] = quint8(velocity.toInt());
            }
        }
    }

    // Keep fields this version does not understand so a later save does not
    // silently discard them. Known keys are overwritten during serialization.
    static const std::set<QString> known{"format", "version", "tempo",
                                          "loopBars", "channels", "steps"};
    QJsonObject unknown;
    for (auto it = root.constBegin(); it != root.constEnd(); ++it) {
        if (!known.contains(it.key())) unknown.insert(it.key(), it.value());
    }
    if (!unknown.isEmpty())
        result.reserved = QJsonDocument(unknown).toJson(QJsonDocument::Compact);

    if (version) *version = fileVersion;
    return result;
}

bool writeAtomic(const QString &path, const Pattern &pattern, bool allowOverwrite,
                 QString *error) {
    if (path.isEmpty()) {
        fail(error, QObject::tr("Choose a local project filename."));
        return false;
    }
    if (!allowOverwrite && QFile::exists(path)) {
        fail(error, QObject::tr("That file already exists. Choose another name."));
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        fail(error, file.errorString());
        return false;
    }
    const auto bytes = serialize(pattern);
    if (file.write(bytes) != bytes.size()) {
        fail(error, file.errorString());
        return false;
    }
    if (!file.commit()) {
        fail(error, file.errorString());
        return false;
    }
    return true;
}

} // namespace Project
