// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - the panel "Online" (a dock window) for games over the network: who is
// connected where, the running game with buttons for draw, resignation and rematch,
// looking for a game (seek or challenge), the open seeks and challenges, and a console
// with the server's messages and chat.
#pragma once

#include <net/session.h>

#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QGroupBox;
class QTabWidget;

class OnlinePanel : public QWidget
{
    Q_OBJECT
public:
    explicit OnlinePanel(QWidget *parent = nullptr);

    // What the panel offers depends on the service: the seek box (FICS, Lichess), the list of
    // seeks (FICS) and the console (all).
    void setSession(mbc::net::Session *session);
    void retranslate();
    void refresh();
    void addMessage(const QString &text, int kind);
    void clearMessages();
    void setDrawOffered(bool offered);
    void setSeeking(bool on);
    mbc::net::SeekParams seekParams() const;

signals:
    void drawRequested();
    void declineDrawRequested();
    void resignRequested();
    void abortRequested();
    void rematchRequested();
    void inviteRequested();
    void disconnectRequested();
    void seekRequested();
    void challengeRequested(const QString &player); // Lichess: a player one follows

private:
    void acceptSelectedOffer();
    void declineSelectedOffer();
    void sendInput();
    void fillOffers();
    void saveSeekParams() const;
    void fillTournaments();
    void fillFriends();

    mbc::net::Session *m_session = nullptr;
    bool m_seeking = false;
    QLabel *m_status;
    QLabel *m_gameInfo;
    QWidget *m_drawRow;
    QLabel *m_drawLabel;
    QPushButton *m_drawAccept, *m_drawDecline;
    QPushButton *m_draw, *m_resign, *m_abort, *m_rematch, *m_invite, *m_disconnect;
    QGroupBox *m_seekBox;
    QLabel *m_minutesLabel, *m_incrementLabel, *m_colorLabel, *m_opponentLabel;
    QSpinBox *m_minutes, *m_increment;
    QCheckBox *m_rated;
    QComboBox *m_color;
    QLineEdit *m_opponent;
    QPushButton *m_seek, *m_unseek;
    QLabel *m_offersLabel;
    QListWidget *m_offers;
    QPushButton *m_accept, *m_decline;
    // Lichess: arena tournaments and the players one follows
    QTabWidget *m_lichessTabs;
    QListWidget *m_tournaments;
    QPushButton *m_join, *m_withdraw, *m_refreshTournaments;
    QListWidget *m_friends;
    QPushButton *m_challengeFriend, *m_refreshFriends;
    QPlainTextEdit *m_console;
    QLineEdit *m_input;
    QPushButton *m_send;
};
