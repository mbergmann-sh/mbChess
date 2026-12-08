# Sjeng 11.2 (Sjeng-Free) by Gian-Carlo Pascutto (GPL-2.0-or-later), sources in sjeng/
# An XBoard engine (no UCI) that also plays variants (crazyhouse, suicide ...).
# Built without "configure": sjeng-config/config.h replaces the generated one,
# and mbchess_nobook.c replaces newbook.c (binary book, needs GDBM).
# sjeng.rc and the text books go next to the program (Sjeng reads them from its
# working directory, which mbChess sets to the engine's folder).
include(../engine.pri)

TARGET = sjeng
mbchessEngineDir(sjeng)

SJ = $$PWD/../sjeng
SOURCES += $$SJ/attacks.c $$SJ/crazy.c $$SJ/epd.c $$SJ/learn.c $$SJ/partner.c $$SJ/seval.c \
           $$SJ/ttable.c $$SJ/book.c $$SJ/ecache.c $$SJ/eval.c $$SJ/moves.c $$SJ/search.c \
           $$SJ/sjeng.c $$SJ/utils.c $$SJ/proof.c $$SJ/neval.c $$SJ/rcfile.c \
           $$SJ/leval.c $$SJ/draw.c $$SJ/see.c $$SJ/segtb.c $$SJ/mbchess_nobook.c
HEADERS += $$SJ/protos.h $$SJ/extvars.h $$SJ/sjeng.h $$SJ/squares.h
INCLUDEPATH += $$PWD/../sjeng-config $$SJ
# Android (NDK) has no sys/timeb.h: a small replacement with the struct only
android: INCLUDEPATH += $$PWD/../sjeng-config/android
DEFINES += HAVE_CONFIG_H
QMAKE_CFLAGS += -std=gnu89 -fcommon
!win32:!android: LIBS += -lm

sj_data.files = $$SJ/sjeng.rc $$SJ/books/bug.opn $$SJ/books/losers.opn $$SJ/books/suicide.opn
sj_data.path  = $$MBCHESS_ENGINE_DATA
CONFIG += file_copies
COPIES += sj_data
