// SPDX-License-Identifier: GPL-3.0-or-later
#include "online.h"

#include "betaexpiry.h"
#include "camera.h"
#include "chessclock.h"
#include "enginemanager.h"
#include "gamemanager.h"
#include "onlinepanel.h"
#include "players.h"

#include <chesscore/notation.h>
#include <net/fics.h>
#include <net/lan.h>
#include <net/lichess.h>

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QGuiApplication>
#include <QClipboard>
#include <QListWidget>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>

using namespace mbc;
using mbc::net::Session;

namespace {
const char *const kFicsHost = "freechess.org";
constexpr quint16 kFicsPort = 5000;

// The user's name for games with another mbChess and for invitations
QString ownName()
{
    return players::active().displayName(); // the active player (menu File > Players)
}

QString downloadPage()
{
    const QString beta = beta::downloadUrl();
    return beta.isEmpty() ? QStringLiteral("https://github.com/mbergmann-sh/mbChess") : beta;
}
} // namespace

OnlineController::OnlineController(GameManager *gm, QWidget *window)
    : QObject(window)
    , m_gm(gm)
    , m_window(window)
    , m_panel(new OnlinePanel(window))
    , m_cameraPanel(new CameraPanel(window))
    , m_camera(new CameraSource(this))
{

    connect(m_cameraPanel, &CameraPanel::cameraToggled, this, &OnlineController::setCameraOn);
    connect(m_camera, &CameraSource::frame, this, [this](const QImage &image) {
        m_cameraPanel->showOwnFrame(image);
        if (auto *lan = qobject_cast<net::LanSession *>(m_session.data()))
            lan->sendVideoFrame(encodeCameraFrame(image));
    });
    connect(m_camera, &CameraSource::errorOccurred, this, [this](const QString &text) {
        m_panel->addMessage(text, Session::Error);
        if (showStatus)
            showStatus(text, 10000);
        setCameraOn(false);
    });
    connect(m_gm, &GameManager::localMoveMade, this, &OnlineController::onLocalMove);
    connect(m_gm, &GameManager::gameEnded, this, [this](Result result, const QString &reason) {
        // mate, stalemate, draw by rule: with another mbChess both boards decide it
        if (auto *lan = qobject_cast<net::LanSession *>(m_session.data()); lan && gameOnBoard())
            lan->gameOverOnBoard(result, reason);
    });
    connect(m_gm, &GameManager::onlineFlagFell, this, [this](Color side) {
        if (m_session && gameOnBoard())
            m_session->flagFell(side);
    });
    connect(m_panel, &OnlinePanel::drawRequested, this, [this] {
        if (m_session && m_session->inGame()) {
            m_session->offerDraw();
            if (showStatus)
                showStatus(tr("Draw offered."), 5000);
        }
    });
    connect(m_panel, &OnlinePanel::declineDrawRequested, this, [this] {
        if (m_session)
            m_session->declineDraw();
    });
    connect(m_panel, &OnlinePanel::resignRequested, this, &OnlineController::resign);
    connect(m_panel, &OnlinePanel::abortRequested, this, [this] {
        if (m_session && m_session->inGame())
            m_session->abort();
    });
    connect(m_panel, &OnlinePanel::rematchRequested, this, &OnlineController::rematch);
    connect(m_panel, &OnlinePanel::inviteRequested, this, &OnlineController::inviteByMail);
    connect(m_panel, &OnlinePanel::disconnectRequested, this, &OnlineController::disconnectSession);
    connect(m_panel, &OnlinePanel::challengeRequested, this, [this](const QString &player) {
        auto *lichess = qobject_cast<net::LichessClient *>(m_session.data());
        if (!lichess || !lichess->isConnected())
            return;
        if (confirmEndGame && !confirmEndGame(tr("Challenge"), tr("A game against %1 ends this game.").arg(player)))
            return;
        lichess->challengePlayer(player, m_panel->seekParams());
    });
    connect(m_panel, &OnlinePanel::seekRequested, this, [this] {
        if (!m_session || !m_session->isConnected())
            return;
        if (confirmEndGame && !confirmEndGame(tr("Look for a game"), tr("A game found online ends this game.")))
            return;
        m_session->seek(m_panel->seekParams());
    });
}

OnlineController::~OnlineController() = default;

QMenu *OnlineController::createMenu(QWidget *parent)
{
    m_menu = new QMenu(parent);
    m_ficsAction = m_menu->addAction(QString(), this, &OnlineController::connectFics);
    m_lichessAction = m_menu->addAction(QString(), this, &OnlineController::connectLichess);
    m_menu->addSeparator();
    m_hostAction = m_menu->addAction(QString(), this, &OnlineController::hostLanGame);
    m_joinAction = m_menu->addAction(QString(), this, &OnlineController::joinLanGame);
    m_menu->addSeparator();
    m_inviteAction = m_menu->addAction(QString(), this, &OnlineController::inviteByMail);
    m_menu->addSeparator();
    m_panelAction = m_menu->addAction(QString(), this, [this] {
        if (showPanel)
            showPanel();
    });
    m_cameraAction = m_menu->addAction(QString(), this, [this] {
        m_cameraPanel->fillDevices();
        if (showCamera)
            showCamera();
    });
    m_disconnectAction = m_menu->addAction(QString(), this, &OnlineController::disconnectSession);
    connect(m_menu, &QMenu::aboutToShow, this, &OnlineController::updateActions);
    retranslate();
    updateActions();
    return m_menu;
}

void OnlineController::retranslate()
{
    if (m_menu) {
        m_menu->setTitle(tr("&Online"));
        m_ficsAction->setText(tr("&FICS (Free Internet Chess Server)..."));
        m_lichessAction->setText(tr("&Lichess (lichess.org)..."));
        m_hostAction->setText(tr("&Offer a game (own server)..."));
        m_joinAction->setText(tr("&Join a game of another mbChess..."));
        m_inviteAction->setText(tr("&Invite by email..."));
        m_panelAction->setText(tr("Show the &online panel"));
        m_cameraAction->setText(tr("Show the &camera window"));
        m_disconnectAction->setText(tr("&Disconnect"));
    }
    m_panel->retranslate();
    m_cameraPanel->retranslate();
}

void OnlineController::updateCamera()
{
    auto *lan = qobject_cast<net::LanSession *>(m_session.data());
    const bool possible = lan && lan->peerSupportsVideo();
    if (!possible && m_camera->isRunning())
        setCameraOn(false); // the opponent is gone: the camera goes off
    m_cameraPanel->setAvailable(possible, lan ? lan->peerName() : QString());
}

void OnlineController::setCameraOn(bool on)
{
    auto *lan = qobject_cast<net::LanSession *>(m_session.data());
    if (on) {
        QString error;
        if (!lan || !lan->peerSupportsVideo() || !m_camera->start(m_cameraPanel->selectedDevice(), &error)) {
            if (!error.isEmpty()) {
                m_panel->addMessage(error, Session::Error);
                if (showStatus)
                    showStatus(error, 8000);
            }
            m_cameraPanel->setCameraOn(false);
            return;
        }
    } else {
        m_camera->stop();
    }
    if (lan)
        lan->setCameraOn(on && m_camera->isRunning());
    m_cameraPanel->setCameraOn(on && m_camera->isRunning());
}

void OnlineController::updateActions()
{
    if (!m_menu)
        return;
    const bool connected = m_session && m_session->state() != Session::State::Disconnected;
    m_disconnectAction->setEnabled(connected);
    const auto *lan = qobject_cast<const net::LanSession *>(m_session.data());
    m_inviteAction->setEnabled(m_session && m_session->isConnected() && (!lan || lan->isHost()));
}

bool OnlineController::gameOnBoard() const
{
    return m_serial >= 0 && m_serial == m_gm->gameSerial() && m_gm->settings().online;
}

bool OnlineController::inGame() const
{
    return m_session && m_session->inGame() && gameOnBoard();
}

void OnlineController::resign()
{
    if (!m_session || !m_session->inGame())
        return;
    const int answer = QMessageBox::question(m_window, tr("Resign"), tr("Resign this game against %1?")
                                                                    .arg(m_gameSettings.remoteColor == White
                                                                             ? m_gameSettings.onlineWhite
                                                                             : m_gameSettings.onlineBlack));
    if (answer == QMessageBox::Yes)
        m_session->resign();
}

void OnlineController::leaveGame()
{
    if (!m_session || !m_session->inGame())
        return;
    if (m_session->moves().size() < 2)
        m_session->abort();
    else
        m_session->resign();
    m_serial = -1; // whatever comes from the server now does not belong on the board
}

void OnlineController::shutdown()
{
    if (!m_session)
        return;
    leaveGame();
    m_session->disconnectFromServer();
}

void OnlineController::setSession(Session *session)
{
    if (m_session) {
        m_session->disconnectFromServer();
        disconnect(m_session, nullptr, this, nullptr);
        disconnect(m_session, nullptr, m_panel, nullptr);
        m_session->deleteLater();
    }
    if (m_camera->isRunning())
        setCameraOn(false);
    closeRematchBox();
    m_session = session;
    m_panel->setSession(session);
    updateCamera();
    if (!session)
        return;
    clearOldGame();
    if (auto *lan = qobject_cast<net::LanSession *>(session)) {
        connect(lan, &net::LanSession::peerChanged, this, &OnlineController::updateCamera);
        connect(lan, &net::LanSession::peerChanged, this, &OnlineController::closeRematchBox);
        connect(lan, &net::LanSession::rematchRequested, this, &OnlineController::askRematch);
        // the opponent's engine sends its evaluation with the move: into the evaluation graph
        connect(lan, &net::LanSession::peerEvaluation, this, [this](int ply, const Evaluation &eval) {
            if (gameOnBoard())
                m_gm->setMoveEvaluation(ply, eval);
        });
        connect(lan, &net::LanSession::videoFrameReceived, this, [this](const QByteArray &jpeg) {
            const QImage image = QImage::fromData(jpeg, "JPG");
            if (!image.isNull())
                m_cameraPanel->showPeerFrame(image);
        });
        connect(lan, &net::LanSession::peerCameraChanged, this, [this, lan](bool on) {
            m_cameraPanel->setPeerCameraOn(on);
            if (on) {
                m_cameraPanel->fillDevices();
                if (showCamera)
                    showCamera();
                if (showStatus)
                    showStatus(tr("%1 has switched the camera on (window Camera).").arg(lan->peerName()), 8000);
            }
        });
    }
    connect(session, &Session::gameStarted, this, &OnlineController::onGameStarted);
    connect(session, &Session::movesChanged, this, &OnlineController::onMovesChanged);
    connect(session, &Session::clocksChanged, this, &OnlineController::onClocksChanged);
    connect(session, &Session::gameEnded, this, &OnlineController::onGameEnded);
    connect(session, &Session::drawOffered, this, [this] {
        m_panel->setDrawOffered(true);
        if (showPanel)
            showPanel();
        if (showStatus)
            showStatus(tr("Your opponent offers a draw (panel Online)."), 8000);
    });
    connect(session, &Session::message, m_panel, &OnlinePanel::addMessage);
    connect(session, &Session::errorOccurred, this, [this](const QString &text) {
        m_panel->addMessage(text, Session::Error);
        if (showStatus)
            showStatus(text, 10000);
    });
    connect(session, &Session::stateChanged, this, &OnlineController::updateActions);
    connect(session, &Session::offersChanged, this, [this] {
        for (const net::Offer &o : m_session->offers())
            if (o.challenge && showStatus)
                showStatus(tr("Challenge from %1 (panel Online).").arg(o.player), 8000);
    });
    if (showPanel)
        showPanel();
}

// A new connection starts with an empty message list and, if the last online game is still on
// the board, with the start position. A game of the user's own stays until the new one begins.
void OnlineController::clearOldGame()
{
    m_panel->clearMessages();
    if (!m_gm->settings().online)
        return;
    m_serial = -1;
    GameSettings s = GameSettings::load();
    s.mode = GameSettings::HumanVsHuman;
    s.online = false;
    s.timeControl = TimeControl();
    s.builtinPlayer = GameSettings::NoBuiltin;
    s.opponentName.clear();
    s.ponder = false;
    if (startGame)
        startGame(s, Position::startPosition());
    else
        m_gm->startGame(s, Position::startPosition());
}

void OnlineController::disconnectSession()
{
    if (!m_session)
        return;
    if (m_session->inGame() && gameOnBoard()) {
        if (QMessageBox::question(m_window, tr("Disconnect"),
                                  tr("A game is running. Disconnecting ends it (it is lost or aborted). Disconnect anyway?"))
            != QMessageBox::Yes)
            return;
        leaveGame();
    }
    m_session->disconnectFromServer();
    updateActions();
}

// ---------------------------------------------------------------------------
// The game

void OnlineController::rematch()
{
    closeRematchBox();
    if (!m_session)
        return;
    if (confirmEndGame && !confirmEndGame(tr("Rematch"), tr("A new game ends this game.")))
        return;
    if (m_session) // it may have ended while the question was open
        m_session->rematch();
}

void OnlineController::askRematch()
{
    auto *lan = qobject_cast<net::LanSession *>(m_session.data());
    if (!lan || !lan->canRematch() || !lan->rematchOffered() || m_rematchBox)
        return;
    // not exec(): the connection goes on behind the question
    auto *box = new QMessageBox(QMessageBox::Question, tr("Rematch"),
                                tr("%1 would like a rematch. Start a new game with colours swapped?").arg(lan->peerName()),
                                QMessageBox::NoButton, m_window);
    box->setAttribute(Qt::WA_DeleteOnClose);
    QPushButton *accept = box->addButton(tr("&Accept"), QMessageBox::AcceptRole);
    QPushButton *decline = box->addButton(tr("&Decline"), QMessageBox::RejectRole);
    box->setDefaultButton(accept);
    box->setEscapeButton(decline);
    m_rematchBox = box;
    connect(box, &QMessageBox::buttonClicked, this, [this, accept](QAbstractButton *button) {
        m_rematchBox = nullptr;
        if (button == accept) {
            QTimer::singleShot(0, this, &OnlineController::rematch); // after the box has closed
        } else if (auto *peer = qobject_cast<net::LanSession *>(m_session.data())) {
            peer->sendText(tr("No rematch, thank you.")); // the protocol has no refusal of its own
        }
    });
    box->open();
    if (showStatus)
        showStatus(tr("%1 would like a rematch.").arg(lan->peerName()), 8000);
}

void OnlineController::closeRematchBox()
{
    if (!m_rematchBox)
        return;
    QMessageBox *box = m_rematchBox;
    m_rematchBox = nullptr;
    box->hide();
    box->deleteLater();
}

void OnlineController::onGameStarted(const net::GameStart &g)
{
    closeRematchBox();
    if (confirmEndGame && m_gm->gameInProgress() && !gameOnBoard()) {
        // a game of the user's own is on the board: it ends (the server game has started already)
        if (showStatus)
            showStatus(tr("The online game against %1 starts, your game on the board ends.")
                           .arg(g.localColor == White ? g.black : g.white), 8000);
    }
    GameSettings s = GameSettings::load();
    s.mode = GameSettings::HumanVsHuman;
    s.online = true;
    s.serverRules = !qobject_cast<net::LanSession *>(m_session.data());
    s.remoteColor = ~g.localColor;
    auto named = [](const QString &name, int rating) {
        return rating > 0 ? QStringLiteral("%1 (%2)").arg(name).arg(rating) : name;
    };
    s.onlineWhite = named(g.white, g.whiteRating);
    s.onlineBlack = named(g.black, g.blackRating);
    s.onlineWhiteElo = g.whiteRating;
    s.onlineBlackElo = g.blackRating;
    s.onlineEvent = g.event;
    s.onlineSite = g.site;
    s.timeControl = TimeControl();
    s.timeControl.baseMs = g.baseMs;
    s.timeControl.incrementMs = g.incrementMs;
    if (g.baseMs == 0 && g.incrementMs > 0)
        s.timeControl.baseMs = 1; // "0 + n": the clock still runs
    s.builtinPlayer = GameSettings::NoBuiltin;
    s.opponentName.clear();
    s.engineOptions.clear();
    s.ponder = false;
    if (qobject_cast<net::LanSession *>(m_session.data()) && !m_localEngine.isEmpty()) {
        // an engine plays here (only with another mbChess; FICS and Lichess: humans only)
        s.mode = g.localColor == White ? GameSettings::HumanBlackVsEngine : GameSettings::HumanWhiteVsEngine;
        s.enginePath = m_localEngine;
        s.strengthElo = m_localElo;
        s.threads = m_localThreads;
    }
    Position start = Position::startPosition();
    if (!g.startFen.isEmpty())
        start.setFromFen(g.startFen);
    m_gameSettings = s;
    m_startPosition = start;
    if (startGame)
        startGame(s, start);
    else
        m_gm->startGame(s, start);
    m_serial = m_gm->gameSerial();
    m_panel->setDrawOffered(false);
    if (auto *lan = qobject_cast<net::LanSession *>(m_session.data()))
        lan->setEnginePlays(!m_localEngine.isEmpty());
    for (const QString &uci : g.moves) {
        const Move m = net::parseUciLenient(m_gm->game().nodePosition(m_gm->mainLineEnd()), uci);
        if (m.isNull() || !m_gm->applyRemoteMove(m))
            break;
    }
    m_gm->syncClock(g.whiteMs > 0 ? g.whiteMs : g.baseMs, g.blackMs > 0 ? g.blackMs : g.baseMs, g.moves.size() >= 2);
    m_panel->refresh();
    if (showPanel)
        showPanel();
    if (showStatus)
        showStatus(tr("Online game against %1: you play %2.")
                       .arg(g.localColor == White ? g.black : g.white,
                            g.localColor == White ? tr("White") : tr("Black")),
                   8000);
}

QStringList OnlineController::boardMoves() const
{
    QStringList list;
    const Game &game = m_gm->game();
    for (const Game::NodeId id : game.mainLine())
        if (id != Game::RootNode)
            list << toUci(game.nodeMove(id));
    return list;
}

void OnlineController::onMovesChanged(const QStringList &moves)
{
    if (!gameOnBoard())
        return;
    // between two mbChess an offer stays open for some moves
    const auto *lan = qobject_cast<const net::LanSession *>(m_session.data());
    m_panel->setDrawOffered(lan && lan->drawOfferOpen());
    const QStringList have = boardMoves();
    if (have == moves)
        return;
    if (moves.mid(0, have.size()) == have) {
        // new moves of the server: normally the opponent's one
        for (int i = have.size(); i < moves.size(); ++i) {
            const Move m = net::parseUciLenient(m_gm->game().nodePosition(m_gm->mainLineEnd()), moves.at(i));
            if (m.isNull() || !m_gm->applyRemoteMove(m)) {
                rebuildGame(moves);
                return;
            }
        }
        m_panel->refresh();
        return;
    }
    rebuildGame(moves); // moves taken back (or the server refused a move)
}

void OnlineController::rebuildGame(const QStringList &moves)
{
    // the evaluations of the moves so far stay (the graph would lose them otherwise)
    QVector<Evaluation> evals;
    for (int ply = 1; ply <= moves.size(); ++ply)
        evals.append(m_gm->moveEvaluation(ply));
    if (startGame)
        startGame(m_gameSettings, m_startPosition);
    else
        m_gm->startGame(m_gameSettings, m_startPosition);
    m_serial = m_gm->gameSerial();
    for (const QString &uci : moves) {
        const Move m = net::parseUciLenient(m_gm->game().nodePosition(m_gm->mainLineEnd()), uci);
        if (m.isNull() || !m_gm->applyRemoteMove(m))
            break;
    }
    const QStringList now = boardMoves();
    for (int i = 0; i < evals.size() && i < now.size() && now.at(i) == moves.at(i); ++i)
        if (evals.at(i).valid)
            m_gm->setMoveEvaluation(i + 1, evals.at(i));
    m_panel->refresh();
}

void OnlineController::onClocksChanged(qint64 whiteMs, qint64 blackMs, bool running)
{
    if (gameOnBoard())
        m_gm->syncClock(whiteMs, blackMs, running);
}

void OnlineController::onGameEnded(Result result, const QString &reason)
{
    m_panel->setDrawOffered(false);
    m_panel->addMessage(tr("Game over: %1 %2").arg(reason, resultToString(result)), Session::Info);
    m_panel->refresh();
    if (gameOnBoard() && !m_gm->isGameOver())
        m_gm->endGame(result, reason);
    // the other side may have asked before our game was over
    QTimer::singleShot(0, this, &OnlineController::askRematch);
}

void OnlineController::onLocalMove(const QString &uci)
{
    if (!m_session || !m_session->inGame() || !gameOnBoard())
        return;
    if (auto *lan = qobject_cast<net::LanSession *>(m_session.data())) {
        lan->setClocks(m_gm->clock()->remaining(White), m_gm->clock()->remaining(Black));
        // our engine's evaluation goes with the move, so that the other side's graph shows it
        lan->setMoveEvaluation(m_gm->game().evaluation(m_gm->mainLineEnd()));
    }
    m_session->sendMove(uci);
}

// ---------------------------------------------------------------------------
// Connecting

void OnlineController::connectFics()
{
    FicsLoginDialog dialog(m_window);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (inGame() && confirmEndGame && !confirmEndGame(tr("FICS"), tr("Connecting to FICS ends the online game.")))
        return;
    auto *fics = new net::FicsClient(this);
    setSession(fics);
    fics->connectToServer(dialog.host(), dialog.port(), dialog.user(), dialog.password());
}

void OnlineController::connectLichess()
{
    LichessLoginDialog dialog(m_window);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (inGame() && confirmEndGame && !confirmEndGame(tr("Lichess"), tr("Connecting to Lichess ends the online game.")))
        return;
    auto *lichess = new net::LichessClient(this);
    const QByteArray testServer = qgetenv("MBCHESS_LICHESS_URL"); // for tests: a local server
    if (!testServer.isEmpty())
        lichess->setBaseUrl(QUrl(QString::fromLatin1(testServer)));
    setSession(lichess);
    lichess->connectWithToken(dialog.token());
}

void OnlineController::hostLanGame()
{
    LanHostDialog dialog(m_window);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (inGame() && confirmEndGame && !confirmEndGame(tr("Offer a game"), tr("Offering a game ends the online game.")))
        return;
    m_localEngine = dialog.player()->enginePath();
    m_localElo = dialog.player()->elo();
    m_localThreads = dialog.player()->threads();
    net::LanOffer offer;
    offer.name = dialog.name();
    offer.player = dialog.player()->engineName();
    offer.hostColor = dialog.hostColor();
    offer.minutes = dialog.minutes();
    offer.incrementSec = dialog.incrementSec();
    setSession(nullptr);
    auto *lan = new net::LanSession(this);
    setSession(lan);
    QString error;
    bool ok = lan->startHost(dialog.port(), offer, &error);
    // the usual port is taken, for example by WinUAE with slirp_ports=16016: the next free one
    // (16017 is the search in the network); the panel shows it, others find it by themselves
    for (int port = net::kLanDiscoveryPort + 1; !ok && dialog.port() == net::kLanPort && port <= net::kLanDiscoveryPort + 8; ++port)
        ok = lan->startHost(quint16(port), offer, nullptr);
    if (!ok) {
        m_panel->addMessage(error, Session::Error);
        QMessageBox::warning(m_window, tr("Offer a game"), error);
        setSession(nullptr);
        return;
    }
    connect(lan, &net::LanSession::peerChanged, this, &OnlineController::updateActions);
    if (showStatus)
        showStatus(tr("Waiting for an opponent: join code %1 (panel Online).").arg(lan->joinCode()), 10000);
}

void OnlineController::joinLanGame()
{
    LanJoinDialog dialog(m_window);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (inGame() && confirmEndGame && !confirmEndGame(tr("Join a game"), tr("Joining a game ends the online game.")))
        return;
    m_localEngine = dialog.player()->enginePath();
    m_localElo = dialog.player()->elo();
    m_localThreads = dialog.player()->threads();
    setSession(nullptr);
    auto *lan = new net::LanSession(this);
    setSession(lan);
    connect(lan, &net::LanSession::peerChanged, this, &OnlineController::updateActions);
    lan->join(dialog.address(), dialog.port(), dialog.code(), dialog.name(), dialog.player()->engineName());
}

QString OnlineController::lanInvitation(const net::LanSession *lan, QString *subject)
{
    // the address the opponent connects to: in the WLAN this computer's, in the internet the router's
    const QStringList local = net::LanSession::localAddresses();
    bool ok = false;
    const QString address = QInputDialog::getItem(m_window, tr("Invite by email"),
                                                  tr("Address your opponent connects to:\n"
                                                     "in the same WLAN this computer's address,\n"
                                                     "over the internet the public address of your router\n"
                                                     "(the router must forward port %1 to this computer).")
                                                      .arg(lan->port()),
                                                  local, 0, true, &ok)
                                .trimmed();
    if (!ok || address.isEmpty())
        return QString();
    *subject = tr("Invitation to a game of chess with mbChess");
    return tr("Hello,\n\n"
              "let's play a game of chess, %1 against you, mbChess against mbChess.\n\n"
              "1. Start mbChess and choose menu Online > Join a game of another mbChess.\n"
              "2. Enter address %2, port %3 and the join code %4.\n\n"
              "In the same WLAN mbChess also finds my game in the list by itself.\n\n"
              "mbChess, the free chess program for Windows 10/11, Linux, macOS, Raspberry Pi and Android: %5\n\n"
              "See you on the board!\n")
        .arg(lan->userName(), address)
        .arg(lan->port())
        .arg(lan->joinCode(), downloadPage());
}

void OnlineController::inviteByMail()
{
    if (!m_session || !m_session->isConnected()) {
        QMessageBox::information(m_window, tr("Invite by email"),
                                 tr("First connect or offer a game (menu Online), then the invitation can say "
                                    "where to find you."));
        return;
    }
    const auto *lan = qobject_cast<const net::LanSession *>(m_session.data());
    if (lan && !lan->isHost()) {
        QMessageBox::information(m_window, tr("Invite by email"),
                                 tr("You have joined a game; only the mbChess that offers it can invite."));
        return;
    }
    bool ok = false;
    const QString address = QInputDialog::getText(m_window, tr("Invite by email"),
                                                  tr("Email address of your opponent (one person):"),
                                                  QLineEdit::Normal, QString(), &ok)
                                .trimmed();
    if (!ok)
        return;
    QString subject, body;
    const QString me = m_session->userName();
    const net::SeekParams p = m_panel->seekParams();
    if (lan) {
        body = lanInvitation(lan, &subject);
        if (body.isEmpty())
            return;
    } else if (m_session->serviceName() == QLatin1String("FICS")) {
        subject = tr("Invitation to a game of chess on FICS");
        body = tr("Hello,\n\n"
                  "let's play a game of chess on FICS, the Free Internet Chess Server. I am logged in as \"%1\".\n\n"
                  "1. Log in on www.freechess.org (as a guest is fine), with mbChess (menu Online > FICS) "
                  "or another chess program, server freechess.org, port 5000.\n"
                  "2. Type this command:  match %1 %2 %3\n\n"
                  "mbChess, the free chess program for Windows 10/11, Linux, macOS, Raspberry Pi and Android: %4\n\n"
                  "See you on the board!\n")
                   .arg(me).arg(p.minutes).arg(p.incrementSec).arg(downloadPage());
    } else if (auto *lichess = qobject_cast<net::LichessClient *>(m_session.data())) {
        subject = tr("Invitation to a game of chess on Lichess");
        body = tr("Hello,\n\n"
                  "let's play a game of chess on Lichess. My name there is \"%1\".\n\n"
                  "Open this link, log in (a Lichess account is free) and send me the challenge:\n%2\n\n"
                  "Or, with mbChess: menu Online > Lichess, opponent \"%1\", Look for a game.\n\n"
                  "mbChess, the free chess program for Windows 10/11, Linux, macOS, Raspberry Pi and Android: %3\n\n"
                  "See you on the board!\n")
                   .arg(me, lichess->challengeLink().toString(), downloadPage());
    }
    QUrl url(QStringLiteral("mailto:") + address);
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("subject"), QString::fromLatin1(QUrl::toPercentEncoding(subject)));
    query.addQueryItem(QStringLiteral("body"), QString::fromLatin1(QUrl::toPercentEncoding(body)));
    url.setQuery(query);
    if (!QDesktopServices::openUrl(url)) {
        QGuiApplication::clipboard()->setText(body);
        QMessageBox::warning(m_window, tr("Invite by email"),
                             tr("No mail program could be opened. The invitation is in the clipboard:\n\n%1").arg(body));
    }
    else if (showStatus)
        showStatus(tr("The invitation is in your mail program, ready to send."), 8000);
}

// ---------------------------------------------------------------------------
// Lichess login dialog

LichessLoginDialog::LichessLoginDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("Lichess"));
    QSettings s;
    auto *layout = new QVBoxLayout(this);
    auto *intro = new QLabel(tr("<p>Lichess (lichess.org) is a free chess server. mbChess plays there through the "
                                "<b>Board API</b>: you play the moves yourself, on the board in mbChess or on "
                                "the DGT board. Engines must not help you (Lichess' fair play rules).</p>"
                                "<p>mbChess needs a <b>personal access token</b> of your Lichess account with the "
                                "rights \"Play games with the board API\", \"Create, accept, decline "
                                "challenges\", \"Create, update, and join tournaments\" and \"Read followed "
                                "players\". The button opens the Lichess page that creates it; copy the token "
                                "into the field below.</p>"),
                             this);
    intro->setWordWrap(true);
    layout->addWidget(intro);
    auto *create = new QPushButton(tr("Create a &token on lichess.org..."), this);
    connect(create, &QPushButton::clicked, this, [] { QDesktopServices::openUrl(net::LichessClient::tokenPage()); });
    layout->addWidget(create, 0, Qt::AlignLeft);
    auto *form = new QFormLayout;
    m_token = new QLineEdit(s.value(QStringLiteral("online/lichess/token")).toString(), this);
    m_token->setEchoMode(QLineEdit::PasswordEchoOnEdit);
    m_token->setPlaceholderText(QStringLiteral("lip_..."));
    form->addRow(tr("&Token:"), m_token);
    m_remember = new QCheckBox(tr("&Remember the token on this computer"), this);
    m_remember->setChecked(s.value(QStringLiteral("online/lichess/remember"), true).toBool());
    form->addRow(QString(), m_remember);
    layout->addLayout(form);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("&Connect"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
    setMinimumWidth(520);
}

void LichessLoginDialog::accept()
{
    if (token().isEmpty()) {
        QMessageBox::information(this, windowTitle(), tr("Please enter the token of your Lichess account."));
        return;
    }
    QSettings s;
    s.setValue(QStringLiteral("online/lichess/remember"), m_remember->isChecked());
    if (m_remember->isChecked())
        s.setValue(QStringLiteral("online/lichess/token"), token());
    else
        s.remove(QStringLiteral("online/lichess/token"));
    QDialog::accept();
}

QString LichessLoginDialog::token() const { return m_token->text().trimmed(); }

// ---------------------------------------------------------------------------
// FICS login dialog

FicsLoginDialog::FicsLoginDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("FICS - Free Internet Chess Server"));
    QSettings s;
    auto *layout = new QVBoxLayout(this);
    auto *intro = new QLabel(tr("FICS is a free chess server with players from all over the world. "
                                "Guests play unrated games; with a free account (www.freechess.org) "
                                "your games are rated."), this);
    intro->setWordWrap(true);
    layout->addWidget(intro);
    auto *form = new QFormLayout;
    m_host = new QLineEdit(s.value(QStringLiteral("online/fics/host"), QLatin1String(kFicsHost)).toString(), this);
    m_port = new QSpinBox(this);
    m_port->setRange(1, 65535);
    m_port->setValue(s.value(QStringLiteral("online/fics/port"), kFicsPort).toInt());
    m_guest = new QCheckBox(tr("Log in as &guest"), this);
    m_guest->setChecked(s.value(QStringLiteral("online/fics/guest"), true).toBool());
    m_user = new QLineEdit(s.value(QStringLiteral("online/fics/user")).toString(), this);
    m_password = new QLineEdit(this);
    m_password->setEchoMode(QLineEdit::Password);
    m_userLabel = new QLabel(tr("&Name:"), this);
    m_userLabel->setBuddy(m_user);
    m_passwordLabel = new QLabel(tr("&Password:"), this);
    m_passwordLabel->setBuddy(m_password);
    form->addRow(tr("&Server:"), m_host);
    form->addRow(tr("P&ort:"), m_port);
    form->addRow(QString(), m_guest);
    form->addRow(m_userLabel, m_user);
    form->addRow(m_passwordLabel, m_password);
    layout->addLayout(form);
    auto *note = new QLabel(tr("The password is not stored. Engines must not help you on FICS: in online "
                               "games mbChess switches the analysis and the tutor off."), this);
    note->setWordWrap(true);
    layout->addWidget(note);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("&Connect"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
    connect(m_guest, &QCheckBox::toggled, this, &FicsLoginDialog::updateEnabled);
    updateEnabled();
}

void FicsLoginDialog::updateEnabled()
{
    const bool account = !m_guest->isChecked();
    m_user->setEnabled(account);
    m_password->setEnabled(account);
    m_userLabel->setEnabled(account);
    m_passwordLabel->setEnabled(account);
}

void FicsLoginDialog::accept()
{
    if (!m_guest->isChecked() && (m_user->text().trimmed().isEmpty() || m_password->text().isEmpty())) {
        QMessageBox::information(this, windowTitle(), tr("Please enter name and password, or log in as guest."));
        return;
    }
    QSettings s;
    s.setValue(QStringLiteral("online/fics/host"), host());
    s.setValue(QStringLiteral("online/fics/port"), int(port()));
    s.setValue(QStringLiteral("online/fics/guest"), m_guest->isChecked());
    s.setValue(QStringLiteral("online/fics/user"), m_user->text().trimmed());
    QDialog::accept();
}

QString FicsLoginDialog::host() const { return m_host->text().trimmed(); }
quint16 FicsLoginDialog::port() const { return quint16(m_port->value()); }
QString FicsLoginDialog::user() const { return m_guest->isChecked() ? QString() : m_user->text().trimmed(); }
QString FicsLoginDialog::password() const { return m_guest->isChecked() ? QString() : m_password->text(); }

// ---------------------------------------------------------------------------
// Games with another mbChess

LanPlayerWidget::LanPlayerWidget(QFormLayout *form, QWidget *parent) : QObject(parent)
{
    QSettings s;
    m_who = new QComboBox(parent);
    m_who->addItem(tr("I play myself (board or DGT board)"), QString());
    const QString saved = s.value(QStringLiteral("online/lan/engine")).toString();
    for (const EngineEntry &e : enginemanager::engines()) {
        m_who->addItem(tr("Engine: %1").arg(e.name), e.path);
        if (e.path == saved)
            m_who->setCurrentIndex(m_who->count() - 1);
    }
    m_strength = new QComboBox(parent);
    const int elo = s.value(QStringLiteral("online/lan/elo"), 0).toInt();
    for (int i = 0; i < NewGameDialog::levelCount(); ++i) {
        m_strength->addItem(NewGameDialog::levelName(NewGameDialog::kLevels[i].elo), NewGameDialog::kLevels[i].elo);
        if (NewGameDialog::kLevels[i].elo == elo)
            m_strength->setCurrentIndex(i);
    }
    m_threads = new QSpinBox(parent);
    m_threads->setRange(1, 64);
    m_threads->setValue(s.value(QStringLiteral("online/lan/threads"), 1).toInt());
    m_strengthLabel = new QLabel(tr("S&trength:"), parent);
    m_strengthLabel->setBuddy(m_strength);
    m_threadsLabel = new QLabel(tr("T&hreads:"), parent);
    m_threadsLabel->setBuddy(m_threads);
    form->addRow(tr("&Plays here:"), m_who);
    form->addRow(m_strengthLabel, m_strength);
    form->addRow(m_threadsLabel, m_threads);
    connect(m_who, qOverload<int>(&QComboBox::currentIndexChanged), this, &LanPlayerWidget::updateEnabled);
    updateEnabled();
}

void LanPlayerWidget::updateEnabled()
{
    const bool engine = !enginePath().isEmpty();
    for (QWidget *w : { static_cast<QWidget *>(m_strength), static_cast<QWidget *>(m_threads),
                        static_cast<QWidget *>(m_strengthLabel), static_cast<QWidget *>(m_threadsLabel) })
        w->setEnabled(engine);
}

QString LanPlayerWidget::enginePath() const { return m_who->currentData().toString(); }

QString LanPlayerWidget::engineName() const
{
    if (enginePath().isEmpty())
        return QString();
    return enginemanager::entry(enginePath()).name;
}

int LanPlayerWidget::elo() const { return m_strength->currentData().toInt(); }
int LanPlayerWidget::threads() const { return m_threads->value(); }

void LanPlayerWidget::save() const
{
    QSettings s;
    s.setValue(QStringLiteral("online/lan/engine"), enginePath());
    s.setValue(QStringLiteral("online/lan/elo"), elo());
    s.setValue(QStringLiteral("online/lan/threads"), threads());
}

LanHostDialog::LanHostDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("Offer a game (own server)"));
    QSettings s;
    auto *layout = new QVBoxLayout(this);
    auto *intro = new QLabel(tr("<p>mbChess waits for another mbChess to join. <b>In the same WLAN</b> the other "
                                "mbChess finds the game by itself (menu Online &gt; Join a game). <b>Over the "
                                "internet</b> your router must forward the port (TCP) to this computer; your "
                                "opponent then enters the public address of your router.</p>"
                                "<p>A human or an engine can play on each side. The join code is shown in the "
                                "panel Online; send it with the invitation (menu Online &gt; Invite by email).</p>"),
                             this);
    intro->setWordWrap(true);
    layout->addWidget(intro);
    auto *form2 = new QFormLayout;
    m_name = new QLineEdit(ownName(), this);
    form2->addRow(tr("Your &name:"), m_name);
    m_player = new LanPlayerWidget(form2, this);
    m_color = new QComboBox(this);
    m_color->addItem(tr("random"), QStringLiteral("random"));
    m_color->addItem(tr("White"), QStringLiteral("white"));
    m_color->addItem(tr("Black"), QStringLiteral("black"));
    m_color->setCurrentIndex(qMax(0, m_color->findData(s.value(QStringLiteral("online/lan/color"), QStringLiteral("random")))));
    form2->addRow(tr("&Colour here:"), m_color);
    auto *tc = new QHBoxLayout;
    m_minutes = new QSpinBox(this);
    m_minutes->setRange(0, 600);
    m_minutes->setValue(s.value(QStringLiteral("online/lan/minutes"), 10).toInt());
    m_increment = new QSpinBox(this);
    m_increment->setRange(0, 180);
    m_increment->setValue(s.value(QStringLiteral("online/lan/increment"), 5).toInt());
    tc->addWidget(m_minutes);
    tc->addWidget(new QLabel(tr("minutes +"), this));
    tc->addWidget(m_increment);
    tc->addWidget(new QLabel(tr("seconds per move (0 + 0: no clock)"), this));
    tc->addStretch();
    auto *tcLabel = new QLabel(tr("&Time:"), this);
    tcLabel->setBuddy(m_minutes);
    form2->addRow(tcLabel, tc);
    m_port = new QSpinBox(this);
    m_port->setRange(1024, 65535);
    m_port->setValue(s.value(QStringLiteral("online/lan/port"), int(net::kLanPort)).toInt());
    form2->addRow(tr("P&ort:"), m_port);
    layout->addLayout(form2);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("&Offer"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
    setMinimumWidth(560);
}

void LanHostDialog::accept()
{
    if (name().isEmpty()) {
        QMessageBox::information(this, windowTitle(), tr("Please enter your name."));
        return;
    }
    QSettings s;
    s.setValue(QStringLiteral("online/lan/color"), hostColor());
    s.setValue(QStringLiteral("online/lan/minutes"), minutes());
    s.setValue(QStringLiteral("online/lan/increment"), incrementSec());
    s.setValue(QStringLiteral("online/lan/port"), int(port()));
    m_player->save();
    QDialog::accept();
}

QString LanHostDialog::name() const { return m_name->text().trimmed(); }
QString LanHostDialog::hostColor() const { return m_color->currentData().toString(); }
int LanHostDialog::minutes() const { return m_minutes->value(); }
int LanHostDialog::incrementSec() const { return m_increment->value(); }
quint16 LanHostDialog::port() const { return quint16(m_port->value()); }

LanJoinDialog::LanJoinDialog(QWidget *parent)
    : QDialog(parent)
    , m_browser(new net::LanBrowser(this))
{
    setWindowTitle(tr("Join a game of another mbChess"));
    QSettings s;
    auto *layout = new QVBoxLayout(this);
    m_hostsLabel = new QLabel(this);
    m_hostsLabel->setWordWrap(true);
    layout->addWidget(m_hostsLabel);
    m_hosts = new QListWidget(this);
    m_hosts->setMinimumHeight(110);
    layout->addWidget(m_hosts);
    auto *form = new QFormLayout;
    m_address = new QLineEdit(s.value(QStringLiteral("online/lan/joinAddress")).toString(), this);
    m_address->setPlaceholderText(tr("e.g. 192.168.1.20 or the address from the invitation"));
    m_port = new QSpinBox(this);
    m_port->setRange(1, 65535);
    m_port->setValue(s.value(QStringLiteral("online/lan/joinPort"), int(net::kLanPort)).toInt());
    m_code = new QLineEdit(this);
    m_code->setMaxLength(8);
    m_code->setPlaceholderText(tr("from the invitation or the other screen"));
    connect(m_code, &QLineEdit::textEdited, this, [this](const QString &t) {
        const int pos = m_code->cursorPosition();
        m_code->setText(t.toUpper());
        m_code->setCursorPosition(pos);
    });
    m_name = new QLineEdit(ownName(), this);
    form->addRow(tr("&Address:"), m_address);
    form->addRow(tr("P&ort:"), m_port);
    form->addRow(tr("&Join code:"), m_code);
    form->addRow(tr("Your &name:"), m_name);
    m_player = new LanPlayerWidget(form, this);
    layout->addLayout(form);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("&Join"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
    connect(m_hosts, &QListWidget::currentRowChanged, this, [this](int row) {
        const QVector<net::LanHostInfo> hosts = m_browser->hosts();
        if (row < 0 || row >= hosts.size())
            return;
        m_address->setText(hosts.at(row).address.toString());
        m_port->setValue(hosts.at(row).port);
        m_code->setFocus();
    });
    connect(m_browser, &net::LanBrowser::hostsChanged, this, &LanJoinDialog::fillHosts);
    QString error;
    m_browserFailed = !m_browser->start(&error);
    if (m_browserFailed)
        m_hostsLabel->setText(tr("Games in the WLAN cannot be found (%1). Enter address, port and join code.").arg(error));
    fillHosts();
    setMinimumWidth(560);
}

void LanJoinDialog::fillHosts()
{
    const QString current = m_address->text();
    const QVector<net::LanHostInfo> hosts = m_browser->hosts();
    QSignalBlocker block(m_hosts);
    m_hosts->clear();
    for (const net::LanHostInfo &h : hosts) {
        const QString who = h.player.isEmpty() ? h.name : tr("%1 (engine of %2)").arg(h.player, h.name);
        const QString colour = h.hostColor == QLatin1String("white")   ? tr("you play Black")
                               : h.hostColor == QLatin1String("black") ? tr("you play White")
                                                                       : tr("colours by lot");
        QString text = tr("%1, %2, time %3 - %4:%5").arg(who, colour, h.timeControl, h.address.toString()).arg(h.port);
        if (h.busy)
            text += tr(" (playing)");
        auto *item = new QListWidgetItem(text, m_hosts);
        if (h.busy)
            item->setFlags(item->flags() & ~Qt::ItemIsEnabled);
        if (h.address.toString() == current)
            m_hosts->setCurrentItem(item);
    }
    if (!m_browserFailed)
        m_hostsLabel->setText(hosts.isEmpty() ? tr("Looking for games in the WLAN ... (none found yet). Over the "
                                                   "internet: enter address, port and join code from the invitation.")
                                              : tr("Games in the WLAN (click one, then enter the join code):"));
}

void LanJoinDialog::accept()
{
    if (address().isEmpty() || code().isEmpty() || name().isEmpty()) {
        QMessageBox::information(this, windowTitle(), tr("Please enter address, join code and your name."));
        return;
    }
    QSettings s;
    s.setValue(QStringLiteral("online/lan/joinAddress"), address());
    s.setValue(QStringLiteral("online/lan/joinPort"), int(port()));
    m_player->save();
    QDialog::accept();
}

QString LanJoinDialog::name() const { return m_name->text().trimmed(); }
QString LanJoinDialog::address() const { return m_address->text().trimmed(); }
quint16 LanJoinDialog::port() const { return quint16(m_port->value()); }
QString LanJoinDialog::code() const { return m_code->text().trimmed().toUpper(); }
