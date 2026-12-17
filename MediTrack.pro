QT += widgets printsupport
CONFIG += c++17 sdk_no_version_check
TARGET = MediTrack
TEMPLATE = app

INCLUDEPATH += core src

SOURCES += \
    core/meditrack_core.cpp \
    src/ui.cpp \
    src/overview.cpp \
    src/inventory.cpp \
    src/dispense.cpp \
    src/history.cpp \
    src/dialogs.cpp \
    src/mainwindow.cpp \
    src/main.cpp

HEADERS += \
    core/meditrack_core.h \
    src/theme.h \
    src/ui.h \
    src/pages.h \
    src/dialogs.h \
    src/mainwindow.h

win32-msvc*: QMAKE_CXXFLAGS += /utf-8
