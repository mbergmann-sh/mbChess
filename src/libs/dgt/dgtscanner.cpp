// SPDX-License-Identifier: GPL-3.0-or-later
#include "dgtscanner.h"

#include "dgtprotocol.h"

#include <QDeadlineTimer>
#include <QPointer>
#include "seriallink.h"

#include <QThread>

#include <memory>

namespace mbc::dgt {

// availablePorts(): seriallink_qt.cpp (Qt Serial Port) or seriallink_android.cpp

ProbeResult probePort(const QString &portName, int timeoutMs)
{
    ProbeResult r;
    r.port = portName;
    std::unique_ptr<SerialLink> link(SerialLink::create());
    SerialLink &sp = *link;
    if (!sp.open(portName, &r.error))
        return r;
    sp.clear();
    const QByteArray reset(1, char(SendReset));
    sp.write(reset);
    sp.waitForBytesWritten(200);
    QThread::msleep(50);
    const char ask[3] = { char(SendTrademark), char(SendVersion), char(SendBoard) };
    sp.write(QByteArray(ask, 3));
    sp.waitForBytesWritten(200);

    Receiver receiver;
    bool dump = false;
    QDeadlineTimer deadline(timeoutMs);
    while (!deadline.hasExpired() && !(dump && (!r.trademark.isEmpty() || !r.version.isEmpty()))) {
        if (!sp.waitForReadyRead(int(qMax<qint64>(1, deadline.remainingTime()))))
            continue;
        for (const Message &m : receiver.feed(sp.readAll())) {
            switch (m.id) {
            case MsgTrademark:
                r.trademark = QString::fromLatin1(m.data).simplified();
                break;
            case MsgVersion:
                if (m.data.size() >= 2)
                    r.version = QStringLiteral("%1.%2").arg(int(quint8(m.data.at(0)))).arg(int(quint8(m.data.at(1))));
                break;
            case MsgBoardDump:
                if (m.data.size() >= 64) {
                    dump = true;
                    QVector<Piece> board = boardFromDump(m.data);
                    if (boardFromDump(m.data, true) == initialBoard())
                        board = boardFromDump(m.data, true);
                    r.placement = placementFen(board);
                }
                break;
            default:
                break;
            }
        }
    }
    r.found = dump || !r.trademark.isEmpty() || !r.version.isEmpty();
    sp.write(reset);
    sp.waitForBytesWritten(100);
    sp.close();
    return r;
}

Scanner::Scanner(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<mbc::dgt::ProbeResult>();
}

Scanner::~Scanner()
{
    cancel();
    if (m_thread) {
        m_thread->wait(8000);
        delete m_thread;
    }
}

void Scanner::cancel()
{
    m_cancel = true;
}

void Scanner::scan(const QVector<PortInfo> &ports, bool all)
{
    if (m_thread)
        return;
    m_cancel = false;
    QPointer<Scanner> self(this);
    m_thread = QThread::create([this, self, ports, all] {
        for (const PortInfo &p : ports) {
            if (m_cancel)
                break;
            QMetaObject::invokeMethod(this, [self, name = p.name] {
                if (self)
                    emit self->probing(name);
            }, Qt::QueuedConnection);
            // Bluetooth links need longer to come up
            const ProbeResult r = probePort(p.name, p.bluetooth ? 6000 : 1500);
            QMetaObject::invokeMethod(this, [self, r] {
                if (self)
                    emit self->portProbed(r);
            }, Qt::QueuedConnection);
            if (r.found && !all)
                break;
        }
    });
    connect(m_thread, &QThread::finished, this, [this] {
        m_thread->deleteLater();
        m_thread = nullptr;
        emit finished();
    });
    m_thread->start();
}

} // namespace mbc::dgt
