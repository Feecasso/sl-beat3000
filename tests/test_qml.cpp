#include "tests.h"

#include "../src/AppBackend.h"
#include "../src/core/Pattern.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

void Tests::qmlAutomationEditor() {
    qputenv("SLBEAT_NO_AUDIO", "1");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    qputenv("XDG_DATA_HOME", dir.path().toUtf8());
    QStandardPaths::setTestModeEnabled(true);
    QFile::remove(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
                  QStringLiteral("/autosave.slb"));

    AppBackend backend;
    QVERIFY(backend.addAutomationClip(1, 0, 1, int(AutomationTarget::MixerVolume), 1));

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("backend", &backend);
    const QString qmlPath = QCoreApplication::applicationDirPath() +
                            QStringLiteral("/../../src/Main.qml");
    QVERIFY2(QFile::exists(qmlPath), qPrintable(qmlPath));
    engine.load(QUrl::fromLocalFile(qmlPath));
    QVERIFY(engine.rootObjects().size() == 1);

    QObject *root = engine.rootObjects().first();
    QVERIFY(root);
    root->setProperty("workspace", 2);
    QCOMPARE(root->property("workspace").toInt(), 2);
    QVERIFY(QMetaObject::invokeMethod(root, "selectAutomationClip", Q_ARG(QVariant, 0)));
    QTest::qWait(50); // Let the layout assign geometry to the editor canvas.
    QCOMPARE(root->property("selectedAutomationClip").toInt(), 0);
    QCOMPARE(root->property("playlistTool").toInt(), 1);
    QCOMPARE(root->property("automationTargetType").toInt(),
             int(AutomationTarget::MixerVolume));

    QObject *editor = root->findChild<QObject *>("automationEditor");
    QVERIFY(editor);
    QVERIFY(editor->property("visible").toBool());

    QObject *canvas = root->findChild<QObject *>("automationCanvas");
    QVERIFY(canvas);
    QVERIFY(canvas->property("width").toInt() > 0);
    QVERIFY(canvas->property("height").toInt() > 0);

    QVariant name;
    QVERIFY(QMetaObject::invokeMethod(root, "automationTargetName",
                                      Q_RETURN_ARG(QVariant, name),
                                      Q_ARG(QVariant, int(AutomationTarget::ChannelPan))));
    QCOMPARE(name.toString(), QStringLiteral("Channel pan"));

    const double y = (1.0 - backend.automationPointValue(0, 0) / 100.0) * 100.0;
    QVERIFY(QMetaObject::invokeMethod(root, "automationPointNear",
                                      Q_RETURN_ARG(QVariant, name),
                                      Q_ARG(QVariant, 0), Q_ARG(QVariant, 0.0),
                                      Q_ARG(QVariant, y), Q_ARG(QVariant, 100.0),
                                      Q_ARG(QVariant, 100.0)));
    QCOMPARE(name.toInt(), 0);
}
