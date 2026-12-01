// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - club sync (menu File > Club server and sync): the members of the player
// management (players.*, with their mbChess rating and statistic) and the matches and
// tournaments (events.*) are kept the same on all mbChess computers of a club.
//
// Modes: Off, Client (syncs automatically with the club server it finds in the network, or
// with a fixed address) and Server (this computer is the club server). Only one server per
// club: switching on the server where another one runs needs a confirmation, and the old
// server then becomes a client (net/club.h).
//
// Every computer keeps the complete club data in <AppData>/club/store.json, plus a backup
// per day (the last 14) in <AppData>/club/backups. Without the network it goes on working
// and catches up at the next connection. Any computer can therefore become the server.
// Sync file (.mbclub): export and import by hand (USB stick, e-mail) as a fallback; a
// backup file can be imported the same way.
//
// The bridge between the club data and the local data: each profile gets a club-wide uid
// (QSettings players/<id>/uid). A fingerprint of the local data shows what changed here;
// what changed elsewhere is written into the local profiles and event files. A profile of
// the same name that a computer had before joining is joined with the club member (the one
// with more rated games keeps its data). Settings of each player that belong to one
// computer (tutor, strength of the opponent) are not synced.
#pragma once

#include <net/club.h>

#include <QDateTime>
#include <QObject>
#include <QStringList>

class QTimer;

namespace club {

enum class Mode { Off = 0, Client, Server };

struct Settings
{
    Mode mode = Mode::Off;
    QString clubName;
    QString password;
    QString serverAddress;   // client: empty = find the server in the network; "host" or "host:port"
    quint16 port = mbc::net::kClubPort;
};

Settings settings();
void saveSettings(const Settings &s);
QString machineId();          // random, once per computer
QString machineName();        // the computer's name
QString storeFile();
QString backupFolder();

class ClubSync : public QObject
{
    Q_OBJECT
public:
    static ClubSync *instance();

    // Reads the settings and starts the mode (main window, at the start)
    // checkServer: a server that finds another server of the club becomes a client
    void start(bool checkServer = true);
    void shutdown();
    Mode mode() const { return m_mode; }
    // Changes the settings and restarts. Server: the caller checked otherServers() before.
    bool apply(const Settings &s, QString *error = nullptr);

    // Searches club servers in the network (for the confirmation before switching on a server)
    void searchServers(const QString &clubName, const QString &password);
    QVector<mbc::net::ClubServerInfo> otherServers() const;

    // Text for the status bar and the dialog
    QString statusText() const;
    QString statusDetail() const;
    bool isConnected() const;
    QDateTime lastSync() const { return m_lastSync; }
    int memberCount() const;
    int eventCount() const;

    // Syncs now (client: with the server; server: tells the clients)
    void syncNow();

    // Sync file
    bool exportFile(const QString &file, QString *error = nullptr);
    // Returns the number of members/events that were new or newer
    bool importFile(const QString &file, int *changed, QString *clubName, QString *error = nullptr);
    QStringList backups() const;  // newest first, full paths
    bool backupNow(QString *error = nullptr);

    // For tests: the bridge without the network
    void collect();
    int applyStore();

signals:
    void statusChanged();
    // Something important for the user (server taken over by another computer, refused, ...)
    void notice(const QString &text);
    // Members or events of other computers arrived
    void dataChanged();

private:
    ClubSync();
    void stopAll();
    void startClient();
    void startServer(bool checkFirst);
    void connectClient();
    void onServerSeen(const mbc::net::ClubServerInfo &info);
    void stepDown(const mbc::net::ClubServerInfo &newServer);
    void scheduleCollect();
    void afterChange(bool fromNetwork);
    void loadStore();
    void saveStore();
    void dailyBackup();
    bool joined() const;
    void setJoined();
    QString token() const;

    // bridge
    int collectMembers();
    int collectEvents();
    QJsonObject memberData(const QString &localId, QString *fingerprint) const;
    QJsonObject eventData(const QString &eventId, QString *fingerprint) const;
    QString memberFingerprint(const QString &localId) const;
    QString eventFingerprint(const QString &eventId) const;
    bool applyMember(mbc::net::ClubItem &item);
    bool applyEvent(mbc::net::ClubItem &item);
    QString localIdOfUid(const QString &uid) const;
    QString uidOfLocalId(const QString &localId) const;

    Settings m_settings;
    Mode m_mode = Mode::Off;
    mbc::net::ClubStore m_store;
    mbc::net::ClubBeacon *m_beacon = nullptr;
    mbc::net::ClubServer *m_server = nullptr;
    mbc::net::ClubClient *m_client = nullptr;
    mbc::net::ClubBeacon *m_search = nullptr;
    QTimer *m_collectTimer;   // debounced collect after local changes
    QTimer *m_periodic;       // collect + reconnect + sync
    QDateTime m_lastSync;
    qint64 m_serverStarted = 0;
    QString m_serverMachine;  // client: the server it uses
    QString m_lastError;
    bool m_applying = false;
    bool m_started = false;
};

} // namespace club
