# syzygy: probing Syzygy endgame tablebases (WDL/DTZ) in the program itself, for the
# analysis, the opening tree and the game analysis. Probing code: Fathom by Ronald de Man
# and Jon Dart (MIT, fathom/, from the Patricia engine sources), C++ layer syzygytb.h.
# SPDX-License-Identifier: GPL-3.0-or-later

include(../../../common.pri)

TEMPLATE = lib
TARGET   = syzygy
CONFIG  += staticlib warn_off
CONFIG  -= warn_on
QT       = core
DESTDIR  = $$MBCHESS_LIB_DIR

INCLUDEPATH += $$PWD/fathom
# Gaviota has a tb_init() of its own: Fathom's public names get a prefix
DEFINES += tb_init=fathom_tb_init tb_free=fathom_tb_free
HEADERS += syzygytb.h fathom/tbprobe.h fathom/tbconfig.h
SOURCES += syzygytb.cpp fathom/tbprobe.c
QMAKE_CFLAGS += -std=gnu11
msvc: QMAKE_CFLAGS -= -std=gnu11

OTHER_FILES += fathom/LICENSE.txt fathom/tbchess.c
