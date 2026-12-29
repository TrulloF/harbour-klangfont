TARGET = gaptest
QT = core
CONFIG += c++11 console
LIBS += -ldl
SOURCES += gaptest.cpp ../../src/presetloader.cpp ../../src/midiinfo.cpp
HEADERS += ../../src/presetloader.h ../../src/midiinfo.h ../../src/fluidapi.h
