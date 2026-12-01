// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - the club server: the mbChess computers of a club keep their members (players
// of the player management with their ratings) and their matches and tournaments the same.
// One computer in the club network is the server, the others are clients that sync with
// it automatically. Every computer keeps the complete data (ClubStore, a file of its own),
// so it can go on working without the network and any computer can become the server
// when the old one is broken.
//
// Data: items (kind "member" or "event", a uid that is the same on all computers, the time
// of the last change in ms since 1970 and the computer that made it, a deleted flag and the
// data as JSON). Two versions of one item: the later change wins ("last writer wins"), on
// equal times the larger computer id. Merging is therefore the same on every computer, in
// any order. The server numbers every change it stores (seq), so a client only fetches what
// is new since its last sync.
//
// Protocol (TCP, port 16018, one JSON object per line):
//   client -> server {"t":"hello","v":1,"app":"mbChess ...","club":"<token>","machine":"<id>","name":"<computer>"}
//   server -> client {"t":"welcome","epoch":"<id>","machine":"<id>","name":"<computer>"}
//                    or {"t":"refused","reason":"club|version"}
//   client -> server {"t":"push","since":n,"items":[...]}        (its changes; all items after a new server)
//   server -> client {"t":"pull","seq":m,"items":[...]}          (everything changed since n)
//   server -> client {"t":"changed","seq":m}                     (another computer changed something)
//   both             {"t":"ping"}
// Discovery (UDP broadcast, port 16019):
//   server  {"mbclub":1,"club":"<token>","machine":"<id>","name":"...","port":16018,"started":ms,"epoch":"..."}
//   anyone  {"mbclubq":1,"club":"<token>"}   (servers of this club answer at once)
// The token is a hash of the club name and password: computers of another club (or with a
// wrong password) do not see each other.
// Only one server per club: when a server sees another server of its club that started later,
// it steps down and becomes a client of the new one (the user confirmed the takeover there).
#pragma once

#include <QDateTime>
#include <QHash>
#include <QHostAddress>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QVector>

class QTcpServer;
class QTcpSocket;
class QTimer;
class QUdpSocket;

namespace mbc::net {

constexpr quint16 kClubPort = 16018;
constexpr quint16 kClubDiscoveryPort = 16019;
constexpr int kClubProtocolVersion = 1;

struct ClubItem
{
    QString kind;            // "member", "event"
    QString uid;
    qint64 modified = 0;     // ms since 1970 (UTC)
    QString by;              // computer id of the change
    bool deleted = false;
    QJsonObject data;
    // only on this computer, never sent:
    qint64 seq = 0;          // the server's number of the change
    bool dirty = false;      // changed here, not yet at the server
    QJsonObject local;       // book-keeping of the app (local id, what was applied)

    QString key() const { return kind + QLatin1Char('/') + uid; }
    QString version() const { return QString::number(modified) + QLatin1Char(':') + by; }
    bool isNewerThan(const ClubItem &o) const
    {
        return modified > o.modified || (modified == o.modified && by > o.by);
    }
    QJsonObject toJson(bool withLocal = false) const;
    static ClubItem fromJson(const QJsonObject &o, bool withLocal = false);
};

// The club data of this computer
class ClubStore
{
public:
    ClubStore() = default;

    void clear();
    bool load(const QString &file, QString *error = nullptr);
    bool save(const QString &file, QString *error = nullptr) const;
    QJsonObject toJson() const;
    void fromJson(const QJsonObject &o);

    // Another version from the network or a file: stored if it is newer.
    // asServer: the change gets the next number. Returns true if it was stored.
    bool merge(const ClubItem &item, bool asServer);
    // A change made on this computer (modified = now, but always later than the old one)
    ClubItem &setLocal(const QString &kind, const QString &uid, const QJsonObject &data, bool deleted,
                       const QString &machine, bool asServer);

    bool contains(const QString &kind, const QString &uid) const;
    const ClubItem *find(const QString &kind, const QString &uid) const;
    ClubItem *find(const QString &kind, const QString &uid);
    QVector<ClubItem> items(const QString &kind = QString()) const; // sorted by key
    QVector<ClubItem *> itemPointers(const QString &kind = QString());
    QVector<ClubItem> since(qint64 seq) const;   // server: items with seq > seq
    QVector<ClubItem> dirty() const;
    // After a sync: items still in the pushed version are at the server now
    void clearDirty(const QVector<ClubItem> &pushed);
    void markAllDirty();
    int count(const QString &kind, bool withDeleted = false) const;

    qint64 seq() const { return m_seq; }
    // Server: a new epoch whenever this computer becomes the server; the numbers start anew
    void startServerEpoch(const QString &epoch);
    QString epoch() const { return m_epoch; }
    // Client: the server it synced with last, and its number then
    QString serverEpoch() const { return m_serverEpoch; }
    qint64 serverSeq() const { return m_serverSeq; }
    void setServerState(const QString &epoch, qint64 seq)
    {
        m_serverEpoch = epoch;
        m_serverSeq = seq;
    }

private:
    QHash<QString, ClubItem> m_items;
    qint64 m_seq = 0;
    QString m_epoch;
    QString m_serverEpoch;
    qint64 m_serverSeq = 0;
};

// The token of a club (name + password): computers of a club show the same one
QString clubToken(const QString &clubName, const QString &password);

// A server found in the network
struct ClubServerInfo
{
    QHostAddress address;
    quint16 port = kClubPort;
    QString machine, name, epoch;
    qint64 started = 0;
    QDateTime seen;
};

// UDP: servers announce themselves, clients and servers listen
class ClubBeacon : public QObject
{
    Q_OBJECT
public:
    explicit ClubBeacon(QObject *parent = nullptr);
    void setDiscoveryPort(quint16 port) { m_discoveryPort = port; } // tests
    bool start(const QString &token, const QString &machine, QString *error = nullptr);
    void stop();
    bool isRunning() const;
    // Server: announce this server (every 3 s and on every query); empty info stops it
    void setServer(const ClubServerInfo &self);
    void clearServer();
    void query();
    QVector<ClubServerInfo> servers() const { return m_servers; } // seen in the last 10 s, not this computer

signals:
    void serverSeen(const mbc::net::ClubServerInfo &info);
    void serversChanged();

private:
    void onDatagram();
    void broadcast(const QByteArray &data);
    void announce();
    void expire();

    QUdpSocket *m_udp = nullptr;
    QTimer *m_announce;
    QTimer *m_expire;
    quint16 m_discoveryPort = kClubDiscoveryPort;
    QString m_token, m_machine;
    bool m_isServer = false;
    ClubServerInfo m_self;
    QVector<ClubServerInfo> m_servers;
};

// The server: the clients push their changes and fetch the others'
class ClubServer : public QObject
{
    Q_OBJECT
public:
    ClubServer(ClubStore *store, QObject *parent = nullptr);
    ~ClubServer() override;
    bool listen(quint16 port, const QString &token, const QString &machine, const QString &name,
                QString *error = nullptr);
    void close();
    bool isListening() const;
    quint16 port() const;
    int clientCount() const;
    QStringList clientNames() const;
    // Something changed on the server computer itself: the clients fetch it
    void notifyChanged();

signals:
    // Items of clients were stored: apply them on this computer
    void storeChanged();
    void clientsChanged();

private:
    struct Client
    {
        QPointer<QTcpSocket> socket;
        QByteArray buffer;
        bool welcomed = false;
        QString machine, name;
    };
    void onNewConnection();
    void onReadyRead(QTcpSocket *socket);
    void onMessage(Client &c, const QJsonObject &m);
    void drop(QTcpSocket *socket);

    ClubStore *m_store;
    QTcpServer *m_server = nullptr;
    QVector<Client *> m_clients;
    QString m_token, m_machine, m_name;
    QTimer *m_ping;
};

// A client: connects to the server, pushes its changes and fetches the others'
class ClubClient : public QObject
{
    Q_OBJECT
public:
    enum class State { Disconnected, Connecting, Connected };
    ClubClient(ClubStore *store, QObject *parent = nullptr);
    ~ClubClient() override;
    void connectToServer(const QString &host, quint16 port, const QString &token, const QString &machine,
                         const QString &name);
    void disconnectFromServer();
    State state() const { return m_state; }
    QString serverName() const { return m_serverName; }
    QString serverMachine() const { return m_serverMachine; }
    QString host() const { return m_host; }
    quint16 port() const { return m_port; }
    // Push the changes of this computer and fetch the others' (after connecting it runs by itself)
    void sync();
    bool syncing() const { return m_syncing; }
    QDateTime lastSync() const { return m_lastSync; }

signals:
    void stateChanged();
    // A sync is done; received = items stored from the server
    void synced(int received);
    void refused(const QString &reason);
    void error(const QString &text);

private:
    void onConnected();
    void onReadyRead();
    void onMessage(const QJsonObject &m);
    void setState(State s);

    ClubStore *m_store;
    QTcpSocket *m_socket;
    QByteArray m_buffer;
    State m_state = State::Disconnected;
    QString m_host, m_token, m_machine, m_name, m_serverName, m_serverMachine, m_epoch;
    quint16 m_port = kClubPort;
    bool m_syncing = false;
    bool m_syncAgain = false;
    bool m_pushAll = false;
    QVector<ClubItem> m_pushed;
    QDateTime m_lastSync, m_lastData;
    QTimer *m_ping;
};

} // namespace mbc::net
