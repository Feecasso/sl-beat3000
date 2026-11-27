QT += core gui qml quick quickcontrols2 testlib
CONFIG += c++20 console testcase link_pkgconfig
TARGET = beat-tests
INCLUDEPATH += ../src ../src/core ../src/audio
PKGCONFIG += libpipewire-0.3 sndfile

SOURCES += \
    tests.cpp \
    test_project.cpp \
    test_engine.cpp \
    test_export.cpp \
    test_backend.cpp \
    test_qml.cpp \
    ../src/AppBackend.cpp \
    ../src/core/Pattern.cpp \
    ../src/core/Project.cpp \
    ../src/audio/Engine.cpp \
    ../src/audio/PipeWireOutput.cpp \
    ../src/audio/WavExporter.cpp

HEADERS += \
    tests.h \
    ../src/AppBackend.h \
    ../src/core/Pattern.h \
    ../src/core/Project.h \
    ../src/audio/Engine.h \
    ../src/audio/PipeWireOutput.h \
    ../src/audio/WavExporter.h
