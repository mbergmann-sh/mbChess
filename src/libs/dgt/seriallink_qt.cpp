// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - DGT link over Qt Serial Port (Windows, Linux, macOS, Raspberry Pi).
#include "seriallink.h"

#include "dgtprotocol.h"
#include "dgtscanner.h"

#include <QSerialPort>
#include <QSerialPortInfo>

#include <algorithm>

namespace mbc::dgt {

namespace {

class QtSerialLink : public SerialLink
{
public:
    explicit QtSerialLink(QObject *parent)
        : SerialLink(parent)
    {
    }
    ~QtSerialLink() override { close(); }

    bool open(const QString &name, QString *error) override
    {
        close();
        m_port = new QSerialPort(name, this);
        m_port->setBaudRate(BaudRate);
        m_port->setDataBits(QSerialPort::Data8);
        m_port->setParity(QSerialPort::NoParity);
        m_port->setStopBits(QSerialPort::OneStop);
        m_port->setFlowControl(QSerialPort::NoFlowControl);
        if (!m_port->open(QIODevice::ReadWrite)) {
            m_error = m_port->errorString();
            if (error)
                *error = m_error;
            delete m_port;
            m_port = nullptr;
            return false;
        }
        m_port->setDataTerminalReady(true);
        connect(m_port, &QSerialPort::readyRead, this, &SerialLink::readyRead);
        connect(m_port, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError e) {
            if (e == QSerialPort::ResourceError || e == QSerialPort::PermissionError)
                emit lost();
        });
        return true;
    }
    void close() override
    {
        if (!m_port)
            return;
        m_port->disconnect(this);
        if (m_port->isOpen())
            m_port->close();
        m_port->deleteLater();
        m_port = nullptr;
    }
    bool isOpen() const override { return m_port && m_port->isOpen(); }
    void write(const QByteArray &bytes) override
    {
        if (isOpen())
            m_port->write(bytes);
    }
    QByteArray readAll() override { return m_port ? m_port->readAll() : QByteArray(); }
    bool waitForReadyRead(int ms) override { return m_port && m_port->waitForReadyRead(ms); }
    void waitForBytesWritten(int ms) override
    {
        if (isOpen())
            m_port->waitForBytesWritten(ms);
    }
    void clear() override
    {
        if (isOpen())
            m_port->clear();
    }
    QString errorString() const override { return m_port ? m_port->errorString() : m_error; }

private:
    QSerialPort *m_port = nullptr;
    QString m_error;
};

} // namespace

SerialLink *SerialLink::create(QObject *parent)
{
    return new QtSerialLink(parent);
}

QVector<PortInfo> availablePorts()
{
    QVector<PortInfo> ports;
    const QList<QSerialPortInfo> infos = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &i : infos) {
        PortInfo p;
        p.name = i.portName();
        p.description = i.description();
        p.manufacturer = i.manufacturer();
        if (i.hasVendorIdentifier())
            p.vendorId = i.vendorIdentifier();
        if (i.hasProductIdentifier())
            p.productId = i.productIdentifier();
        const QString text = p.name + QLatin1Char(' ') + p.description + QLatin1Char(' ') + p.manufacturer;
        p.bluetooth = text.contains(QLatin1String("bluetooth"), Qt::CaseInsensitive)
            || p.name.startsWith(QLatin1String("rfcomm"));
        p.likelyDgt = p.vendorId == UsbVendorId || text.contains(QLatin1String("DGT"), Qt::CaseInsensitive);
        ports << p;
    }
    std::stable_sort(ports.begin(), ports.end(), [](const PortInfo &a, const PortInfo &b) {
        if (a.likelyDgt != b.likelyDgt)
            return a.likelyDgt;
        return a.bluetooth && !b.bluetooth; // then Bluetooth links (paired boards)
    });
    return ports;
}

} // namespace mbc::dgt
