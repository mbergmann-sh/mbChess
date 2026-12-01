# dgt: DGT electronic chess boards (USB, Bluetooth Classic, RS232 = serial port).
# Needs Qt Serial Port; on Android the board is driven over USB-OTG through the
# Android USB host API instead (seriallink_android.cpp + android/src/.../UsbSerial.java).
# No GUI code.
# SPDX-License-Identifier: GPL-3.0-or-later

include(../../../common.pri)

TEMPLATE = lib
TARGET   = dgt
CONFIG  += staticlib
DESTDIR  = $$MBCHESS_LIB_DIR

HEADERS += \
    dgtprotocol.h \
    seriallink.h \
    dgtboard.h \
    dgtscanner.h

SOURCES += \
    dgtprotocol.cpp \
    dgtboard.cpp \
    dgtscanner.cpp

android {
    QT       = core
    SOURCES += seriallink_android.cpp
} else {
    QT       = core serialport
    SOURCES += seriallink_qt.cpp
}
