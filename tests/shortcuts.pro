QT = core
CONFIG += console c++17
TEMPLATE = app
TARGET = test_shortcuts
INCLUDEPATH += ../kickerexe/src
SOURCES += test_shortcuts.cpp ../kickerexe/src/Shortcuts.cpp
