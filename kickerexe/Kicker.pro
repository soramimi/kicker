CONFIG(debug,debug|release):DESTDIR=$$PWD/../build/debug
CONFIG(release,debug|release):DESTDIR=$$PWD/../build/release

QT       += core gui xml widgets

TARGET = kicker
TEMPLATE = app
DESTDIR = $$PWD/../_bin

TRANSLATIONS = kicker_ja.ts

SOURCES += src/main.cpp\
        src/MainWindow.cpp \
    src/win.cpp \
    misc.cpp \
    src/MySettings.cpp \
    src/pathcat.cpp \
    src/Options.cpp \
    src/ShellExecuteDialog.cpp \
    src/DecoyWindow.cpp

HEADERS  += src/MainWindow.h \
	src/win.h \
    misc.h \
    src/MySettings.h \
    src/pathcat.h \
    src/Options.h \
    src/ShellExecuteDialog.h \
    src/DecoyWindow.h \
    src/main.h

FORMS    += src/MainWindow.ui \
    src/ShellExecuteDialog.ui \
    src/DecoyWindow.ui

RESOURCES += \
    resources.qrc

win32:RC_FILE = Kicker.rc
win32:LIBS += user32.lib


SOURCES += src/Shortcuts.cpp
HEADERS += src/Shortcuts.h ../keyinput.h
