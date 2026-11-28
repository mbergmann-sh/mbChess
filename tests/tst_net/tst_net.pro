# SPDX-License-Identifier: GPL-3.0-or-later

include(../../common.pri)

TEMPLATE = app
TARGET   = tst_net
QT       = core network testlib
CONFIG  += testcase console
CONFIG  -= app_bundle

mbchessLinkLib(net)
mbchessLinkLib(chesscore)

SOURCES += tst_net.cpp
