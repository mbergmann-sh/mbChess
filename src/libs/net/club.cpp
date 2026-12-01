// SPDX-License-Identifier: GPL-3.0-or-later
#include "club.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkInterface>
#include <QSaveFile>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUdpSocket>

#include <algorithm>

#ifndef MBCHESS_VERSION
#define MBCHESS_VERSION "dev"
#endif

namespace mbc::net {

namespace {

const qint64 kMaxLine = 64 * 1024 * 1024; // a full sync with pictures stays far below

QByteArray encodeLine(const QJsonObject &o)
{
    return QJsonDocument(o).toJson(QJsonDocument::Compact) + '\n';
}

QJsonArray toArray(const QVector<ClubItem> &items)
{
    QJsonArray a;
    for (const ClubItem &i : items)
        a.append(i.toJson());
    return a;
}

// Splits complete lines off the buffer; false if the peer sends nonsense
bool takeLines(QByteArray &buffer, QVector<QJsonObject> *out)
{
    int nl;
    while ((nl = int(buffer.indexOf('\n'))) >= 0) {
        const QByteArray line = buffer.left(nl).trimmed();
        buffer.remove(0, nl + 1);
        if (line.isEmpty())
            continue;
        QJsonParseError err;
        const QJsonDocument doc = QJsonDocument::fromJson(line, &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject())
            return false;
        out->append(doc.object());
    }
    return buffer.size() < kMaxLine;
}

QString str(const QJsonObject &o, const char *k)
{
    return o.value(QLatin1String(k)).toString();
}

qint64 num(const QJsonObject &o, const char *k)
{
    return qint64(o.value(QLatin1String(k)).toDouble());
}

} // namespace

// ---------------------------------------------------------------------------
// ClubItem

QJsonObject ClubItem::toJson(bool withLocal) const
{
    QJsonObject o{ { QStringLiteral("kind"), kind },
                   { QStringLiteral("uid"), uid },
                   { QStringLiteral("modified"), double(modified) },
                   { QStringLiteral("by"), by } };
    if (deleted)
        o.insert(QStringLiteral("deleted"), true);
    else
        o.insert(QStringLiteral("data"), data);
    if (withLocal) {
        if (seq)
            o.insert(QStringLiteral("seq"), double(seq));
        if (dirty)
            o.insert(QStringLiteral("dirty"), true);
        if (!local.isEmpty())
            o.insert(QStringLiteral("local"), local);
    }
    return o;
}

ClubItem ClubItem::fromJson(const QJsonObject &o, bool withLocal)
{
    ClubItem i;
    i.kind = str(o, "kind");
    i.uid = str(o, "uid");
    i.modified = num(o, "modified");
    i.by = str(o, "by");
    i.deleted = o.value(QLatin1String("deleted")).toBool();
    if (!i.deleted)
        i.data = o.value(QLatin1String("data")).toObject();
    if (withLocal) {
        i.seq = num(o, "seq");
        i.dirty = o.value(QLatin1String("dirty")).toBool();
        i.local = o.value(QLatin1String("local")).toObject();
    }
    return i;
}

// ---------------------------------------------------------------------------
// ClubStore

void ClubStore::clear()
{
    m_items.clear();
    m_seq = 0;
    m_epoch.clear();
    m_serverEpoch.clear();
    m_serverSeq = 0;
}

QJsonObject ClubStore::toJson() const
{
    QJsonArray a;
    for (const ClubItem &i : items())
        a.append(i.toJson(true));
    return QJsonObject{ { QStringLiteral("format"), QStringLiteral("mbChess-club-store") },
                        { QStringLiteral("v"), kClubProtocolVersion },
                        { QStringLiteral("seq"), double(m_seq) },
                        { QStringLiteral("epoch"), m_epoch },
                        { QStringLiteral("serverEpoch"), m_serverEpoch },
                        { QStringLiteral("serverSeq"), double(m_serverSeq) },
                        { QStringLiteral("items"), a } };
}

void ClubStore::fromJson(const QJsonObject &o)
{
    clear();
    m_seq = num(o, "seq");
    m_epoch = str(o, "epoch");
    m_serverEpoch = str(o, "serverEpoch");
    m_serverSeq = num(o, "serverSeq");
    for (const QJsonValue &v : o.value(QLatin1String("items")).toArray()) {
        const ClubItem i = ClubItem::fromJson(v.toObject(), true);
        if (!i.kind.isEmpty() && !i.uid.isEmpty())
            m_items.insert(i.key(), i);
    }
}

bool ClubStore::load(const QString &file, QString *error)
{
    QFile f(file);
    if (!f.exists()) {
        clear();
        return true;
    }
    if (!f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = f.errorString();
        return false;
    }
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error)
            *error = err.errorString();
        return false;
    }
    fromJson(doc.object());
    return true;
}

bool ClubStore::save(const QString &file, QString *error) const
{
    QDir().mkpath(QFileInfo(file).absolutePath());
    QSaveFile f(file);
    if (!f.open(QIODevice::WriteOnly)) {
        if (error)
            *error = f.errorString();
        return false;
    }
    f.write(QJsonDocument(toJson()).toJson(QJsonDocument::Indented));
    if (!f.commit()) {
        if (error)
            *error = f.errorString();
        return false;
    }
    return true;
}

bool ClubStore::merge(const ClubItem &in, bool asServer)
{
    if (in.kind.isEmpty() || in.uid.isEmpty())
        return false;
    auto it = m_items.find(in.key());
    if (it != m_items.end() && !in.isNewerThan(*it))
        return false;
    ClubItem item = in;
    item.dirty = false;
    item.seq = asServer ? ++m_seq : 0;
    if (it != m_items.end()) {
        item.local = it->local; // the app's book-keeping stays
        *it = item;
    } else {
        item.local = QJsonObject();
        m_items.insert(item.key(), item);
    }
    return true;
}

ClubItem &ClubStore::setLocal(const QString &kind, const QString &uid, const QJsonObject &data, bool deleted,
                              const QString &machine, bool asServer)
{
    const QString k = kind + QLatin1Char('/') + uid;
    auto it = m_items.find(k);
    if (it == m_items.end()) {
        ClubItem i;
        i.kind = kind;
        i.uid = uid;
        it = m_items.insert(k, i);
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    it->modified = qMax(now, it->modified + 1); // later than the old one, even if a clock was ahead
    it->by = machine;
    it->deleted = deleted;
    it->data = deleted ? QJsonObject() : data;
    it->dirty = !asServer;
    it->seq = asServer ? ++m_seq : 0;
    return *it;
}

bool ClubStore::contains(const QString &kind, const QString &uid) const
{
    return m_items.contains(kind + QLatin1Char('/') + uid);
}

const ClubItem *ClubStore::find(const QString &kind, const QString &uid) const
{
    auto it = m_items.constFind(kind + QLatin1Char('/') + uid);
    return it == m_items.constEnd() ? nullptr : &*it;
}

ClubItem *ClubStore::find(const QString &kind, const QString &uid)
{
    auto it = m_items.find(kind + QLatin1Char('/') + uid);
    return it == m_items.end() ? nullptr : &*it;
}

QVector<ClubItem> ClubStore::items(const QString &kind) const
{
    QVector<ClubItem> list;
    for (const ClubItem &i : m_items)
        if (kind.isEmpty() || i.kind == kind)
            list.append(i);
    std::sort(list.begin(), list.end(), [](const ClubItem &a, const ClubItem &b) { return a.key() < b.key(); });
    return list;
}

QVector<ClubItem *> ClubStore::itemPointers(const QString &kind)
{
    QVector<ClubItem *> list;
    for (auto it = m_items.begin(); it != m_items.end(); ++it)
        if (kind.isEmpty() || it->kind == kind)
            list.append(&*it);
    std::sort(list.begin(), list.end(), [](const ClubItem *a, const ClubItem *b) { return a->key() < b->key(); });
    return list;
}

QVector<ClubItem> ClubStore::since(qint64 seq) const
{
    QVector<ClubItem> list;
    for (const ClubItem &i : m_items)
        if (i.seq > seq)
            list.append(i);
    std::sort(list.begin(), list.end(), [](const ClubItem &a, const ClubItem &b) { return a.seq < b.seq; });
    return list;
}

QVector<ClubItem> ClubStore::dirty() const
{
    QVector<ClubItem> list;
    for (const ClubItem &i : m_items)
        if (i.dirty)
            list.append(i);
    return list;
}

void ClubStore::clearDirty(const QVector<ClubItem> &pushed)
{
    for (const ClubItem &p : pushed) {
        auto it = m_items.find(p.key());
        if (it != m_items.end() && it->version() == p.version())
            it->dirty = false;
        else if (it != m_items.end() && !it->isNewerThan(p))
            it->dirty = false;
    }
}

void ClubStore::markAllDirty()
{
    for (ClubItem &i : m_items)
        i.dirty = true;
}

int ClubStore::count(const QString &kind, bool withDeleted) const
{
    int n = 0;
    for (const ClubItem &i : m_items)
        if (i.kind == kind && (withDeleted || !i.deleted))
            ++n;
    return n;
}

void ClubStore::startServerEpoch(const QString &epoch)
{
    // the changes this computer made as a client are the server's now
    m_epoch = epoch;
    m_seq = 0;
    for (ClubItem &i : m_items) {
        i.seq = ++m_seq;
        i.dirty = false;
    }
}

QString clubToken(const QString &clubName, const QString &password)
{
    const QByteArray in = "mbChess club\n" + clubName.trimmed().toLower().toUtf8() + '\n' + password.toUtf8();
    return QString::fromLatin1(QCryptographicHash::hash(in, QCryptographicHash::Sha256).toHex().left(32));
}

// ---------------------------------------------------------------------------
// ClubBeacon

ClubBeacon::ClubBeacon(QObject *parent)
    : QObject(parent)
    , m_announce(new QTimer(this))
    , m_expire(new QTimer(this))
{
    m_announce->setInterval(3000);
    connect(m_announce, &QTimer::timeout, this, &ClubBeacon::announce);
    m_expire->setInterval(1000);
    connect(m_expire, &QTimer::timeout, this, &ClubBeacon::expire);
}

bool ClubBeacon::start(const QString &token, const QString &machine, QString *error)
{
    m_token = token;
    m_machine = machine;
    if (m_udp)
        return true;
    m_udp = new QUdpSocket(this);
    if (!m_udp->bind(QHostAddress::AnyIPv4, m_discoveryPort, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        if (error)
            *error = m_udp->errorString();
        delete m_udp;
        m_udp = nullptr;
        return false;
    }
    connect(m_udp, &QUdpSocket::readyRead, this, &ClubBeacon::onDatagram);
    m_expire->start();
    return true;
}

void ClubBeacon::stop()
{
    m_announce->stop();
    m_expire->stop();
    m_isServer = false;
    if (m_udp) {
        // may be called from a slot of serverSeen(), inside onDatagram()
        m_udp->disconnect(this);
        m_udp->close();
        m_udp->deleteLater();
        m_udp = nullptr;
    }
    if (!m_servers.isEmpty()) {
        m_servers.clear();
        emit serversChanged();
    }
}

bool ClubBeacon::isRunning() const
{
    return m_udp != nullptr;
}

void ClubBeacon::setServer(const ClubServerInfo &self)
{
    m_self = self;
    m_isServer = true;
    m_announce->start();
    announce();
}

void ClubBeacon::clearServer()
{
    m_isServer = false;
    m_announce->stop();
}

void ClubBeacon::query()
{
    broadcast(QJsonDocument(QJsonObject{ { QStringLiteral("mbclubq"), kClubProtocolVersion },
                                         { QStringLiteral("club"), m_token },
                                         { QStringLiteral("machine"), m_machine } })
                  .toJson(QJsonDocument::Compact));
}

void ClubBeacon::broadcast(const QByteArray &data)
{
    if (!m_udp)
        return;
    m_udp->writeDatagram(data, QHostAddress::Broadcast, m_discoveryPort);
    // some networks only pass the broadcast address of the interface; tests on one computer
    // need the loopback
    m_udp->writeDatagram(data, QHostAddress::LocalHost, m_discoveryPort);
    for (const QNetworkInterface &iface : QNetworkInterface::allInterfaces()) {
        if (!(iface.flags() & QNetworkInterface::IsUp) || !(iface.flags() & QNetworkInterface::CanBroadcast))
            continue;
        for (const QNetworkAddressEntry &e : iface.addressEntries())
            if (e.ip().protocol() == QAbstractSocket::IPv4Protocol && !e.broadcast().isNull())
                m_udp->writeDatagram(data, e.broadcast(), m_discoveryPort);
    }
}

void ClubBeacon::announce()
{
    if (!m_isServer)
        return;
    broadcast(QJsonDocument(QJsonObject{ { QStringLiteral("mbclub"), kClubProtocolVersion },
                                         { QStringLiteral("club"), m_token },
                                         { QStringLiteral("machine"), m_machine },
                                         { QStringLiteral("name"), m_self.name },
                                         { QStringLiteral("port"), int(m_self.port) },
                                         { QStringLiteral("started"), double(m_self.started) },
                                         { QStringLiteral("epoch"), m_self.epoch } })
                  .toJson(QJsonDocument::Compact));
}

void ClubBeacon::onDatagram()
{
    bool changed = false;
    QPointer<QUdpSocket> udp = m_udp;
    while (udp && udp == m_udp && udp->hasPendingDatagrams()) {
        QByteArray data;
        data.resize(int(udp->pendingDatagramSize()));
        QHostAddress from;
        udp->readDatagram(data.data(), data.size(), &from);
        const QJsonObject o = QJsonDocument::fromJson(data).object();
        if (str(o, "club") != m_token || str(o, "machine") == m_machine)
            continue;
        if (o.value(QLatin1String("mbclubq")).toInt() == kClubProtocolVersion) {
            announce(); // a client or a new server asks
            continue;
        }
        if (o.value(QLatin1String("mbclub")).toInt() != kClubProtocolVersion)
            continue;
        ClubServerInfo info;
        info.address = QHostAddress(from.toIPv4Address());
        info.port = quint16(o.value(QLatin1String("port")).toInt(kClubPort));
        info.machine = str(o, "machine").left(64);
        info.name = str(o, "name").left(80);
        info.epoch = str(o, "epoch").left(64);
        info.started = num(o, "started");
        info.seen = QDateTime::currentDateTimeUtc();
        bool found = false;
        for (ClubServerInfo &old : m_servers)
            if (old.machine == info.machine) {
                // the same computer over loopback and over the network: keep the network address
                if (info.address.isLoopback() && !old.address.isLoopback())
                    info.address = old.address;
                changed = changed || old.epoch != info.epoch || old.address != info.address;
                old = info;
                found = true;
            }
        if (!found) {
            m_servers.append(info);
            changed = true;
        }
        emit serverSeen(info);
    }
    if (changed)
        emit serversChanged();
}

void ClubBeacon::expire()
{
    const QDateTime now = QDateTime::currentDateTimeUtc();
    bool changed = false;
    for (int i = int(m_servers.size()) - 1; i >= 0; --i)
        if (m_servers.at(i).seen.msecsTo(now) > 10000) {
            m_servers.remove(i);
            changed = true;
        }
    if (changed)
        emit serversChanged();
}

// ---------------------------------------------------------------------------
// ClubServer

ClubServer::ClubServer(ClubStore *store, QObject *parent)
    : QObject(parent)
    , m_store(store)
    , m_ping(new QTimer(this))
{
    m_ping->setInterval(20000);
    connect(m_ping, &QTimer::timeout, this, [this] {
        for (Client *c : std::as_const(m_clients))
            if (c->socket && c->welcomed)
                c->socket->write(encodeLine({ { QStringLiteral("t"), QStringLiteral("ping") } }));
    });
}

ClubServer::~ClubServer()
{
    close();
}

bool ClubServer::listen(quint16 port, const QString &token, const QString &machine, const QString &name,
                        QString *error)
{
    close();
    m_token = token;
    m_machine = machine;
    m_name = name;
    m_server = new QTcpServer(this);
    if (!m_server->listen(QHostAddress::Any, port)) {
        if (error)
            *error = tr("Port %1 cannot be opened: %2").arg(port).arg(m_server->errorString());
        delete m_server;
        m_server = nullptr;
        return false;
    }
    connect(m_server, &QTcpServer::newConnection, this, &ClubServer::onNewConnection);
    m_ping->start();
    return true;
}

void ClubServer::close()
{
    m_ping->stop();
    for (Client *c : std::as_const(m_clients)) {
        if (c->socket) {
            c->socket->disconnect(this);
            c->socket->abort();
            c->socket->deleteLater();
        }
        delete c;
    }
    const bool had = !m_clients.isEmpty();
    m_clients.clear();
    if (m_server) {
        m_server->close();
        delete m_server;
        m_server = nullptr;
    }
    if (had)
        emit clientsChanged();
}

bool ClubServer::isListening() const
{
    return m_server && m_server->isListening();
}

quint16 ClubServer::port() const
{
    return m_server ? m_server->serverPort() : 0;
}

int ClubServer::clientCount() const
{
    int n = 0;
    for (const Client *c : m_clients)
        if (c->welcomed)
            ++n;
    return n;
}

QStringList ClubServer::clientNames() const
{
    QStringList names;
    for (const Client *c : m_clients)
        if (c->welcomed)
            names << c->name;
    return names;
}

void ClubServer::notifyChanged()
{
    const QByteArray line = encodeLine({ { QStringLiteral("t"), QStringLiteral("changed") },
                                         { QStringLiteral("seq"), double(m_store->seq()) } });
    for (Client *c : std::as_const(m_clients))
        if (c->socket && c->welcomed)
            c->socket->write(line);
}

void ClubServer::onNewConnection()
{
    while (QTcpSocket *s = m_server->nextPendingConnection()) {
        auto *c = new Client;
        c->socket = s;
        m_clients.append(c);
        connect(s, &QTcpSocket::readyRead, this, [this, s] { onReadyRead(s); });
        connect(s, &QTcpSocket::disconnected, this, [this, s] { drop(s); });
        // a client that does not say hello is dropped
        QTimer::singleShot(15000, s, [this, s] {
            for (Client *c : std::as_const(m_clients))
                if (c->socket == s && !c->welcomed)
                    s->abort();
        });
    }
}

void ClubServer::drop(QTcpSocket *socket)
{
    for (int i = 0; i < m_clients.size(); ++i)
        if (m_clients.at(i)->socket == socket) {
            const bool welcomed = m_clients.at(i)->welcomed;
            delete m_clients.takeAt(i);
            socket->deleteLater();
            if (welcomed)
                emit clientsChanged();
            return;
        }
}

void ClubServer::onReadyRead(QTcpSocket *socket)
{
    Client *client = nullptr;
    for (Client *c : std::as_const(m_clients))
        if (c->socket == socket)
            client = c;
    if (!client)
        return;
    client->buffer += socket->readAll();
    QVector<QJsonObject> lines;
    if (!takeLines(client->buffer, &lines)) {
        socket->abort();
        return;
    }
    for (const QJsonObject &m : std::as_const(lines)) {
        onMessage(*client, m);
        if (!client->socket || client->socket->state() != QAbstractSocket::ConnectedState)
            return;
    }
}

void ClubServer::onMessage(Client &c, const QJsonObject &m)
{
    const QString t = str(m, "t");
    if (t == QLatin1String("hello")) {
        QString reason;
        if (m.value(QLatin1String("v")).toInt() != kClubProtocolVersion)
            reason = QStringLiteral("version");
        else if (str(m, "club") != m_token)
            reason = QStringLiteral("club");
        if (!reason.isEmpty()) {
            c.socket->write(encodeLine({ { QStringLiteral("t"), QStringLiteral("refused") },
                                         { QStringLiteral("reason"), reason } }));
            c.socket->disconnectFromHost();
            return;
        }
        c.welcomed = true;
        c.machine = str(m, "machine").left(64);
        c.name = str(m, "name").left(80);
        c.socket->write(encodeLine({ { QStringLiteral("t"), QStringLiteral("welcome") },
                                     { QStringLiteral("epoch"), m_store->epoch() },
                                     { QStringLiteral("machine"), m_machine },
                                     { QStringLiteral("name"), m_name } }));
        emit clientsChanged();
        return;
    }
    if (!c.welcomed)
        return;
    if (t == QLatin1String("push")) {
        const qint64 since = num(m, "since");
        bool changed = false;
        QStringList rejected;
        for (const QJsonValue &v : m.value(QLatin1String("items")).toArray()) {
            const ClubItem item = ClubItem::fromJson(v.toObject());
            if (m_store->merge(item, true))
                changed = true;
            else
                rejected << item.key();
        }
        QVector<ClubItem> answer = m_store->since(since);
        // the newer versions of items the client pushed in an older version
        for (const QString &key : std::as_const(rejected)) {
            const int slash = int(key.indexOf(QLatin1Char('/')));
            const ClubItem *have = m_store->find(key.left(slash), key.mid(slash + 1));
            if (have && have->seq <= since)
                answer.append(*have);
        }
        c.socket->write(encodeLine({ { QStringLiteral("t"), QStringLiteral("pull") },
                                     { QStringLiteral("seq"), double(m_store->seq()) },
                                     { QStringLiteral("items"), toArray(answer) } }));
        if (changed) {
            emit storeChanged();
            // the other clients fetch it
            const QByteArray line = encodeLine({ { QStringLiteral("t"), QStringLiteral("changed") },
                                                 { QStringLiteral("seq"), double(m_store->seq()) } });
            for (Client *other : std::as_const(m_clients))
                if (other != &c && other->socket && other->welcomed)
                    other->socket->write(line);
        }
    }
}

// ---------------------------------------------------------------------------
// ClubClient

ClubClient::ClubClient(ClubStore *store, QObject *parent)
    : QObject(parent)
    , m_store(store)
    , m_socket(new QTcpSocket(this))
    , m_ping(new QTimer(this))
{
    connect(m_socket, &QTcpSocket::connected, this, &ClubClient::onConnected);
    connect(m_socket, &QTcpSocket::readyRead, this, &ClubClient::onReadyRead);
    connect(m_socket, &QTcpSocket::disconnected, this, [this] {
        m_syncing = false;
        setState(State::Disconnected);
    });
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    connect(m_socket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
#else
    connect(m_socket, QOverload<QAbstractSocket::SocketError>::of(&QTcpSocket::error), this, [this](QAbstractSocket::SocketError) {
#endif
        if (m_state != State::Disconnected) {
            emit error(m_socket->errorString());
            m_socket->abort();
            m_syncing = false;
            setState(State::Disconnected);
        }
    });
    m_ping->setInterval(20000);
    connect(m_ping, &QTimer::timeout, this, [this] {
        if (m_state != State::Connected)
            return;
        // the server pings every 20 s: a connection without data for a minute is dead (WLAN gone)
        if (m_lastData.msecsTo(QDateTime::currentDateTimeUtc()) > 60000) {
            m_socket->abort();
            m_syncing = false;
            setState(State::Disconnected);
            return;
        }
        m_socket->write(encodeLine({ { QStringLiteral("t"), QStringLiteral("ping") } }));
    });
}

ClubClient::~ClubClient()
{
    m_socket->disconnect(this);
    m_socket->abort();
}

void ClubClient::setState(State s)
{
    if (s == m_state)
        return;
    m_state = s;
    if (s == State::Connected)
        m_ping->start();
    else if (s == State::Disconnected)
        m_ping->stop();
    emit stateChanged();
}

void ClubClient::connectToServer(const QString &host, quint16 port, const QString &token, const QString &machine,
                                 const QString &name)
{
    m_socket->abort();
    m_buffer.clear();
    m_host = host;
    m_port = port;
    m_token = token;
    m_machine = machine;
    m_name = name;
    m_syncing = false;
    setState(State::Connecting);
    m_socket->connectToHost(host, port);
}

void ClubClient::disconnectFromServer()
{
    m_socket->abort();
    m_syncing = false;
    setState(State::Disconnected);
}

void ClubClient::onConnected()
{
    m_lastData = QDateTime::currentDateTimeUtc();
    m_socket->write(encodeLine({ { QStringLiteral("t"), QStringLiteral("hello") },
                                 { QStringLiteral("v"), kClubProtocolVersion },
                                 { QStringLiteral("app"), QStringLiteral("mbChess " MBCHESS_VERSION) },
                                 { QStringLiteral("club"), m_token },
                                 { QStringLiteral("machine"), m_machine },
                                 { QStringLiteral("name"), m_name } }));
}

void ClubClient::sync()
{
    if (m_state != State::Connected)
        return;
    if (m_syncing) {
        m_syncAgain = true;
        return;
    }
    m_syncing = true;
    m_syncAgain = false;
    // a new server (another computer, or the same one started anew) gets everything:
    // it may have missed changes the old server had
    const bool fresh = m_store->serverEpoch() != m_epoch;
    m_pushed = (fresh || m_pushAll) ? m_store->items() : m_store->dirty();
    m_pushAll = false;
    m_socket->write(encodeLine({ { QStringLiteral("t"), QStringLiteral("push") },
                                 { QStringLiteral("since"), double(fresh ? 0 : m_store->serverSeq()) },
                                 { QStringLiteral("items"), toArray(m_pushed) } }));
}

void ClubClient::onReadyRead()
{
    m_lastData = QDateTime::currentDateTimeUtc();
    m_buffer += m_socket->readAll();
    QVector<QJsonObject> lines;
    if (!takeLines(m_buffer, &lines)) {
        emit error(tr("The club server sent data that cannot be read."));
        disconnectFromServer();
        return;
    }
    for (const QJsonObject &m : std::as_const(lines))
        onMessage(m);
}

void ClubClient::onMessage(const QJsonObject &m)
{
    const QString t = str(m, "t");
    if (t == QLatin1String("welcome")) {
        m_epoch = str(m, "epoch");
        m_serverMachine = str(m, "machine");
        m_serverName = str(m, "name");
        setState(State::Connected);
        sync();
    } else if (t == QLatin1String("refused")) {
        emit refused(str(m, "reason"));
        disconnectFromServer();
    } else if (t == QLatin1String("pull")) {
        int received = 0;
        for (const QJsonValue &v : m.value(QLatin1String("items")).toArray())
            if (m_store->merge(ClubItem::fromJson(v.toObject()), false))
                ++received;
        m_store->clearDirty(m_pushed);
        m_pushed.clear();
        m_store->setServerState(m_epoch, num(m, "seq"));
        m_syncing = false;
        m_lastSync = QDateTime::currentDateTime();
        emit synced(received);
        if (m_syncAgain)
            sync();
    } else if (t == QLatin1String("changed")) {
        if (num(m, "seq") > m_store->serverSeq())
            sync();
    }
}

} // namespace mbc::net
