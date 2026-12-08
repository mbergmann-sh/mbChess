# SPDX-License-Identifier: GPL-3.0-or-later
# Matches and tournaments (src/app/eventlogic.cpp, eventexport.cpp): round robin and Swiss
# pairings, forfeits, withdrawals, pauses, tie-breaks, merging results of two club
# computers, JSON, TRF and the CSV import of participants.

include(../../common.pri)

TEMPLATE = app
TARGET   = tst_events
QT       = core gui testlib
CONFIG  += testcase console
CONFIG  -= app_bundle

INCLUDEPATH += ../../src/app
HEADERS += ../../src/app/events.h ../../src/app/eventexport.h
SOURCES += tst_events.cpp ../../src/app/eventlogic.cpp ../../src/app/eventexport.cpp
