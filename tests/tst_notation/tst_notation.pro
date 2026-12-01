# SPDX-License-Identifier: GPL-3.0-or-later
# Training > Reading notation (src/app/notationexplain.*): reading order with variations,
# brackets, the explanation of moves, signs and engine numbers, the built-in examples.

include(../../common.pri)

TEMPLATE = app
TARGET   = tst_notation
QT       = core gui widgets testlib
CONFIG  += testcase console
CONFIG  -= app_bundle

mbchessLinkLib(pgn)
mbchessLinkLib(chesscore)

INCLUDEPATH += ../../src/app
HEADERS += ../../src/app/notationexplain.h ../../src/app/notationwidget.h
SOURCES += tst_notation.cpp ../../src/app/notationexplain.cpp ../../src/app/notationwidget.cpp
RESOURCES += notation.qrc
