# Rodent IV by Pawel Koziol (GPL-3.0-or-later), sources in rodent/src
# A UCI engine with personalities (Tal, Petrosian, Morphy ...): the files in
# rodent/personalities go next to the program; mbChess picks one with the
# UCI option "Personality" (menu Play > Opponents with character).
include(../engine.pri)

TARGET = rodent
mbchessEngineDir(rodent)

DEFINES += NDEBUG
# Android: Rodent's own switches for bionic (no wordexp.h)
android: DEFINES += ANDROID
CONFIG += c++14
QMAKE_CXXFLAGS += -fno-rtti -finline-functions

SOURCES += $$files($$PWD/../rodent/src/*.cpp)
HEADERS += $$files($$PWD/../rodent/src/*.h)

# Personalities (text files and basic.ini), next to the program
rodent_data.files = $$PWD/../rodent/personalities
rodent_data.path  = $$MBCHESS_ENGINE_DATA
CONFIG += file_copies
COPIES += rodent_data
