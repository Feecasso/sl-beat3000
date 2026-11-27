#include "tests.h"

#include "../src/core/Project.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

void Tests::projectRoundTrip() {
    Pattern pattern;
    pattern.tempo = 147;
    pattern.loopBars = 3;
    pattern.channels[0].on[3] = true;
    pattern.channels[0].velocity[3] = 111;
    pattern.channels[1].name = "Percussion";
    pattern.channels[1].gain = 0.42f;
    pattern.channels[2].mute = true;
    pattern.channels[3].solo = true;
    pattern.reserved = "{\"futureField\":42}";

    const auto bytes = Project::serialize(pattern);
    QString error;
    const auto parsed = Project::parse(bytes, &error);
    QVERIFY2(parsed.has_value(), qPrintable(error));
    QCOMPARE(*parsed, pattern);

    const auto doc = QJsonDocument::fromJson(bytes);
    QCOMPARE(doc.object().value("version").toInt(), Project::kCurrentVersion);
    QCOMPARE(doc.object().value("futureField").toInt(), 42);
}

void Tests::projectLegacyMigration() {
    QJsonArray rows;
    for (int c = 0; c < kChannelCount; ++c) {
        QJsonArray row;
        for (int i = 0; i < kStepsPerBar; ++i) row.append(c == 1 && i == 4);
        rows.append(row);
    }
    const QJsonObject object{{"format", "sl-beat3000"}, {"version", 1},
                              {"tempo", 123}, {"steps", rows}};
    QString error;
    int version = 0;
    const auto parsed = Project::parse(QJsonDocument(object).toJson(), &error, &version);
    QVERIFY2(parsed.has_value(), qPrintable(error));
    QCOMPARE(version, 1);
    QCOMPARE(parsed->tempo, 123);
    QVERIFY(parsed->channels[1].on[4]);
    QCOMPARE(parsed->channels[1].velocity[4], quint8(96));
    const auto upgraded = QJsonDocument::fromJson(Project::serialize(*parsed)).object();
    QCOMPARE(upgraded.value("version").toInt(), 2);
}

void Tests::projectMalformed() {
    const QList<QByteArray> cases{
        QByteArray(""),
        QByteArray("{broken"),
        QByteArray("[]"),
        QByteArray("{\"format\":\"other\",\"version\":2}"),
        QByteArray("{\"format\":\"sl-beat3000\",\"version\":3}"),
        QByteArray("{\"format\":\"sl-beat3000\",\"version\":2,\"tempo\":\"fast\"}"),
        QByteArray("{\"format\":\"sl-beat3000\",\"version\":2,\"tempo\":20}"),
        QByteArray("{\"format\":\"sl-beat3000\",\"version\":2,\"tempo\":120,\"loopBars\":9}"),
        QByteArray("{\"format\":\"sl-beat3000\",\"version\":2,\"tempo\":120,\"loopBars\":1,\"channels\":[]}"),
        QByteArray("{\"format\":\"sl-beat3000\",\"version\":1,\"tempo\":120,\"steps\":[[],[],[],[]]}"),
        QByteArray("{\"format\":\"sl-beat3000\",\"version\":1,\"tempo\":120,\"steps\":[[true],[true],[true],[true]]}"),
    };
    for (const auto &input : cases) {
        QString error;
        QVERIFY(!Project::parse(input, &error).has_value());
        QVERIFY(!error.isEmpty());
    }

    auto invalidVelocity = QJsonDocument::fromJson(Project::serialize(Pattern{})).object();
    auto channels = invalidVelocity.value("channels").toArray();
    auto channel = channels[0].toObject();
    auto steps = channel.value("steps").toArray();
    auto step = steps[0].toObject();
    step.insert("velocity", 999);
    steps[0] = step;
    channel.insert("steps", steps);
    channels[0] = channel;
    invalidVelocity.insert("channels", channels);
    QString error;
    QVERIFY(!Project::parse(QJsonDocument(invalidVelocity).toJson(), &error).has_value());
    QVERIFY(error.contains("velocity"));
}

void Tests::projectAtomicSave() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath("project.slb");
    Pattern pattern;
    pattern.tempo = 99;
    QString error;
    QVERIFY(Project::writeAtomic(path, pattern, false, &error));
    QVERIFY(!Project::writeAtomic(path, pattern, false, &error));
    pattern.tempo = 100;
    QVERIFY(Project::writeAtomic(path, pattern, true, &error));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto parsed = Project::parse(file.readAll(), &error);
    QVERIFY2(parsed.has_value(), qPrintable(error));
    QCOMPARE(parsed->tempo, 100);
}

void Tests::projectOversize() {
    QVERIFY(!Project::parse(QByteArray(Project::kMaxFileBytes + 1, 'x'), nullptr).has_value());
}
