#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QUrl>
#include "AppBackend.h"
#include "core/Pattern.h"
#include <cstdio>

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    app.setDesktopFileName("sl-beat3000");
    app.setOrganizationName("SL Beat3000");
    app.setApplicationName("SL Beat3000");

    AppBackend backend;
    QString projectFile;
    bool autoplay = false;
    for (int i = 1; i < argc; ++i) {
        const QString argument = QString::fromLocal8Bit(argv[i]);
        if (argument == QStringLiteral("--play")) autoplay = true;
        else if (!argument.startsWith('-')) projectFile = argument;
    }
    if (!projectFile.isEmpty()) backend.load(QUrl::fromLocalFile(projectFile));
    if (autoplay) backend.togglePlayback();

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.rootContext()->setContextProperty("channelCount", kChannelCount);
    engine.rootContext()->setContextProperty("stepsPerBar", kStepsPerBar);

    QQmlComponent check(&engine, QUrl("qrc:/Main.qml"));
    if (check.isError()) {
        fprintf(stderr, "Invalid Main.qml: %s\n", qPrintable(check.errorString()));
        return 1;
    }
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty()) {
        fprintf(stderr, "Could not create the main window.\n");
        return 1;
    }
    return app.exec();
}
