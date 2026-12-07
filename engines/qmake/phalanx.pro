# Phalanx XXV by Dusan Dobes (GPL-2.0-or-later), sources in phalanx/
# An XBoard engine (no UCI). Its books (pbook.phalanx, sbook.phalanx) and the
# ECO file go next to the program; Phalanx finds them in its working
# directory, which mbChess sets to the engine's folder. Learning is off by
# default (it would write learn.phalanx into the program folder).
include(../engine.pri)

TARGET = phalanx
mbchessEngineDir(phalanx)

PH = $$PWD/../phalanx
SOURCES += $$PH/phalanx.c $$PH/bcreate.c $$PH/search.c $$PH/io.c $$PH/data.c \
           $$PH/evaluate.c $$PH/genmoves.c $$PH/moving.c $$PH/hash.c $$PH/static.c \
           $$PH/levels.c $$PH/book.c $$PH/killers.c $$PH/endgame.c $$PH/learn.c $$PH/easy.c
HEADERS += $$PH/phalanx.h
DEFINES += GNUFUN _GNU_SOURCE
QMAKE_CFLAGS += -std=gnu89

ph_data.files = $$PH/pbook.phalanx $$PH/sbook.phalanx $$PH/eco.phalanx
ph_data.path  = $$MBCHESS_ENGINE_DATA
CONFIG += file_copies
COPIES += ph_data
