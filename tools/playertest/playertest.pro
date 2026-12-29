TARGET = playertest
QT = core concurrent
CONFIG += c++11 console
LIBS += -ldl
SOURCES += playertest.cpp ../../src/klangfont.cpp ../../src/filecache.cpp ../../src/presetloader.cpp ../../src/midiinfo.cpp
HEADERS += ../../src/klangfont.h
