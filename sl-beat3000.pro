QT += core gui qml quick quickcontrols2
CONFIG += c++20 link_pkgconfig
TARGET = sl-beat3000
INCLUDEPATH += src src/core src/audio
PKGCONFIG += libpipewire-0.3 sndfile

SOURCES += \
    src/main.cpp \
    src/AppBackend.cpp \
    src/core/Pattern.cpp \
    src/core/Project.cpp \
    src/audio/Engine.cpp \
    src/audio/PipeWireOutput.cpp \
    src/audio/WavExporter.cpp

HEADERS += \
    src/AppBackend.h \
    src/core/Pattern.h \
    src/core/Project.h \
    src/audio/Engine.h \
    src/audio/PipeWireOutput.h \
    src/audio/WavExporter.h

RESOURCES += src/resources.qrc
