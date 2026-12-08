// SPDX-License-Identifier: GPL-3.0-or-later
#include "clubsync.h"

#include "events.h"
#include "players.h"
#include "ratedgame.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHostInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTimer>
#include <QUuid>

#include <algorithm>

using mbc::net::ClubItem;
using mbc::net::ClubServerInfo;

namespace club {

namespace {

const QString kMember = QStringLiteral("member");
const QString kEvent = QStringLiteral("event");
const int kBackupsKept = 14;

QString str(const QJsonObject &o, const char *k)
{
    return o.value(QLatin1String(k)).toString();
}

QJsonValue toJsonValue(const QVariant &v)
{
    if (v.userType() == QMetaType::QStringList)
        return QJsonArray::fromStringList(v.toStringList());
    return v.toString();
}

QVariant fromJsonValue(const QJsonValue &v)
{
    if (v.isArray()) {
        QStringList l;
        for (const QJsonValue &x : v.toArray())
            l << x.toString();
        return l;
    }
    return v.toString();
}

// The keys of a profile that are the same on all computers (not: the settings of each
// computer, an unfinished rated game, the club uid itself)
bool syncedKey(const QString &k)
{
    return k != QLatin1String("uid") && !k.startsWith(QLatin1String("settings/")) && k != QLatin1String("rated/pending");
}

QJsonObject profileFields(const QString &localId)
{
    QSettings s;
    s.beginGroup(QStringLiteral("players/") + localId);
    QJsonObject fields;
    const QStringList keys = s.allKeys();
    for (const QString &k : keys)
        if (syncedKey(k))
            fields.insert(k, toJsonValue(s.value(k)));
    return fields;
}

QByteArray fileHash(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return QByteArray();
    return QCryptographicHash::hash(f.readAll(), QCryptographicHash::Md5).toHex();
}

QByteArray readFile(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QString hashOf(const QByteArray &a)
{
    return QString::fromLatin1(QCryptographicHash::hash(a, QCryptographicHash::Sha1).toHex());
}

QString eventFile(const QString &id)
{
    return events::folder() + QLatin1Char('/') + id + QStringLiteral(".json");
}

QString newUid()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

} // namespace

// ---------------------------------------------------------------------------
// Settings

Settings settings()
{
    QSettings s;
    Settings c;
    c.mode = Mode(qBound(0, s.value(QStringLiteral("club/mode"), 0).toInt(), 2));
    c.clubName = s.value(QStringLiteral("club/name")).toString();
    c.password = s.value(QStringLiteral("club/password")).toString();
    c.serverAddress = s.value(QStringLiteral("club/serverAddress")).toString();
    c.port = quint16(s.value(QStringLiteral("club/port"), int(mbc::net::kClubPort)).toInt());
    if (c.port == 0)
        c.port = mbc::net::kClubPort;
    return c;
}

void saveSettings(const Settings &c)
{
    QSettings s;
    s.setValue(QStringLiteral("club/mode"), int(c.mode));
    s.setValue(QStringLiteral("club/name"), c.clubName.trimmed());
    s.setValue(QStringLiteral("club/password"), c.password);
    s.setValue(QStringLiteral("club/serverAddress"), c.serverAddress.trimmed());
    s.setValue(QStringLiteral("club/port"), int(c.port));
}

QString machineId()
{
    QSettings s;
    QString id = s.value(QStringLiteral("club/machineId")).toString();
    if (id.isEmpty()) {
        id = newUid();
        s.setValue(QStringLiteral("club/machineId"), id);
    }
    return id;
}

QString machineName()
{
    QString name = QHostInfo::localHostName();
    if (name.isEmpty())
        name = QSysInfo::machineHostName();
    if (name.isEmpty())
        name = QSysInfo::prettyProductName();
    return name;
}

QString storeFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/club/store.json");
}

QString backupFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/club/backups");
}

// ---------------------------------------------------------------------------

ClubSync *ClubSync::instance()
{
    static ClubSync *sync = new ClubSync;
    return sync;
}

ClubSync::ClubSync()
    : m_collectTimer(new QTimer(this))
    , m_periodic(new QTimer(this))
{
    m_collectTimer->setSingleShot(true);
    m_collectTimer->setInterval(1500);
    connect(m_collectTimer, &QTimer::timeout, this, [this] {
        if (m_mode != Mode::Off)
            collect();
    });
    m_periodic->setInterval(15000);
    connect(m_periodic, &QTimer::timeout, this, [this] {
        if (m_mode == Mode::Off)
            return;
        collect();
        if (m_mode == Mode::Client) {
            if (!m_client || m_client->state() == mbc::net::ClubClient::State::Disconnected)
                connectClient();
            else if (m_client->state() == mbc::net::ClubClient::State::Connected
                     && (!m_lastSync.isValid() || m_lastSync.secsTo(QDateTime::currentDateTime()) > 120))
                m_client->sync();
        }
    });
    connect(players::notifier(), &players::Notifier::profilesChanged, this, &ClubSync::scheduleCollect);
    connect(players::notifier(), &players::Notifier::activeChanged, this, &ClubSync::scheduleCollect);
}

QString ClubSync::token() const
{
    return mbc::net::clubToken(m_settings.clubName, m_settings.password);
}

bool ClubSync::joined() const
{
    return QSettings().value(QStringLiteral("club/joined/") + token(), false).toBool();
}

void ClubSync::setJoined()
{
    QSettings().setValue(QStringLiteral("club/joined/") + token(), true);
}

void ClubSync::loadStore()
{
    QString error;
    if (!m_store.load(storeFile(), &error)) {
        // a broken file is kept for a look; the newest backup takes its place
        QFile::rename(storeFile(), storeFile() + QStringLiteral(".broken"));
        const QStringList list = backups();
        if (!list.isEmpty() && m_store.load(list.constFirst()))
            emit notice(tr("The club data could not be read (%1); the backup \"%2\" was loaded.")
                            .arg(error, QFileInfo(list.constFirst()).fileName()));
        else
            m_store.clear();
    }
}

void ClubSync::saveStore()
{
    QString error;
    if (!m_store.save(storeFile(), &error))
        qWarning("mbChess: club data not saved: %s", qPrintable(error));
}

void ClubSync::start(bool checkServer)
{
    if (!m_started)
        loadStore();
    m_started = true;
    m_settings = settings();
    stopAll();
    m_mode = m_settings.mode;
    if (m_mode == Mode::Off) {
        emit statusChanged();
        return;
    }
    if (m_settings.clubName.trimmed().isEmpty()) {
        m_mode = Mode::Off;
        emit statusChanged();
        return;
    }
    if (m_mode == Mode::Server)
        startServer(checkServer);
    else
        startClient();
    m_periodic->start();
    emit statusChanged();
}

void ClubSync::shutdown()
{
    if (m_mode != Mode::Off)
        collect();
    stopAll();
    saveStore();
}

void ClubSync::stopAll()
{
    m_periodic->stop();
    if (m_server) {
        m_server->close();
        m_server->deleteLater();
        m_server = nullptr;
    }
    if (m_client) {
        m_client->disconnect(this);
        m_client->disconnectFromServer();
        m_client->deleteLater();
        m_client = nullptr;
    }
    if (m_beacon) {
        m_beacon->stop();
        m_beacon->deleteLater();
        m_beacon = nullptr;
    }
    m_serverMachine.clear();
    m_serverStarted = 0;
    m_lastError.clear();
}

bool ClubSync::apply(const Settings &s, QString *error)
{
    saveSettings(s);
    start(false); // the dialog looked for another server and asked
    if (s.mode == Mode::Server && !(m_server && m_server->isListening())) {
        if (error)
            *error = m_lastError;
        return false;
    }
    return true;
}

void ClubSync::startServer(bool checkFirst)
{
    QString error;
    if (!m_beacon) {
        m_beacon = new mbc::net::ClubBeacon(this);
        if (!m_beacon->start(token(), machineId(), &error))
            qWarning("mbChess: club discovery not available: %s", qPrintable(error));
        connect(m_beacon, &mbc::net::ClubBeacon::serverSeen, this, &ClubSync::onServerSeen);
    }
    if (checkFirst) {
        // at the start of the program: another computer may have become the server while this
        // one was off (or broken). Then this one only syncs with it; taking over is only done
        // by hand (dialog, with a confirmation).
        m_beacon->query();
        QTimer::singleShot(2500, this, [this] {
            if (m_mode != Mode::Server || m_server || !m_beacon)
                return;
            const QVector<ClubServerInfo> others = m_beacon->servers();
            if (others.isEmpty()) {
                startServer(false);
                return;
            }
            m_settings.mode = Mode::Client;
            saveSettings(m_settings);
            stopAll();
            m_mode = Mode::Client;
            startClient();
            m_periodic->start();
            emit notice(tr("The computer \"%1\" has become the club server while this computer was off. This "
                           "computer is a client now and syncs with it. To make this computer the server again, "
                           "use File > Club server and sync.")
                            .arg(others.constFirst().name));
            emit statusChanged();
        });
        return;
    }

    m_store.startServerEpoch(newUid());
    setJoined();
    m_server = new mbc::net::ClubServer(&m_store, this);
    if (!m_server->listen(m_settings.port, token(), machineId(), machineName(), &error)) {
        m_lastError = error;
        emit notice(tr("The club server cannot start: %1").arg(error));
        m_server->deleteLater();
        m_server = nullptr;
        return;
    }
    connect(m_server, &mbc::net::ClubServer::storeChanged, this, [this] { afterChange(true); });
    connect(m_server, &mbc::net::ClubServer::clientsChanged, this, &ClubSync::statusChanged);
    m_serverStarted = QDateTime::currentMSecsSinceEpoch();
    ClubServerInfo self;
    self.port = m_server->port();
    self.machine = machineId();
    self.name = machineName();
    self.epoch = m_store.epoch();
    self.started = m_serverStarted;
    m_beacon->setServer(self);
    collect();
    saveStore();
    dailyBackup();
}

void ClubSync::startClient()
{
    m_beacon = new mbc::net::ClubBeacon(this);
    QString error;
    if (!m_beacon->start(token(), machineId(), &error))
        qWarning("mbChess: club discovery not available: %s", qPrintable(error));
    connect(m_beacon, &mbc::net::ClubBeacon::serverSeen, this, &ClubSync::onServerSeen);
    m_client = new mbc::net::ClubClient(&m_store, this);
    connect(m_client, &mbc::net::ClubClient::stateChanged, this, [this] {
        if (m_client->state() == mbc::net::ClubClient::State::Connected)
            m_lastError.clear();
        emit statusChanged();
    });
    connect(m_client, &mbc::net::ClubClient::synced, this, [this](int) {
        m_lastSync = QDateTime::currentDateTime();
        const bool first = !joined();
        afterChange(true);
        if (first) {
            // now the profiles of this computer can be joined with the club's members
            setJoined();
            collect();
        }
        emit statusChanged();
    });
    connect(m_client, &mbc::net::ClubClient::refused, this, [this](const QString &reason) {
        const QString text = reason == QLatin1String("club")
            ? tr("The club server refused the connection: club name or password are not the same.")
            : tr("The club server refused the connection: it runs another version of mbChess.");
        if (m_lastError != text)
            emit notice(text);
        m_lastError = text;
        emit statusChanged();
    });
    connect(m_client, &mbc::net::ClubClient::error, this, [this](const QString &text) {
        m_lastError = text;
        emit statusChanged();
    });
    m_beacon->query();
    // a fixed address does not wait for the search
    if (!m_settings.serverAddress.trimmed().isEmpty())
        QTimer::singleShot(0, this, &ClubSync::connectClient);
    else
        QTimer::singleShot(2500, this, [this] {
            if (m_client && m_client->state() == mbc::net::ClubClient::State::Disconnected)
                connectClient();
        });
}

void ClubSync::connectClient()
{
    if (!m_client)
        return;
    QString host = m_settings.serverAddress.trimmed();
    quint16 port = m_settings.port;
    if (!host.isEmpty()) {
        // "host:port" (not for IPv6 addresses with more than one colon)
        const int colon = int(host.lastIndexOf(QLatin1Char(':')));
        if (colon > 0 && host.count(QLatin1Char(':')) == 1) {
            port = quint16(host.mid(colon + 1).toInt());
            host = host.left(colon);
            if (port == 0)
                port = m_settings.port;
        }
        m_client->connectToServer(host, port, token(), machineId(), machineName());
        return;
    }
    QVector<ClubServerInfo> list = m_beacon ? m_beacon->servers() : QVector<ClubServerInfo>();
    if (list.isEmpty()) {
        if (m_beacon)
            m_beacon->query();
        return;
    }
    // the newest server (an old one steps down when it sees it)
    std::sort(list.begin(), list.end(),
              [](const ClubServerInfo &a, const ClubServerInfo &b) { return a.started > b.started; });
    const ClubServerInfo &s = list.constFirst();
    m_serverMachine = s.machine;
    m_serverStarted = s.started;
    m_client->connectToServer(s.address.toString(), s.port, token(), machineId(), machineName());
}

void ClubSync::onServerSeen(const ClubServerInfo &info)
{
    if (m_mode == Mode::Server) {
        if (!m_server || !m_server->isListening())
            return; // did not start (port taken): nothing to step down from
        // two servers of one club: the one switched on later wins (it was confirmed there)
        if (info.started > m_serverStarted || (info.started == m_serverStarted && info.machine > machineId()))
            QTimer::singleShot(0, this, [this, info] {
                if (m_mode == Mode::Server)
                    stepDown(info);
            });
        return;
    }
    if (m_mode != Mode::Client || !m_client || !m_settings.serverAddress.trimmed().isEmpty())
        return;
    const bool disconnected = m_client->state() == mbc::net::ClubClient::State::Disconnected;
    if (disconnected) {
        connectClient();
    } else if (info.machine != m_serverMachine && info.started > m_serverStarted) {
        // another computer took over
        m_client->disconnectFromServer();
        connectClient();
    }
}

void ClubSync::stepDown(const ClubServerInfo &newServer)
{
    collect();
    saveStore();
    m_settings.mode = Mode::Client;
    saveSettings(m_settings);
    stopAll();
    m_mode = Mode::Client;
    startClient();
    m_periodic->start();
    emit notice(tr("The computer \"%1\" is the club server now. This computer has become a client and syncs "
                   "with it; it keeps all club data as a backup.")
                    .arg(newServer.name));
    emit statusChanged();
}

void ClubSync::searchServers(const QString &clubName, const QString &password)
{
    if (!m_search) {
        m_search = new mbc::net::ClubBeacon(this);
    }
    m_search->stop();
    QString error;
    if (m_search->start(mbc::net::clubToken(clubName, password), machineId(), &error))
        m_search->query();
}

QVector<ClubServerInfo> ClubSync::otherServers() const
{
    return m_search ? m_search->servers() : QVector<ClubServerInfo>();
}

bool ClubSync::isConnected() const
{
    if (m_mode == Mode::Server)
        return m_server && m_server->isListening();
    return m_client && m_client->state() == mbc::net::ClubClient::State::Connected;
}

int ClubSync::memberCount() const
{
    return m_store.count(kMember);
}

int ClubSync::eventCount() const
{
    return m_store.count(kEvent);
}

QString ClubSync::statusText() const
{
    switch (m_mode) {
    case Mode::Off:
        return QString();
    case Mode::Server:
        if (!m_server || !m_server->isListening())
            return tr("server not running");
        return tr("server, %n client(s)", nullptr, m_server->clientCount());
    case Mode::Client:
        if (!m_client)
            return QString();
        switch (m_client->state()) {
        case mbc::net::ClubClient::State::Connected:
            return tr("synced");
        case mbc::net::ClubClient::State::Connecting:
            return tr("connecting...");
        case mbc::net::ClubClient::State::Disconnected:
            return tr("offline");
        }
    }
    return QString();
}

QString ClubSync::statusDetail() const
{
    QStringList lines;
    switch (m_mode) {
    case Mode::Off:
        lines << tr("The club sync is off.");
        break;
    case Mode::Server:
        if (m_server && m_server->isListening()) {
            lines << tr("This computer is the club server of \"%1\" (port %2).").arg(m_settings.clubName).arg(m_server->port());
            const QStringList names = m_server->clientNames();
            lines << (names.isEmpty() ? tr("No client is connected.")
                                      : tr("Connected: %1").arg(names.join(QStringLiteral(", "))));
        } else {
            lines << tr("The club server is not running: %1").arg(m_lastError);
        }
        break;
    case Mode::Client:
        if (m_client && m_client->state() == mbc::net::ClubClient::State::Connected)
            lines << tr("Connected with the club server on \"%1\" (%2).").arg(m_client->serverName(), m_client->host());
        else if (m_client && m_client->state() == mbc::net::ClubClient::State::Connecting)
            lines << tr("Connecting with the club server at %1...").arg(m_client->host());
        else
            lines << tr("No club server found. mbChess goes on working and syncs as soon as the server is back.");
        if (!m_lastError.isEmpty())
            lines << m_lastError;
        break;
    }
    if (m_lastSync.isValid())
        lines << tr("Last sync: %1").arg(QLocale().toString(m_lastSync, QLocale::ShortFormat));
    lines << tr("Club data on this computer: %1 members, %2 matches and tournaments.").arg(memberCount()).arg(eventCount());
    return lines.join(QLatin1Char('\n'));
}

void ClubSync::syncNow()
{
    collect();
    if (m_mode == Mode::Client) {
        if (m_client && m_client->state() == mbc::net::ClubClient::State::Connected)
            m_client->sync();
        else
            connectClient();
    } else if (m_mode == Mode::Server && m_server) {
        m_server->notifyChanged();
    }
}

void ClubSync::scheduleCollect()
{
    if (m_applying || m_mode == Mode::Off)
        return;
    m_collectTimer->start();
}

void ClubSync::afterChange(bool fromNetwork)
{
    Q_UNUSED(fromNetwork)
    applyStore();
    saveStore();
    dailyBackup();
    emit statusChanged();
}

// ---------------------------------------------------------------------------
// Backups and the sync file

void ClubSync::dailyBackup()
{
    QDir().mkpath(backupFolder());
    const QString file = backupFolder() + QStringLiteral("/club-%1.json").arg(QDate::currentDate().toString(Qt::ISODate));
    m_store.save(file);
    QDir dir(backupFolder());
    const QStringList list = dir.entryList({ QStringLiteral("club-*.json") }, QDir::Files, QDir::Name | QDir::Reversed);
    for (int i = kBackupsKept; i < list.size(); ++i)
        dir.remove(list.at(i));
}

bool ClubSync::backupNow(QString *error)
{
    collect();
    QDir().mkpath(backupFolder());
    const QString file = backupFolder() + QStringLiteral("/club-%1.json").arg(QDate::currentDate().toString(Qt::ISODate));
    return m_store.save(file, error);
}

QStringList ClubSync::backups() const
{
    QDir dir(backupFolder());
    QStringList list;
    for (const QString &f : dir.entryList({ QStringLiteral("club-*.json") }, QDir::Files, QDir::Name | QDir::Reversed))
        list << dir.absoluteFilePath(f);
    return list;
}

bool ClubSync::exportFile(const QString &file, QString *error)
{
    if (!m_started)
        start();
    setJoined();
    // what this computer has, also with the sync switched off
    collect();
    saveStore();
    QJsonArray items;
    for (const ClubItem &i : m_store.items())
        items.append(i.toJson());
    const QJsonObject o{ { QStringLiteral("format"), QStringLiteral("mbChess-club") },
                         { QStringLiteral("v"), mbc::net::kClubProtocolVersion },
                         { QStringLiteral("club"), m_settings.clubName },
                         { QStringLiteral("computer"), machineName() },
                         { QStringLiteral("exported"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate) },
                         { QStringLiteral("items"), items } };
    QSaveFile f(file);
    if (!f.open(QIODevice::WriteOnly)) {
        if (error)
            *error = f.errorString();
        return false;
    }
    f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
    if (!f.commit()) {
        if (error)
            *error = f.errorString();
        return false;
    }
    return true;
}

bool ClubSync::importFile(const QString &file, int *changed, QString *clubName, QString *error)
{
    if (!m_started)
        start();
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = f.errorString();
        return false;
    }
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    const QJsonObject o = doc.object();
    const QString format = str(o, "format");
    if (err.error != QJsonParseError::NoError
        || (format != QLatin1String("mbChess-club") && format != QLatin1String("mbChess-club-store"))) {
        if (error)
            *error = tr("This is not a club file of mbChess.");
        return false;
    }
    if (clubName)
        *clubName = str(o, "club");
    // a backup before: an import cannot be undone
    backupNow();
    int n = 0;
    const bool server = m_mode == Mode::Server;
    for (const QJsonValue &v : o.value(QLatin1String("items")).toArray()) {
        ClubItem item = ClubItem::fromJson(v.toObject());
        if (server)
            item.dirty = false;
        if (m_store.merge(item, server)) {
            ++n;
            // a client passes it on to the server
            if (!server)
                if (ClubItem *stored = m_store.find(item.kind, item.uid))
                    stored->dirty = true;
        }
    }
    setJoined();
    applyStore();
    collect();
    saveStore();
    if (server && m_server && n > 0)
        m_server->notifyChanged();
    else if (m_client && m_client->state() == mbc::net::ClubClient::State::Connected)
        m_client->sync();
    if (changed)
        *changed = n;
    emit statusChanged();
    return true;
}

// ---------------------------------------------------------------------------
// The bridge: local profiles and events <-> club data

QString ClubSync::uidOfLocalId(const QString &localId) const
{
    if (localId.isEmpty())
        return QString();
    return QSettings().value(players::key(localId, QStringLiteral("uid"))).toString();
}

QString ClubSync::localIdOfUid(const QString &uid) const
{
    if (uid.isEmpty())
        return QString();
    QSettings s;
    for (const QString &id : s.value(QStringLiteral("players/list")).toStringList())
        if (s.value(players::key(id, QStringLiteral("uid"))).toString() == uid)
            return id;
    return QString();
}

QString ClubSync::memberFingerprint(const QString &localId) const
{
    return hashOf(QJsonDocument(profileFields(localId)).toJson(QJsonDocument::Compact) + '|'
                  + fileHash(players::picturePath(localId)));
}

QJsonObject ClubSync::memberData(const QString &localId, QString *fingerprint) const
{
    QJsonObject data;
    data.insert(QStringLiteral("fields"), profileFields(localId));
    const QString path = players::picturePath(localId);
    QImage image;
    if (QFileInfo::exists(path) && image.load(path)) {
        if (image.width() > 256 || image.height() > 256)
            image = image.scaled(256, 256, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        QByteArray jpeg;
        QBuffer buffer(&jpeg);
        buffer.open(QIODevice::WriteOnly);
        image.convertToFormat(QImage::Format_RGB32).save(&buffer, "JPEG", 88);
        data.insert(QStringLiteral("picture"), QString::fromLatin1(jpeg.toBase64()));
    }
    if (fingerprint)
        *fingerprint = memberFingerprint(localId);
    return data;
}

QString ClubSync::eventFingerprint(const QString &eventId) const
{
    return hashOf(readFile(eventFile(eventId)) + '|' + readFile(events::pgnFile(eventId)));
}

QJsonObject ClubSync::eventData(const QString &eventId, QString *fingerprint) const
{
    static const QRegularExpression localId(QStringLiteral("^p\\d+$"));
    // local ids -> club uids; a player that is no club member keeps a name of its own
    auto out = [&](const QString &id) {
        if (id.isEmpty())
            return id;
        const QString uid = players::get(id).isValid() ? uidOfLocalId(id) : QString();
        if (!uid.isEmpty())
            return uid;
        if (localId.match(id).hasMatch())
            return QStringLiteral("x-%1-%2").arg(machineId().left(8), id);
        return id;
    };
    const events::Event e = events::load(eventId);
    QJsonObject o = events::toJsonObject(e);
    QJsonArray list;
    for (const QString &p : e.players)
        list.append(out(p));
    o.insert(QStringLiteral("players"), list);
    QJsonArray pairings;
    for (const QJsonValue &v : o.value(QLatin1String("pairings")).toArray()) {
        QJsonObject po = v.toObject();
        po.insert(QStringLiteral("white"), out(str(po, "white")));
        po.insert(QStringLiteral("black"), out(str(po, "black")));
        pairings.append(po);
    }
    o.insert(QStringLiteral("pairings"), pairings);
    QJsonObject data{ { QStringLiteral("event"), o } };
    const QByteArray pgn = readFile(events::pgnFile(eventId));
    if (!pgn.isEmpty())
        data.insert(QStringLiteral("pgn"), QString::fromUtf8(pgn));
    if (fingerprint)
        *fingerprint = eventFingerprint(eventId);
    return data;
}

void ClubSync::collect()
{
    if (m_applying)
        return;
    const int changes = collectMembers() + collectEvents();
    const bool changed = changes > 0;
    if (!changed)
        return;
    saveStore();
    if (m_mode == Mode::Server && m_server)
        m_server->notifyChanged();
    else if (m_mode == Mode::Client && m_client && m_client->state() == mbc::net::ClubClient::State::Connected)
        m_client->sync();
    emit statusChanged();
}

int ClubSync::collectMembers()
{
    int changes = 0;
    const bool server = m_mode == Mode::Server;
    const bool join = joined();
    QSettings s;
    QSet<QString> present;
    const QVector<players::Profile> profiles = players::all();
    for (const players::Profile &p : profiles) {
        QString uid = uidOfLocalId(p.id);
        if (uid.isEmpty()) {
            // before the first sync nothing goes out: the club may have this player already
            if (!join)
                continue;
            // the empty first profile of a new installation is no member
            if (p.firstName.trimmed().isEmpty() && p.lastName.trimmed().isEmpty() && rated::games(p.id) == 0)
                continue;
            ClubItem *match = nullptr;
            for (ClubItem *item : m_store.itemPointers(kMember)) {
                if (item->deleted)
                    continue;
                const QString lid = str(item->local, "id");
                if (!lid.isEmpty() && players::get(lid).isValid())
                    continue; // another profile here is this member
                const QJsonObject f = item->data.value(QLatin1String("fields")).toObject();
                if (str(f, "firstName").trimmed().compare(p.firstName.trimmed(), Qt::CaseInsensitive) == 0
                    && str(f, "lastName").trimmed().compare(p.lastName.trimmed(), Qt::CaseInsensitive) == 0) {
                    match = item;
                    break;
                }
            }
            if (match) {
                uid = match->uid;
                s.setValue(players::key(p.id, QStringLiteral("uid")), uid);
                const int clubGames = str(match->data.value(QLatin1String("fields")).toObject(), "rated/games").toInt();
                if (rated::games(p.id) > clubGames) {
                    match->local = QJsonObject{ { QStringLiteral("id"), p.id } }; // this computer's data wins below
                } else {
                    match->local = QJsonObject{ { QStringLiteral("id"), p.id } };
                    m_applying = true;
                    applyMember(*match);
                    m_applying = false;
                    ++changes;
                    present << p.id;
                    continue;
                }
            } else {
                uid = newUid();
                s.setValue(players::key(p.id, QStringLiteral("uid")), uid);
            }
        }
        present << p.id;
        const ClubItem *item = m_store.find(kMember, uid);
        const QString fp = memberFingerprint(p.id);
        if (!item || str(item->local, "fp") != fp || str(item->local, "id") != p.id) {
            if (item && item->deleted && str(item->local, "applied") != item->version())
                continue; // removed in the club: applyStore() removes it here too
            QString f;
            const QJsonObject data = memberData(p.id, &f);
            ClubItem &it = m_store.setLocal(kMember, uid, data, false, machineId(), server);
            it.local = QJsonObject{ { QStringLiteral("id"), p.id },
                                    { QStringLiteral("applied"), it.version() },
                                    { QStringLiteral("fp"), f } };
            ++changes;
        }
    }
    // removed on this computer
    for (ClubItem *item : m_store.itemPointers(kMember)) {
        const QString lid = str(item->local, "id");
        if (item->deleted || lid.isEmpty() || present.contains(lid) || players::get(lid).isValid())
            continue;
        if (str(item->local, "applied") != item->version())
            continue; // changed elsewhere since: applyStore() brings it back
        ClubItem &it = m_store.setLocal(kMember, item->uid, QJsonObject(), true, machineId(), server);
        it.local = QJsonObject{ { QStringLiteral("applied"), it.version() } };
        ++changes;
    }
    return changes;
}

int ClubSync::collectEvents()
{
    if (!joined())
        return 0;
    int changes = 0;
    const bool server = m_mode == Mode::Server;
    QSet<QString> present;
    const QVector<events::Event> list = events::all();
    for (const events::Event &e : list) {
        present << e.id;
        const ClubItem *item = m_store.find(kEvent, e.id);
        const QString fp = eventFingerprint(e.id);
        if (item && str(item->local, "fp") == fp)
            continue;
        if (item && item->deleted && str(item->local, "applied") != item->version())
            continue;
        QString f;
        const QJsonObject data = eventData(e.id, &f);
        ClubItem &it = m_store.setLocal(kEvent, e.id, data, false, machineId(), server);
        it.local = QJsonObject{ { QStringLiteral("id"), e.id }, { QStringLiteral("applied"), it.version() },
                                { QStringLiteral("fp"), f } };
        ++changes;
    }
    for (ClubItem *item : m_store.itemPointers(kEvent)) {
        const QString lid = str(item->local, "id");
        if (item->deleted || lid.isEmpty() || present.contains(lid) || QFileInfo::exists(eventFile(lid)))
            continue;
        if (str(item->local, "applied") != item->version())
            continue;
        ClubItem &it = m_store.setLocal(kEvent, item->uid, QJsonObject(), true, machineId(), server);
        it.local = QJsonObject{ { QStringLiteral("applied"), it.version() } };
        ++changes;
    }
    return changes;
}

int ClubSync::applyStore()
{
    m_applying = true;
    int n = 0;
    for (ClubItem *item : m_store.itemPointers(kMember))
        if (str(item->local, "applied") != item->version() && applyMember(*item))
            ++n;
    for (ClubItem *item : m_store.itemPointers(kEvent))
        if (str(item->local, "applied") != item->version() && applyEvent(*item))
            ++n;
    m_applying = false;
    if (n > 0) {
        emit players::notifier()->profilesChanged();
        emit players::notifier()->activeChanged();
        emit dataChanged();
    }
    return n;
}

bool ClubSync::applyMember(ClubItem &item)
{
    QString id = str(item.local, "id");
    if (id.isEmpty() || !players::get(id).isValid() || uidOfLocalId(id) != item.uid)
        id = localIdOfUid(item.uid);
    if (item.deleted) {
        if (!id.isEmpty() && players::remove(id)) {
            item.local = QJsonObject{ { QStringLiteral("applied"), item.version() } };
        } else {
            // the last profile of this computer stays (and is no member any more)
            item.local = QJsonObject{ { QStringLiteral("applied"), item.version() } };
            if (!id.isEmpty())
                QSettings().remove(players::key(id, QStringLiteral("uid")));
        }
        return true;
    }
    const QJsonObject fields = item.data.value(QLatin1String("fields")).toObject();
    if (id.isEmpty()) {
        // a profile of the same name that this computer had before it joined the club
        const QString first = str(fields, "firstName").trimmed(), last = str(fields, "lastName").trimmed();
        for (const players::Profile &p : players::all()) {
            if (!uidOfLocalId(p.id).isEmpty())
                continue;
            if ((first.isEmpty() && last.isEmpty())
                || p.firstName.trimmed().compare(first, Qt::CaseInsensitive) != 0
                || p.lastName.trimmed().compare(last, Qt::CaseInsensitive) != 0)
                continue;
            QSettings().setValue(players::key(p.id, QStringLiteral("uid")), item.uid);
            if (rated::games(p.id) > str(fields, "rated/games").toInt()) {
                // this computer's data are the better ones: collect() sends them as a new version
                item.local = QJsonObject{ { QStringLiteral("id"), p.id }, { QStringLiteral("applied"), item.version() } };
                return true;
            }
            id = p.id;
            break;
        }
    }
    if (id.isEmpty()) {
        players::Profile p;
        p.firstName = str(fields, "firstName");
        p.lastName = str(fields, "lastName");
        id = players::save(p);
    }
    {
        QSettings s;
        s.beginGroup(QStringLiteral("players/") + id);
        const QStringList keys = s.allKeys();
        for (const QString &k : keys)
            if (syncedKey(k) && !fields.contains(k))
                s.remove(k);
        for (auto it = fields.constBegin(); it != fields.constEnd(); ++it)
            if (syncedKey(it.key()))
                s.setValue(it.key(), fromJsonValue(it.value()));
        s.setValue(QStringLiteral("uid"), item.uid);
        s.endGroup();
    }
    const QString picture = str(item.data, "picture");
    if (picture.isEmpty()) {
        players::removePicture(id);
    } else {
        QImage image;
        if (image.loadFromData(QByteArray::fromBase64(picture.toLatin1()))) {
            const QString path = players::picturePath(id);
            QDir().mkpath(QFileInfo(path).absolutePath());
            image.save(path, "PNG");
        }
    }
    item.local = QJsonObject{ { QStringLiteral("id"), id },
                              { QStringLiteral("applied"), item.version() },
                              { QStringLiteral("fp"), memberFingerprint(id) } };
    return true;
}

bool ClubSync::applyEvent(ClubItem &item)
{
    const QString id = item.uid;
    if (id.contains(QLatin1Char('/')) || id.contains(QLatin1Char('\\')) || id.contains(QLatin1String("..")))
        return false; // never a path outside the folder
    if (item.deleted) {
        events::remove(id);
        item.local = QJsonObject{ { QStringLiteral("applied"), item.version() } };
        return true;
    }
    auto in = [this](const QString &uid) {
        const QString lid = localIdOfUid(uid);
        return lid.isEmpty() ? uid : lid;
    };
    QJsonObject o = item.data.value(QLatin1String("event")).toObject();
    QJsonArray list;
    for (const QJsonValue &v : o.value(QLatin1String("players")).toArray())
        list.append(in(v.toString()));
    o.insert(QStringLiteral("players"), list);
    QJsonArray pairings;
    for (const QJsonValue &v : o.value(QLatin1String("pairings")).toArray()) {
        QJsonObject po = v.toObject();
        po.insert(QStringLiteral("white"), in(str(po, "white")));
        const QString black = str(po, "black");
        po.insert(QStringLiteral("black"), black.isEmpty() ? black : in(black));
        pairings.append(po);
    }
    o.insert(QStringLiteral("pairings"), pairings);
    events::Event incoming = events::fromJsonObject(id, o);
    QString pgn = str(item.data, "pgn");
    // a tournament with several boards: results and games entered here that the other
    // computer did not have yet stay (and go back to the club with the next collect())
    bool mergedHere = false;
    const events::Event local = events::load(id);
    if (local.isValid() && local.type == incoming.type && local.players == incoming.players) {
        mergedHere = events::mergeResults(incoming, local);
        const QString localPgn = QString::fromUtf8(readFile(events::pgnFile(id)));
        const QString merged = events::mergePgn(pgn, localPgn);
        if (!localPgn.trimmed().isEmpty() && merged != events::mergePgn(pgn, QString())) {
            pgn = merged;
            mergedHere = true;
        }
    }
    events::save(incoming);
    if (pgn.isEmpty()) {
        QFile::remove(events::pgnFile(id));
    } else {
        QSaveFile f(events::pgnFile(id));
        if (f.open(QIODevice::WriteOnly)) {
            f.write(pgn.toUtf8());
            f.commit();
        }
    }
    // an empty fingerprint: collect() sends the merged event as a new version
    item.local = QJsonObject{ { QStringLiteral("id"), id },
                              { QStringLiteral("applied"), item.version() },
                              { QStringLiteral("fp"), mergedHere ? QString() : eventFingerprint(id) } };
    return true;
}

} // namespace club
