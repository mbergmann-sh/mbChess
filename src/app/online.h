// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - games over the network (menu Online): OnlineController owns the connection
// (an mbc::net::Session: FICS, Lichess or another mbChess), the menu and the panel
// "Online". When the server starts a game it starts it in the GameManager (the opponent's
// side is "remote", see GameSettings::online), passes the local moves to the server and
// adds the opponent's moves, clocks and the result from the server to the game.
// The window only shows the game, as always: board, DGT board, notation and clock work
// as in a game against the computer.
#pragma once

#include "newgamedialog.h"

#include <net/session.h>

#include <QDialog>
#include <QObject>
#include <QPointer>

#include <functional>

class CameraPanel;
class CameraSource;
class GameManager;
class OnlinePanel;
namespace mbc::net {
class LanBrowser;
class LanSession;
}
class QAction;
class QCheckBox;
class QComboBox;
class QFormLayout;
class QListWidget;
class QLabel;
class QLineEdit;
class QMenu;
class QMessageBox;
class QSpinBox;
class QWidget;

class OnlineController : public QObject
{
    Q_OBJECT
public:
    OnlineController(GameManager *gm, QWidget *window);
    ~OnlineController() override;

    QMenu *createMenu(QWidget *parent);
    OnlinePanel *panel() const { return m_panel; }
    CameraPanel *cameraPanel() const { return m_cameraPanel; }
    void retranslate();

    // An online game is running on the board.
    bool inGame() const;
    // Menu Game > Resign during an online game: the server gets it.
    void resign();
    // The user leaves the online game for something else: abort (no moves yet) or resign.
    void leaveGame();
    void shutdown();       // the program ends

    // Set by the window
    std::function<bool(const QString &title, const QString &what)> confirmEndGame;
    std::function<void(const GameSettings &, const mbc::Position &)> startGame;
    std::function<void(const QString &, int)> showStatus;
    std::function<void()> showPanel;
    std::function<void()> showCamera;

private:
    void connectFics();
    void connectLichess();
    void hostLanGame();
    void joinLanGame();
    void inviteByMail();
    QString lanInvitation(const mbc::net::LanSession *lan, QString *subject);
    void disconnectSession();
    void clearOldGame();
    void setSession(mbc::net::Session *session);
    void updateActions();
    void updateCamera();      // what the camera window can do with the current connection
    void setCameraOn(bool on);

    void onGameStarted(const mbc::net::GameStart &g);
    void onMovesChanged(const QStringList &moves);
    void onClocksChanged(qint64 whiteMs, qint64 blackMs, bool running);
    void onGameEnded(mbc::Result result, const QString &reason);
    void onLocalMove(const QString &uci);
    void rematch();
    void askRematch();        // the other mbChess wants a rematch: accept or decline
    void closeRematchBox();
    bool gameOnBoard() const;   // the board still shows the online game
    QStringList boardMoves() const;
    void rebuildGame(const QStringList &moves);

    GameManager *m_gm;
    QWidget *m_window;
    OnlinePanel *m_panel;
    CameraPanel *m_cameraPanel;
    CameraSource *m_camera;
    QPointer<mbc::net::Session> m_session;
    QPointer<QMessageBox> m_rematchBox;
    int m_serial = -1;             // GameManager::gameSerial() of the online game
    GameSettings m_gameSettings;   // what it was started with
    mbc::Position m_startPosition;
    // Who plays here in a game with another mbChess: empty path = the user
    QString m_localEngine;
    int m_localElo = 0, m_localThreads = 1;

    QMenu *m_menu = nullptr;
    QAction *m_ficsAction = nullptr;
    QAction *m_lichessAction = nullptr;
    QAction *m_hostAction = nullptr;
    QAction *m_joinAction = nullptr;
    QAction *m_inviteAction = nullptr;
    QAction *m_panelAction = nullptr;
    QAction *m_cameraAction = nullptr;
    QAction *m_disconnectAction = nullptr;
};

// Login to Lichess with a personal access token
class LichessLoginDialog : public QDialog
{
    Q_OBJECT
public:
    explicit LichessLoginDialog(QWidget *parent = nullptr);
    QString token() const;

protected:
    void accept() override;

private:
    QLineEdit *m_token;
    QCheckBox *m_remember;
};

// Login to FICS: server, guest or account
class FicsLoginDialog : public QDialog
{
    Q_OBJECT
public:
    explicit FicsLoginDialog(QWidget *parent = nullptr);
    QString host() const;
    quint16 port() const;
    QString user() const;     // empty: guest
    QString password() const;

protected:
    void accept() override;

private:
    void updateEnabled();

    QLineEdit *m_host;
    QSpinBox *m_port;
    QCheckBox *m_guest;
    QLineEdit *m_user;
    QLineEdit *m_password;
    QLabel *m_userLabel, *m_passwordLabel;
};

// Who plays in a game with another mbChess: the user or an engine (with strength and threads)
class LanPlayerWidget : public QObject
{
    Q_OBJECT
public:
    // adds its rows to form; the widgets belong to parent
    LanPlayerWidget(QFormLayout *form, QWidget *parent);
    QString enginePath() const;   // empty: the user plays
    QString engineName() const;
    int elo() const;
    int threads() const;
    void save() const;

private:
    void updateEnabled();

    QComboBox *m_who;
    QComboBox *m_strength;
    QSpinBox *m_threads;
    QLabel *m_strengthLabel, *m_threadsLabel;
};

// Offer a game to another mbChess (own server)
class LanHostDialog : public QDialog
{
    Q_OBJECT
public:
    explicit LanHostDialog(QWidget *parent = nullptr);
    QString name() const;
    LanPlayerWidget *player() const { return m_player; }
    QString hostColor() const;    // "white", "black", "random"
    int minutes() const;
    int incrementSec() const;
    quint16 port() const;

protected:
    void accept() override;

private:
    QLineEdit *m_name;
    LanPlayerWidget *m_player;
    QComboBox *m_color;
    QSpinBox *m_minutes, *m_increment, *m_port;
};

// Join a game another mbChess offers: found in the WLAN, or address, port and join code
class LanJoinDialog : public QDialog
{
    Q_OBJECT
public:
    explicit LanJoinDialog(QWidget *parent = nullptr);
    QString name() const;
    LanPlayerWidget *player() const { return m_player; }
    QString address() const;
    quint16 port() const;
    QString code() const;

protected:
    void accept() override;

private:
    void fillHosts();

    mbc::net::LanBrowser *m_browser;
    bool m_browserFailed = false;
    QLabel *m_hostsLabel;
    QListWidget *m_hosts;
    QLineEdit *m_name;
    LanPlayerWidget *m_player;
    QLineEdit *m_address;
    QSpinBox *m_port;
    QLineEdit *m_code;
};
