# SPDX-License-Identifier: GPL-3.0-or-later
# The ranking list of the players (src/app/ranking.*): sorting, shared ranks, minimum of
# games, clubs and the merging of entries from several providers.

include(../../common.pri)

TEMPLATE = app
TARGET   = tst_ranking
QT       = core testlib
CONFIG  += testcase console
CONFIG  -= app_bundle

INCLUDEPATH += ../../src/app
HEADERS += ../../src/app/ranking.h
SOURCES += tst_ranking.cpp ../../src/app/ranking.cpp
