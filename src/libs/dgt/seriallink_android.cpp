// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - DGT link on Android: USB-OTG through the Android USB host API. The Java side
// (android/src/io/github/mbergmann_sh/mbchess/UsbSerial.java) talks CDC-ACM to the
// board (the DGT SmartBoard USB is a CDC-ACM device, vendor 045B) and buffers what it
// reads in a thread of its own; here the buffer is fetched every 20 ms.
// Port names: "usb:<vendor>:<product>" in hex, e.g. "usb:045b:8111" - they stay the
// same when the board is plugged in again (Android's /dev/bus/usb/... names do not).
// Android asks the user once for the permission to use the board; until it is granted,
// open() fails with a hint and mbChess' DGT watcher simply tries again.
#include "seriallink.h"

#include "dgtprotocol.h"
#include "dgtscanner.h"

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QJniEnvironment>
#include <QJniObject>
#include <QtCore/qcoreapplication_platform.h>
#include <QThread>
#include <QTimer>

#include <algorithm>

namespace mbc::dgt {

namespace {

constexpr const char *JavaClass = "io/github/mbergmann_sh/mbchess/UsbSerial";

QJniObject androidContext()
{
    return QNativeInterface::QAndroidApplication::context();
}

QByteArray toByteArray(const QJniObject &array)
{
    if (!array.isValid())
        return {};
    QJniEnvironment env;
    auto a = array.object<jbyteArray>();
    const jsize n = env->GetArrayLength(a);
    QByteArray bytes(n, Qt::Uninitialized);
    if (n > 0)
        env->GetByteArrayRegion(a, 0, n, reinterpret_cast<jbyte *>(bytes.data()));
    return bytes;
}

class AndroidUsbLink : public SerialLink
{
public:
    explicit AndroidUsbLink(QObject *parent)
        : SerialLink(parent)
    {
        m_poll.setInterval(20);
        connect(&m_poll, &QTimer::timeout, this, [this] {
            if (!m_usb.isValid())
                return;
            if (m_usb.callMethod<jboolean>("isLost", "()Z")) {
                m_poll.stop();
                emit lost();
                return;
            }
            if (m_usb.callMethod<jint>("available", "()I") > 0)
                emit readyRead();
        });
    }
    ~AndroidUsbLink() override { close(); }

    bool open(const QString &name, QString *error) override
    {
        close();
        const QJniObject ctx = androidContext();
        const QJniObject jname = QJniObject::fromString(name);
        m_usb = QJniObject::callStaticObjectMethod(JavaClass, "open",
            "(Landroid/content/Context;Ljava/lang/String;I)Lio/github/mbergmann_sh/mbchess/UsbSerial;",
            ctx.object(), jname.object<jstring>(), jint(BaudRate));
        if (!m_usb.isValid()) {
            const QString why = QJniObject::callStaticObjectMethod(JavaClass, "lastError", "()Ljava/lang/String;").toString();
            if (why == QLatin1String("permission"))
                m_error = QCoreApplication::translate("mbc::dgt::Board",
                    "Android asks for the permission to use the board - please allow it, mbChess then connects by itself.");
            else if (why == QLatin1String("notfound"))
                m_error = QCoreApplication::translate("mbc::dgt::Board", "The board is not plugged in (USB-OTG).");
            else
                m_error = why;
            if (error)
                *error = m_error;
            m_usb = QJniObject();
            return false;
        }
        // The poll timer only runs in a thread with an event loop (Board); the probe
        // in the scanner's worker thread uses waitForReadyRead().
        if (thread() == QThread::currentThread())
            m_poll.start();
        return true;
    }
    void close() override
    {
        m_poll.stop();
        if (m_usb.isValid())
            m_usb.callMethod<void>("close", "()V");
        m_usb = QJniObject();
    }
    bool isOpen() const override { return m_usb.isValid(); }
    void write(const QByteArray &bytes) override
    {
        if (!m_usb.isValid() || bytes.isEmpty())
            return;
        QJniEnvironment env;
        jbyteArray a = env->NewByteArray(jsize(bytes.size()));
        env->SetByteArrayRegion(a, 0, jsize(bytes.size()), reinterpret_cast<const jbyte *>(bytes.constData()));
        m_usb.callMethod<jboolean>("write", "([B)Z", a);
        env->DeleteLocalRef(a);
    }
    QByteArray readAll() override
    {
        if (!m_usb.isValid())
            return {};
        return toByteArray(m_usb.callObjectMethod("read", "()[B"));
    }
    bool waitForReadyRead(int ms) override
    {
        if (!m_usb.isValid())
            return false;
        return m_usb.callMethod<jboolean>("waitForData", "(I)Z", jint(qMax(1, ms)));
    }
    void waitForBytesWritten(int) override {} // bulk transfers are written at once
    void clear() override
    {
        if (m_usb.isValid())
            readAll();
    }
    QString errorString() const override { return m_error; }

private:
    QJniObject m_usb;
    QTimer m_poll;
    QString m_error;
};

} // namespace

SerialLink *SerialLink::create(QObject *parent)
{
    return new AndroidUsbLink(parent);
}

QVector<PortInfo> availablePorts()
{
    // Java: one string per USB device, "name\tvendor\tproduct\tdescription\tmanufacturer"
    QVector<PortInfo> ports;
    const QJniObject ctx = androidContext();
    const QJniObject list = QJniObject::callStaticObjectMethod(JavaClass, "listDevices",
        "(Landroid/content/Context;)[Ljava/lang/String;", ctx.object());
    if (!list.isValid())
        return ports;
    QJniEnvironment env;
    auto array = list.object<jobjectArray>();
    const jsize n = env->GetArrayLength(array);
    for (jsize i = 0; i < n; ++i) {
        const QString entry = QJniObject::fromLocalRef(env->GetObjectArrayElement(array, i)).toString();
        const QStringList f = entry.split(QLatin1Char('\t'));
        if (f.size() < 5)
            continue;
        PortInfo p;
        p.name = f.at(0);
        p.vendorId = quint16(f.at(1).toUInt());
        p.productId = quint16(f.at(2).toUInt());
        p.description = f.at(3);
        p.manufacturer = f.at(4);
        p.likelyDgt = p.vendorId == UsbVendorId
            || (p.description + p.manufacturer).contains(QLatin1String("DGT"), Qt::CaseInsensitive);
        ports << p;
    }
    std::stable_sort(ports.begin(), ports.end(), [](const PortInfo &a, const PortInfo &b) {
        return a.likelyDgt && !b.likelyDgt;
    });
    return ports;
}

} // namespace mbc::dgt
