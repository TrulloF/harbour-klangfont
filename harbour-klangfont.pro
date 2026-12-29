TARGET = harbour-klangfont

CONFIG += sailfishapp
CONFIG += sailfishapp_i18n c++11

# The version lives only in the spec (Version:). qmake runs in the build
# engine, so it can read the spec from the source tree (shown on the About page).
APP_VERSION = $$system("grep -m1 '^Version:' $$_PRO_FILE_PWD_/rpm/harbour-klangfont.spec | tr -s ' ' | cut -d' ' -f2 | tr -cd '[:alnum:].'")
isEmpty(APP_VERSION): error("Could not read Version: from rpm/harbour-klangfont.spec")
DEFINES += APP_VERSION=\\\"$$APP_VERSION\\\"
QT += quick concurrent dbus

QMAKE_LFLAGS += -rdynamic
# libfluidsynth (Chum package "fluidsynth") is opened at runtime with dlopen
LIBS += -ldl

SOURCES += src/harbour-klangfont.cpp \
    src/klangfont.cpp \
    src/midiinfo.cpp \
    src/presetloader.cpp \
    src/filecache.cpp \
    src/filejobs.cpp \
    src/fileops.cpp \
    src/openrequests.cpp

HEADERS += src/klangfont.h \
    src/fluidapi.h \
    src/midiinfo.h \
    src/presetloader.h \
    src/filecache.h \
    src/filejobs.h \
    src/fileops.h \
    src/openrequests.h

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
