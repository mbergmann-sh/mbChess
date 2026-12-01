// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - the byte channel to a DGT board. On Windows, Linux and macOS it is a serial
// port (Qt Serial Port: USB, Bluetooth Classic, RS232). Android has no serial ports an
// app may open: there the board is driven over the Android USB host API (USB-OTG,
// CDC-ACM, see android/src/.../UsbSerial.java), names look like "usb:045b:8111".
// The DGT protocol code (Board, probePort) only sees this class.
#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

namespace mbc::dgt {

class SerialLink : public QObject
{
    Q_OBJECT
public:
    // The link of this platform (QSerialPort or Android USB).
    static SerialLink *create(QObject *parent = nullptr);

    using QObject::QObject;
    ~SerialLink() override = default;

    // 9600 baud, 8N1, no flow control, DTR on. False (and *error) if it cannot be opened.
    virtual bool open(const QString &name, QString *error) = 0;
    virtual void close() = 0;
    virtual bool isOpen() const = 0;
    virtual void write(const QByteArray &bytes) = 0;
    virtual QByteArray readAll() = 0;
    // Blocking, for the probe in a worker thread.
    virtual bool waitForReadyRead(int ms) = 0;
    virtual void waitForBytesWritten(int ms) = 0;
    virtual void clear() = 0;
    virtual QString errorString() const = 0;

signals:
    void readyRead();
    void lost();       // unplugged, switched off, permission taken away
};

} // namespace mbc::dgt
