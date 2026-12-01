# Developer tool: makes and merges PolyGlot opening books (ChessBase books, game
# databases, repertoires) and measures their coverage. Not part of the normal build:
#   qmake tools/booktool/booktool.pro && make
# Usage: see main.cpp; the built-in book is made with tools/make-builtin-book.sh.
# SPDX-License-Identifier: GPL-3.0-or-later

include(../../common.pri)

TEMPLATE = app
TARGET   = mbchess-booktool
QT       = core
CONFIG  += console
CONFIG  -= app_bundle

mbchessLinkLib(book)
mbchessLinkLib(pgn)
mbchessLinkLib(chesscore)

SOURCES += main.cpp
