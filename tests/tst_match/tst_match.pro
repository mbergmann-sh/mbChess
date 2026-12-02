# SPDX-License-Identifier: GPL-3.0-or-later
# Smoke test for the release candidate: the built engines play short matches against
# each other (legal moves, no hang, no crash) and the strength limit really weakens an
# engine. Skips itself when no engine is found. See docs/testing/RC-Testliste.md.

include(../../common.pri)

TEMPLATE = app
TARGET   = tst_match
QT       = core testlib
CONFIG  += testcase console
CONFIG  -= app_bundle

# where the build puts the engines (bin/engines, inside the bundle on macOS)
DEFINES += MBCHESS_TEST_ENGINE_DIR=\\\"$$MBCHESS_ENGINE_DIR\\\"

mbchessLinkLib(engine)
mbchessLinkLib(chesscore)

SOURCES += tst_match.cpp
