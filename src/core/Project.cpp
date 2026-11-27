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

bool isReal(const QJsonValue &value) {
    return value.isDouble() && std::isfinite(value.toDouble());
}

QJsonObject reservedObject(const QByteArray &bytes) {
    if (bytes.isEmpty()) return {};
    QJsonParseError error{};
    const auto doc = QJsonDocument::fromJson(bytes, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) return {};
    return doc.object();
}

QString clipTypeName(int type) {
    switch (ClipType(type)) {
    case ClipType::Pattern: return QStringLiteral("pattern");
    case ClipType::Audio: return QStringLiteral("audio");
    case ClipType::Automation: return QStringLiteral("automation");
    }
    return QStringLiteral("pattern");
}

int clipTypeFromName(const QString &name) {
    if (name == QStringLiteral("audio")) return int(ClipType::Audio);
    if (name == QStringLiteral("automation")) return int(ClipType::Automation);
    return int(ClipType::Pattern);
}

QJsonObject mergePatternReserved(const PatternState &pattern, QJsonObject object) {
    if (pattern.reserved.isEmpty()) return object;
    QJsonParseError error{};
    const auto doc = QJsonDocument::fromJson(pattern.reserved, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) return object;
    const auto known = doc.object();
    for (auto it = known.constBegin(); it != known.constEnd(); ++it)
        object.insert(it.key(), it.value());
    return object;
}
} // namespace

namespace Project {

QByteArray serialize(const Song &song) {
    QJsonArray channels;
    for (int c = 0; c < song.channelCount; ++c) {
        const auto &channel = song.channels[c];
        channels.append(QJsonObject{{"name", channel.name},
                                     {"instrument", channel.instrument},
                                     {"baseNote", channel.baseNote},
                                     {"gain", double(channel.gain)},
                                     {"pan", double(channel.pan)},
                                     {"mute", channel.mute},
                                     {"solo", channel.solo},
                                     {"mixerTrack", channel.mixerTrack},
                                     {"color", channel.color}});
    }

    QJsonArray patterns;
    for (int p = 0; p < song.patternCount; ++p) {
        const auto &pattern = song.patterns[p];
        QJsonArray notes;
        for (int i = 0; i < pattern.noteCount; ++i) {
            const auto &note = pattern.notes[i];
            notes.append(QJsonObject{{"channel", note.channel},
                                      {"start", note.start},
                                      {"length", note.length},
                                      {"pitch", note.pitch},
                                      {"velocity", int(note.velocity)},
                                      {"probability", int(note.probability)}});
        }
        patterns.append(mergePatternReserved(
            pattern, QJsonObject{{"name", pattern.name},
                                  {"stepsPerBar", pattern.stepsPerBar},
                                  {"swing", pattern.swing},
                                  {"notes", notes}}));
    }

    QJsonArray clips;
    for (int i = 0; i < song.clipCount; ++i) {
        const auto &clip = song.clips[i];
        QJsonObject object{{"track", clip.track},
                           {"type", clipTypeName(clip.type)},
                           {"pattern", clip.pattern},
                           {"startBar", clip.startBar},
                           {"lengthBars", clip.lengthBars},
                           {"color", clip.color},
                           {"mute", clip.mute},
                           {"audioPath", clip.audioPath},
                           {"automationTarget", clip.automationTarget},
                           {"automationType", clip.automationType},
                           {"automationIndex", clip.automationIndex}};
        QJsonArray points;
        for (int point = 0; point < clip.automationPointCount; ++point)
            points.append(QJsonObject{{"step", clip.automationPoints[point].step},
                                       {"value", int(clip.automationPoints[point].value)}});
        object.insert("automationPoints", points);
        clips.append(object);
    }

    QJsonArray mixer;
    for (int t = 0; t < song.mixerTrackCount; ++t) {
        const auto &track = song.mixer[t];
        QJsonArray fx;
        for (int slot : track.fx) fx.append(slot);
        mixer.append(QJsonObject{{"name", track.name},
                                  {"volume", double(track.volume)},
                                  {"pan", double(track.pan)},
                                  {"mute", track.mute},
                                  {"solo", track.solo},
                                  {"color", track.color},
                                  {"fx", fx}});
    }

    QJsonObject root = reservedObject(song.reserved);
    root.insert("format", QStringLiteral("sl-beat3000"));
    root.insert("version", kCurrentVersion);
    root.insert("tempo", song.tempo);
    root.insert("loopBars", song.loopBars);
    root.insert("songMode", song.songMode);
    root.insert("channelCount", song.channelCount);
    root.insert("patternCount", song.patternCount);
    root.insert("activePattern", song.activePattern);
    root.insert("clipCount", song.clipCount);
    root.insert("mixerTrackCount", song.mixerTrackCount);
    root.insert("channels", channels);
    root.insert("patterns", patterns);
    root.insert("playlist", clips);
    root.insert("mixer", mixer);
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

std::optional<Song> parse(const QByteArray &bytes, QString *error, int *version) {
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
    if (root.value("format").toString() != QStringLiteral("sl-beat3000")) {
        fail(error, QObject::tr("Unrecognized project format."));
        return std::nullopt;
    }
    const auto versionValue = root.value("version");
    if (!isInteger(versionValue) || versionValue.toInt() < 1 ||
        versionValue.toInt() > kCurrentVersion) {
        fail(error, QObject::tr("Unsupported project version."));
        return std::nullopt;
    }
    const int fileVersion = versionValue.toInt();
    if (version) *version = fileVersion;

    const auto tempoValue = root.value("tempo");
    if (!isInteger(tempoValue) || tempoValue.toInt() < 40 || tempoValue.toInt() > 240) {
        fail(error, QObject::tr("Tempo must be an integer from 40 to 240 BPM."));
        return std::nullopt;
    }

    Song result;
    result.tempo = tempoValue.toInt();

    if (fileVersion == 1 || fileVersion == 2) {
        const auto legacyChannels = root.value(fileVersion == 1 ? "steps" : "channels");
        const auto legacyArray = legacyChannels.toArray();
        if (!legacyChannels.isArray() || legacyArray.size() != 4) {
            fail(error, QObject::tr("Legacy project must contain four channels."));
            return std::nullopt;
        }
        if (fileVersion == 2) {
            const auto loopValue = root.value("loopBars");
            if (!isInteger(loopValue) || loopValue.toInt() < 1 || loopValue.toInt() > 4) {
                fail(error, QObject::tr("Legacy loop length must be 1 to 4 bars."));
                return std::nullopt;
            }
            result.loopBars = loopValue.toInt();
        }
        for (int c = 0; c < 4; ++c) {
            const auto value = legacyArray[c];
            QJsonArray stepArray;
            if (fileVersion == 1) {
                stepArray = value.toArray();
                if (!value.isArray() || stepArray.size() != 16) {
                    fail(error, QObject::tr("Each legacy row must contain 16 steps."));
                    return std::nullopt;
                }
            } else {
                if (!value.isObject()) {
                    fail(error, QObject::tr("Legacy channel %1 is invalid.").arg(c + 1));
                    return std::nullopt;
                }
                const auto object = value.toObject();
                const auto name = object.value("name");
                const auto gain = object.value("gain");
                const auto mute = object.value("mute");
                const auto solo = object.value("solo");
                stepArray = object.value("steps").toArray();
                if (!name.isString() || name.toString().size() > 64 || !isReal(gain) ||
                    gain.toDouble() < 0.0 || gain.toDouble() > 1.0 ||
                    !mute.isBool() || !solo.isBool() || !object.value("steps").isArray() ||
                    stepArray.size() != 16) {
                    fail(error, QObject::tr("Legacy channel %1 has invalid fields.").arg(c + 1));
                    return std::nullopt;
                }
                result.channels[c].name = name.toString();
                result.channels[c].gain = float(gain.toDouble());
                result.channels[c].mute = mute.toBool();
                result.channels[c].solo = solo.toBool();
            }
            for (int i = 0; i < 16; ++i) {
                quint8 velocity = 96;
                bool on = false;
                if (fileVersion == 1) {
                    if (!stepArray[i].isBool()) {
                        fail(error, QObject::tr("Legacy steps must be booleans."));
                        return std::nullopt;
                    }
                    on = stepArray[i].toBool();
                } else {
                    if (!stepArray[i].isObject()) {
                        fail(error, QObject::tr("Legacy step %1 is invalid.").arg(i + 1));
                        return std::nullopt;
                    }
                    const auto step = stepArray[i].toObject();
                    if (!step.value("on").isBool() || !isInteger(step.value("velocity")) ||
                        step.value("velocity").toInt() < 1 ||
                        step.value("velocity").toInt() > 127) {
                        fail(error, QObject::tr("Legacy step %1 has an invalid velocity.").arg(i + 1));
                        return std::nullopt;
                    }
                    on = step.value("on").toBool();
                    velocity = quint8(step.value("velocity").toInt());
                }
                if (!on) continue;
                auto &pattern = result.patterns[0];
                if (pattern.noteCount >= kMaxNotesPerPattern) {
                    fail(error, QObject::tr("Too many notes in legacy project."));
                    return std::nullopt;
                }
                auto &note = pattern.notes[pattern.noteCount++];
                note.channel = c;
                note.start = i;
                note.length = 1;
                note.pitch = result.channels[c].baseNote;
                note.velocity = velocity;
                note.probability = 100;
            }
        }
    } else {
        const auto readInt = [&](const char *key, int low, int high, int &out) {
            const auto value = root.value(QString::fromLatin1(key));
            if (!isInteger(value) || value.toInt() < low || value.toInt() > high) {
                fail(error, QObject::tr("Project field %1 is out of range.").arg(key));
                return false;
            }
            out = value.toInt();
            return true;
        };
        const auto loopValue = root.value("loopBars");
        if (!isInteger(loopValue) || loopValue.toInt() < 1 || loopValue.toInt() > 16) {
            fail(error, QObject::tr("Loop length must be 1 to 16 bars."));
            return std::nullopt;
        }
        result.loopBars = loopValue.toInt();
        if (!root.value("songMode").isBool()) {
            fail(error, QObject::tr("songMode must be true or false."));
            return std::nullopt;
        }
        result.songMode = root.value("songMode").toBool();
        if (!readInt("channelCount", 1, kMaxChannels, result.channelCount) ||
            !readInt("patternCount", 1, kMaxPatterns, result.patternCount) ||
            !readInt("activePattern", 0, kMaxPatterns - 1, result.activePattern) ||
            !readInt("mixerTrackCount", 2, kMaxMixerTracks, result.mixerTrackCount) ||
            !readInt("clipCount", 0, kMaxPlaylistClips, result.clipCount))
            return std::nullopt;

        const auto channelArray = root.value("channels").toArray();
        const auto patternArray = root.value("patterns").toArray();
        const auto clipArray = root.value("playlist").toArray();
        const auto mixerArray = root.value("mixer").toArray();
        if (!root.value("channels").isArray() || channelArray.size() != result.channelCount ||
            !root.value("patterns").isArray() || patternArray.size() != result.patternCount ||
            !root.value("playlist").isArray() || clipArray.size() != result.clipCount ||
            !root.value("mixer").isArray() || mixerArray.size() != result.mixerTrackCount) {
            fail(error, QObject::tr("Project collections have inconsistent sizes."));
            return std::nullopt;
        }

        for (int c = 0; c < result.channelCount; ++c) {
            if (!channelArray[c].isObject()) {
                fail(error, QObject::tr("Channel %1 is not an object.").arg(c + 1));
                return std::nullopt;
            }
            const auto object = channelArray[c].toObject();
            const auto name = object.value("name");
            const auto gain = object.value("gain");
            const auto pan = object.value("pan");
            if (!name.isString() || name.toString().size() > 64 || !isReal(gain) ||
                !isReal(pan) || !object.value("instrument").isDouble() ||
                !object.value("baseNote").isDouble() ||
                !object.value("mixerTrack").isDouble() ||
                !object.value("color").isDouble() ||
                !object.value("mute").isBool() || !object.value("solo").isBool()) {
                fail(error, QObject::tr("Channel %1 has invalid fields.").arg(c + 1));
                return std::nullopt;
            }
            auto &channel = result.channels[c];
            channel.name = name.toString();
            channel.instrument = int(object.value("instrument").toDouble());
            channel.baseNote = int(object.value("baseNote").toDouble());
            channel.gain = float(gain.toDouble());
            channel.pan = float(pan.toDouble());
            channel.mute = object.value("mute").toBool();
            channel.solo = object.value("solo").toBool();
            channel.mixerTrack = int(object.value("mixerTrack").toDouble());
            channel.color = int(object.value("color").toDouble());
        }

        for (int p = 0; p < result.patternCount; ++p) {
            if (!patternArray[p].isObject()) {
                fail(error, QObject::tr("Pattern %1 is not an object.").arg(p + 1));
                return std::nullopt;
            }
            const auto object = patternArray[p].toObject();
            const auto name = object.value("name");
            const auto steps = object.value("stepsPerBar");
            const auto swing = object.value("swing");
            const auto notesValue = object.value("notes");
            const auto notes = notesValue.toArray();
            if (!name.isString() || name.toString().size() > 64 || !isInteger(steps) ||
                steps.toInt() < 4 || steps.toInt() > kMaxSteps || steps.toInt() % 4 != 0 ||
                !isInteger(swing) || swing.toInt() < 0 || swing.toInt() > 60 ||
                !notesValue.isArray() || notes.size() > kMaxNotesPerPattern) {
                fail(error, QObject::tr("Pattern %1 has invalid fields.").arg(p + 1));
                return std::nullopt;
            }
            auto &pattern = result.patterns[p];
            pattern.name = name.toString();
            pattern.stepsPerBar = steps.toInt();
            pattern.swing = swing.toInt();
            for (int i = 0; i < notes.size(); ++i) {
                if (!notes[i].isObject()) {
                    fail(error, QObject::tr("Note %1 of pattern %2 is invalid.").arg(i + 1).arg(p + 1));
                    return std::nullopt;
                }
                const auto n = notes[i].toObject();
                const auto velocity = n.value("velocity");
                const auto probability = n.value("probability");
                if (!isInteger(n.value("channel")) || !isInteger(n.value("start")) ||
                    !isInteger(n.value("length")) || !isInteger(n.value("pitch")) ||
                    !isInteger(velocity) || !isInteger(probability)) {
                    fail(error, QObject::tr("Note %1 has invalid numbers.").arg(i + 1));
                    return std::nullopt;
                }
                auto &note = pattern.notes[pattern.noteCount++];
                note.channel = int(n.value("channel").toDouble());
                note.start = int(n.value("start").toDouble());
                note.length = int(n.value("length").toDouble());
                note.pitch = int(n.value("pitch").toDouble());
                note.velocity = quint8(velocity.toInt());
                note.probability = quint8(probability.toInt());
            }
            static const std::set<QString> known{"name", "stepsPerBar", "swing", "notes"};
            QJsonObject unknown;
            for (auto it = object.constBegin(); it != object.constEnd(); ++it)
                if (!known.contains(it.key())) unknown.insert(it.key(), it.value());
            if (!unknown.isEmpty())
                pattern.reserved = QJsonDocument(unknown).toJson(QJsonDocument::Compact);
        }

        for (int i = 0; i < result.clipCount; ++i) {
            if (!clipArray[i].isObject()) {
                fail(error, QObject::tr("Playlist clip %1 is invalid.").arg(i + 1));
                return std::nullopt;
            }
            const auto object = clipArray[i].toObject();
            const auto type = object.value("type").toString();
            if (type != QStringLiteral("pattern") && type != QStringLiteral("audio") &&
                type != QStringLiteral("automation")) {
                fail(error, QObject::tr("Playlist clip has an unknown type."));
                return std::nullopt;
            }
            if (!object.value("track").isDouble() || !object.value("pattern").isDouble() ||
                !object.value("startBar").isDouble() || !object.value("lengthBars").isDouble() ||
                !object.value("color").isDouble() || !object.value("mute").isBool() ||
                !object.value("audioPath").isString() ||
                !object.value("automationTarget").isDouble()) {
                fail(error, QObject::tr("Playlist clip %1 has invalid fields.").arg(i + 1));
                return std::nullopt;
            }
            auto &clip = result.clips[i];
            clip.type = clipTypeFromName(type);
            clip.track = int(object.value("track").toDouble());
            clip.pattern = int(object.value("pattern").toDouble());
            clip.startBar = int(object.value("startBar").toDouble());
            clip.lengthBars = int(object.value("lengthBars").toDouble());
            clip.color = int(object.value("color").toDouble());
            clip.mute = object.value("mute").toBool();
            clip.audioPath = object.value("audioPath").toString();
            clip.automationTarget = int(object.value("automationTarget").toDouble());
            // v3 files have no automation curve; absent fields keep the safe
            // defaults. Present fields are type-checked, then range-checked by
            // validSong() together with the rest of the song.
            if (object.contains("automationType")) {
                if (!isInteger(object.value("automationType"))) {
                    fail(error, QObject::tr("Automation target type must be an integer."));
                    return std::nullopt;
                }
                clip.automationType = object.value("automationType").toInt();
            }
            if (object.contains("automationIndex")) {
                if (!isInteger(object.value("automationIndex"))) {
                    fail(error, QObject::tr("Automation target index must be an integer."));
                    return std::nullopt;
                }
                clip.automationIndex = object.value("automationIndex").toInt();
            }
            if (object.contains("automationPoints")) {
                const auto pointsValue = object.value("automationPoints");
                if (!pointsValue.isArray()) {
                    fail(error, QObject::tr("Automation points must be an array."));
                    return std::nullopt;
                }
                const auto points = pointsValue.toArray();
                if (points.size() > kMaxAutomationPoints) {
                    fail(error, QObject::tr("Too many automation points."));
                    return std::nullopt;
                }
                for (int point = 0; point < points.size(); ++point) {
                    if (!points[point].isObject()) {
                        fail(error, QObject::tr("Automation point %1 is invalid.").arg(point + 1));
                        return std::nullopt;
                    }
                    const auto value = points[point].toObject();
                    if (!isInteger(value.value("step")) || !isInteger(value.value("value")) ||
                        value.value("value").toInt() < 0 || value.value("value").toInt() > 100) {
                        fail(error, QObject::tr("Automation point %1 has invalid values.").arg(point + 1));
                        return std::nullopt;
                    }
                    auto &stored = clip.automationPoints[clip.automationPointCount++];
                    stored.step = value.value("step").toInt();
                    stored.value = quint8(value.value("value").toInt());
                }
            }
        }

        for (int t = 0; t < result.mixerTrackCount; ++t) {
            if (!mixerArray[t].isObject()) {
                fail(error, QObject::tr("Mixer track %1 is invalid.").arg(t + 1));
                return std::nullopt;
            }
            const auto object = mixerArray[t].toObject();
            const auto name = object.value("name");
            const auto volume = object.value("volume");
            const auto pan = object.value("pan");
            if (!name.isString() || name.toString().size() > 64 || !isReal(volume) ||
                !isReal(pan) || !object.value("mute").isBool() ||
                !object.value("solo").isBool() || !object.value("color").isDouble() ||
                !object.value("fx").isArray()) {
                fail(error, QObject::tr("Mixer track %1 has invalid fields.").arg(t + 1));
                return std::nullopt;
            }
            auto &track = result.mixer[t];
            track.name = name.toString();
            track.volume = float(volume.toDouble());
            track.pan = float(pan.toDouble());
            track.mute = object.value("mute").toBool();
            track.solo = object.value("solo").toBool();
            track.color = int(object.value("color").toDouble());
            const auto fx = object.value("fx").toArray();
            if (fx.size() > kMaxFxSlots) {
                fail(error, QObject::tr("Mixer track has too many FX slots."));
                return std::nullopt;
            }
            for (int s = 0; s < fx.size(); ++s) {
                if (!isInteger(fx[s])) {
                    fail(error, QObject::tr("FX slot must be an integer."));
                    return std::nullopt;
                }
                track.fx[s] = fx[s].toInt();
            }
        }
    }

    if (!validSong(result, error)) return std::nullopt;

    static const std::set<QString> known{"format", "version", "tempo", "loopBars",
                                          "channels", "steps", "patterns", "playlist",
                                          "mixer", "songMode", "channelCount",
                                          "patternCount", "activePattern", "clipCount",
                                          "mixerTrackCount"};
    QJsonObject unknown;
    for (auto it = root.constBegin(); it != root.constEnd(); ++it)
        if (!known.contains(it.key())) unknown.insert(it.key(), it.value());
    if (!unknown.isEmpty())
        result.reserved = QJsonDocument(unknown).toJson(QJsonDocument::Compact);

    return result;
}

bool writeAtomic(const QString &path, const Song &song, bool allowOverwrite,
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
    const auto bytes = serialize(song);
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
