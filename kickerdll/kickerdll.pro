CONFIG(debug,debug|release):DLLDESTDIR=$$PWD/../build/debug
CONFIG(release,debug|release):DLLDESTDIR=$$PWD/../build/release

TEMPLATE = lib
CONFIG += dll c++11
CONFIG -= app_bundle
CONFIG -= qt
DESTDIR = $$PWD/../_bin

TARGET=kicker

DEF_FILE=kicker.def

SOURCES += \
    kicker.cpp

HEADERS += \
    common.h \
    ../keyinput.h \
    CursorRestore.h \
    KickerAPI.h \
    resource.h

LIBS += gdi32.lib
LIBS += user32.lib
