# net: games over the network - FICS (telnet), Lichess (Board API, HTTPS + NDJSON) and
# mbChess' own protocol for games between two mbChess (host/join over TCP, WLAN search
# over UDP). No GUI code.
# SPDX-License-Identifier: GPL-3.0-or-later

include(../../../common.pri)

TEMPLATE = lib
TARGET   = net
CONFIG  += staticlib
QT       = core network
DESTDIR  = $$MBCHESS_LIB_DIR

HEADERS += \
    session.h \
    fics.h \
    lichess.h \
    lan.h \
    club.h

SOURCES += \
    session.cpp \
    fics.cpp \
    lichess.cpp \
    lan.cpp \
    club.cpp
