#include "tests.h"

#include "../src/core/Project.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

namespace {
void addNote(Song &song, int pattern, int channel, int start, int pitch,
             quint8 velocity = 96, int length = 1) {
    auto &notes = song.patterns[pattern];
    auto &note = notes.notes[notes.noteCount++];
    note.channel = channel;
    note.start = start;
    note.length = length;
    note.pitch = pitch;
    note.velocity = velocity;
    note.probability = 100;
}
} // namespace

void Tests::projectRoundTrip() {
    Song song;
    song.tempo = 147;
    song.loopBars = 4;
    song.channelCount = 5;
    song.mixerTrackCount = 6;
    song.mixer[5].name = QStringLiteral("Bass bus");
    song.channels[4].name = QStringLiteral("Bass");
    song.channels[4].instrument = int(InstrumentType::Bass);
    song.channels[4].pan = -0.4f;
    song.channels[4].mixerTrack = 5;
    addNote(song, 0, 0, 3, 36, 111);
    addNote(song, 0, 3, 0, 60, 88, 4);
    song.patterns[0].stepsPerBar = 32;
    song.patterns[0].swing = 22;
    song.patterns[1].name = QStringLiteral("Verse");
    addNote(song, 1, 3, 8, 67, 101);
    song.patternCount = 2;
    song.activePattern = 1;
    auto &clip = song.clips[song.clipCount++];
    clip.track = 1;
    clip.pattern = 1;
    clip.startBar = 2;
    clip.lengthBars = 4;
    song.reserved = "{\"futureField\":42}";

    const auto bytes = Project::serialize(song);
    QString error;
    const auto parsed = Project::parse(bytes, &error);
    QVERIFY2(parsed.has_value(), qPrintable(error));
    QCOMPARE(*parsed, song);

    const auto doc = QJsonDocument::fromJson(bytes);
    QCOMPARE(doc.object().value("version").toInt(), Project::kCurrentVersion);
    QCOMPARE(doc.object().value("futureField").toInt(), 42);
}

void Tests::projectLegacyMigration() {
    QJsonArray rows;
    for (int c = 0; c < 4; ++c) {
        QJsonArray row;
        for (int i = 0; i < 16; ++i) row.append(c == 1 && i == 4);
        rows.append(row);
    }
    const QJsonObject v1{{"format", "sl-beat3000"}, {"version", 1},
                         {"tempo", 123}, {"steps", rows}};
    QString error;
    int version = 0;
    const auto legacy = Project::parse(QJsonDocument(v1).toJson(), &error, &version);
    QVERIFY2(legacy.has_value(), qPrintable(error));
    QCOMPARE(version, 1);
    QCOMPARE(legacy->tempo, 123);
    QCOMPARE(legacy->patterns[0].noteCount, 1);
    QCOMPARE(legacy->patterns[0].notes[0].channel, 1);
    QCOMPARE(legacy->patterns[0].notes[0].start, 4);

    QJsonArray channels;
    for (int c = 0; c < 4; ++c) {
        QJsonArray steps;
        for (int i = 0; i < 16; ++i)
            steps.append(QJsonObject{{"on", c == 0 && i == 8}, {"velocity", 77}});
        channels.append(QJsonObject{{"name", QStringLiteral("Legacy %1").arg(c)},
                                     {"gain", 0.5}, {"mute", false}, {"solo", c == 3},
                                     {"steps", steps}});
    }
    const QJsonObject v2{{"format", "sl-beat3000"}, {"version", 2},
                         {"tempo", 111}, {"loopBars", 3}, {"channels", channels}};
    const auto upgraded = Project::parse(QJsonDocument(v2).toJson(), &error, &version);
    QVERIFY2(upgraded.has_value(), qPrintable(error));
    QCOMPARE(version, 2);
    QCOMPARE(upgraded->loopBars, 3);
    QCOMPARE(upgraded->channelCount, 4);
    QCOMPARE(upgraded->patternCount, 1);
    QCOMPARE(upgraded->patterns[0].noteCount, 1);
    QCOMPARE(upgraded->patterns[0].notes[0].velocity, quint8(77));
    QVERIFY(upgraded->channels[3].solo);
    const auto upgradedJson = QJsonDocument::fromJson(Project::serialize(*upgraded)).object();
    QCOMPARE(upgradedJson.value("version").toInt(), Project::kCurrentVersion);
}

void Tests::projectMalformed() {
    const QList<QByteArray> cases{
        QByteArray(""),
        QByteArray("{broken"),
        QByteArray("[]"),
        QByteArray("{\"format\":\"other\",\"version\":3}"),
        QByteArray("{\"format\":\"sl-beat3000\",\"version\":5}"),
        QByteArray("{\"format\":\"sl-beat3000\",\"version\":3,\"tempo\":\"fast\"}"),
        QByteArray("{\"format\":\"sl-beat3000\",\"version\":3,\"tempo\":20}"),
        QByteArray("{\"format\":\"sl-beat3000\",\"version\":2,\"tempo\":120,\"channels\":[]}"),
        QByteArray("{\"format\":\"sl-beat3000\",\"version\":1,\"tempo\":120,\"steps\":[[],[],[],[]]}"),
    };
    for (const auto &input : cases) {
        QString error;
        QVERIFY(!Project::parse(input, &error).has_value());
        QVERIFY(!error.isEmpty());
    }

    auto invalid = QJsonDocument::fromJson(Project::serialize(Song{})).object();
    auto channels = invalid.value("channels").toArray();
    auto channel = channels[0].toObject();
    channel.insert("gain", 4.0);
    channels[0] = channel;
    invalid.insert("channels", channels);
    QString error;
    QVERIFY(!Project::parse(QJsonDocument(invalid).toJson(), &error).has_value());
    QVERIFY(error.contains("Channel"));
}

void Tests::projectAtomicSave() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath("project.slb");
    Song song;
    song.tempo = 99;
    QString error;
    QVERIFY(Project::writeAtomic(path, song, false, &error));
    QVERIFY(!Project::writeAtomic(path, song, false, &error));
    song.tempo = 100;
    QVERIFY(Project::writeAtomic(path, song, true, &error));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto parsed = Project::parse(file.readAll(), &error);
    QVERIFY2(parsed.has_value(), qPrintable(error));
    QCOMPARE(parsed->tempo, 100);
}

void Tests::projectOversize() {
    QVERIFY(!Project::parse(QByteArray(Project::kMaxFileBytes + 1, 'x'), nullptr).has_value());
}

void Tests::projectAutomationRoundTrip() {
    Song song;
    song.songMode = true;
    addNote(song, 0, 0, 0, 36);
    auto &clip = song.clips[song.clipCount++];
    clip.track = 1;
    clip.type = int(ClipType::Automation);
    clip.startBar = 0;
    clip.lengthBars = 2;
    clip.color = 7;
    clip.automationType = int(AutomationTarget::MixerVolume);
    clip.automationIndex = 1;
    clip.automationPointCount = 3;
    clip.automationPoints[0] = {0, 0};
    clip.automationPoints[1] = {8, 100};
    clip.automationPoints[2] = {31, 50};

    QString error;
    const auto parsed = Project::parse(Project::serialize(song), &error);
    QVERIFY2(parsed.has_value(), qPrintable(error));
    QCOMPARE(*parsed, song);

    const auto root = QJsonDocument::fromJson(Project::serialize(song)).object();
    QCOMPARE(root.value("version").toInt(), Project::kCurrentVersion);
    const auto points = root.value("playlist").toArray()[0].toObject()
                            .value("automationPoints").toArray();
    QCOMPARE(points.size(), 3);
    QCOMPARE(points[1].toObject().value("value").toInt(), 100);
}

void Tests::projectV3AutomationMigration() {
    Song song;
    song.songMode = true;
    auto &clip = song.clips[song.clipCount++];
    clip.track = 1;
    clip.type = int(ClipType::Automation);
    clip.lengthBars = 1;
    clip.automationType = int(AutomationTarget::ChannelGain);
    clip.automationIndex = 2;
    clip.automationPointCount = 2;
    clip.automationPoints[0] = {0, 20};
    clip.automationPoints[1] = {8, 90};

    auto root = QJsonDocument::fromJson(Project::serialize(song)).object();
    root.insert("version", 3);
    auto clips = root.value("playlist").toArray();
    auto oldClip = clips[0].toObject();
    oldClip.remove("automationType");
    oldClip.remove("automationIndex");
    oldClip.remove("automationPoints");
    clips[0] = oldClip;
    root.insert("playlist", clips);

    QString error;
    int version = 0;
    const auto parsed = Project::parse(QJsonDocument(root).toJson(), &error, &version);
    QVERIFY2(parsed.has_value(), qPrintable(error));
    QCOMPARE(version, 3);
    QCOMPARE(parsed->clipCount, 1);
    QCOMPARE(parsed->clips[0].type, int(ClipType::Automation));
    QCOMPARE(parsed->clips[0].automationPointCount, 0);
    QCOMPARE(parsed->clips[0].automationType, int(AutomationTarget::MixerVolume));

    const auto upgraded = QJsonDocument::fromJson(Project::serialize(*parsed)).object();
    QCOMPARE(upgraded.value("version").toInt(), Project::kCurrentVersion);
}
