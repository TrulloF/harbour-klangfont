TARGET = harbour-klangfont

CONFIG += sailfishapp
CONFIG += sailfishapp_i18n c++11
QT += quick concurrent

QMAKE_LFLAGS += -rdynamic
# libfluidsynth (Chum package "fluidsynth") is opened at runtime with dlopen
LIBS += -ldl

SOURCES += src/harbour-klangfont.cpp \
    src/klangfont.cpp \
    src/midiinfo.cpp \
    src/filejobs.cpp \
    src/fileops.cpp

HEADERS += src/klangfont.h \
    src/fluidapi.h \
    src/midiinfo.h \
    src/filejobs.h \
    src/fileops.h

DISTFILES += qml/harbour-klangfont.qml \
    qml/cover/CoverPage.qml \
    qml/pages/*.qml \
    qml/components/*.qml \
    rpm/harbour-klangfont.spec \
    translations/*.ts \
    harbour-klangfont.desktop

SAILFISHAPP_ICONS = 86x86 108x108 128x128 172x172

TRANSLATIONS += translations/harbour-klangfont-de.ts \
    translations/harbour-klangfont-en.ts
