// SPDX-License-Identifier: GPL-3.0-or-later
#include "mainwindow.h"
#include "gameanalyzer.h"
#include "variationboard.h"
#include "openingexplorer.h"
#include "diagramexport.h"
#include "updatecheck.h"
#include "databaseeditor.h"
#include "repertoirereview.h"

#include "chessbaseimport.h"
#include "online.h"
#include "onlinepanel.h"
#include "camera.h"

#include "trainer.h"
#include "trainingpanel.h"
#include "openingexplainer.h"

#include "gamemanager.h"

#include "benchmark.h"
#include "benchmarkdialog.h"
#include "benchmarkwindow.h"
#include "boardeditordialog.h"
#include "boardtrainingdialog.h"
#include "notationexplain.h"
#include "notationtrainerdialog.h"
#include "mastergamesdialog.h"
#include "chessschooldialog.h"
#include "ratedgame.h"
#include "events.h"
#include "eventsdialog.h"
#include "playerdialog.h"
#include "clubdialog.h"
#include "clubsync.h"
#include "rankingdialog.h"
#include "players.h"
#include "betaexpiry.h"
#include "tutor.h"
#include "tutordialog.h"
#include "matesearchdialog.h"
#include "opponents.h"
#include "splashscreen.h"
#include "statusfield.h"
#ifdef Q_OS_WIN
#include "htmlhelp.h"
#endif

#include "mbchess_codename.h"
#ifdef MBCHESS_HAVE_DGT
#include "dgtdialog.h"
#include <dgt/dgtboard.h>
#include <dgt/dgtscanner.h>
#endif
#include "engineanalysis.h"
#include "tablebasedialog.h"
#include "tablebases.h"

#include "boardwidget.h"
#include "chessclock.h"
#include "enginedialog.h"
#include "enginemanager.h"
#include "evalgraphwidget.h"
#include "gamelistwidget.h"
#include "guitheme.h"
#include "languagemanager.h"
#include "notationwidget.h"
#include "soundplayer.h"
#include "themes.h"
#include "datafolders.h"
#include "mobile.h"
#include "keepawake.h"

#include <chesscore/notation.h>
#include <pgn/pgn.h>

#include <QAction>
#include <QUrl>
#include <QDesktopServices>
#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDate>
#include <QDir>
#include <QDockWidget>
#include <QPixmap>
#include <QHBoxLayout>
#include <QDialogButtonBox>
#include <QDialog>
#include <QFormLayout>
#include <QSpinBox>
#include <QCheckBox>
#include <QHash>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenuBar>
#include <QPainter>
#include <QMessageBox>
#include <memory>
#include <QProgressDialog>
#include <QRandomGenerator>
#include <QProgressBar>
#include <QPushButton>
#include <QStyle>
#include <QToolButton>
#include <QRegularExpression>
#include <QFile>
#include <QSettings>
#include <QStatusBar>
#include <QScreen>
#include <QSysInfo>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>

using namespace mbc;

// Version of the dock layout; a saved layout of another version is ignored.
static const int kLayoutVersion = 2;

// A heading inside a menu. QMenu::addSection() shows its text only in some styles (not in
// the Windows style and not in Fusion): there the groups looked like doubled entries.
static QAction *addMenuHeading(QMenu *menu, const QString &text)
{
    if (!menu->isEmpty())
        menu->addSeparator();
    QAction *a = menu->addAction(text);
    a->setEnabled(false);
    QFont f = a->font();
    f.setBold(true);
    a->setFont(f);
    return a;
}
using mbc::engine::SearchInfo;
using mbc::engine::UciEngine;

namespace {
// The separators between the docks. The dark design draws them itself (with a grip);
// the system style gets a thin bar that turns blue under the mouse.
void applySeparatorStyle(QMainWindow *w)
{
    w->setStyleSheet(guitheme::current() == QLatin1String("dark")
        ? QString()
        : QStringLiteral(
              "QMainWindow::separator { background: palette(mid); width: 5px; height: 5px; }"
              "QMainWindow::separator:hover { background: palette(highlight); }"));
}
} // namespace

MainWindow::MainWindow(LanguageManager *languages, QWidget *parent)
    : QMainWindow(parent)
    , m_languages(languages)
    , m_gm(new GameManager(languages, this))
    , m_game(m_gm->game())
{
    startup::progress(15, tr("Window, board styles and piece sets"));
    createUi();

    // The window shows what the game manager does.
    connect(m_gm, &GameManager::changed, this, &MainWindow::updateView);
    connect(m_gm, &GameManager::changed, this, [this] { updateKeepAwake(); });
    connect(m_gm, &GameManager::engineOutputChanged, this, [this](const QString &line) {
        if (!m_analysis->isRunning())
            m_engineOutput->setText(line);
    });
    connect(m_gm, &GameManager::movePlayed, m_sound, &SoundPlayer::playMove);
    connect(m_gm, &GameManager::gameEnded, this, &MainWindow::onGameEnded);
    connect(m_gm, &GameManager::playerNamesChanged, m_clockWidget, &ClockWidget::setNames);
    connect(m_gm, &GameManager::engineError, this, &MainWindow::onEngineError);
    connect(m_gm, &GameManager::statusMessage, this, &MainWindow::showStatus);
    connect(m_gm, &GameManager::chessbookProgress, this, [this](const QString &text) {
        m_chessbookLabel->setText(text);
        m_chessbookLabel->setVisible(!text.isEmpty());
    });

    // Start with a human-vs-human game without clock; "New game" offers the saved settings.
    startup::progress(45, tr("Engines, opening book and chessbooks"));
    GameSettings initial = GameSettings::load();
    initial.mode = GameSettings::HumanVsHuman;
    initial.timeControl = TimeControl();
    startGame(initial, Position::startPosition());
    m_gm->setWaitingForGame(true); // no moves until the user starts or opens a game
    updateView();

    startup::progress(65, tr("Texts and window layout"));
    retranslateUi();
    restoreWindowState();
    m_trainingDock->hide(); // shown with a training task
    m_explainDock->hide();  // shown with Training > Openings > Explain
    m_onlineDock->hide();   // shown when connecting (menu Online)
    m_cameraDock->hide();   // shown with menu Online or when the opponent's camera goes on

#ifdef MBCHESS_HAVE_DGT
    m_dgt = new dgt::Board(this);
    m_dgtScanner = new dgt::Scanner(this);
    connect(m_dgt, &dgt::Board::connected, this, [this] {
        showStatus(tr("DGT board connected on %1.").arg(m_dgt->portName()), 5000);
        updateDgtStatus();
    });
    connect(m_dgt, &dgt::Board::boardChanged, this, &MainWindow::onDgtBoardChanged);
    connect(m_dgt, &dgt::Board::connectionLost, this, [this](const QString &reason) {
        showStatus(reason, 8000);
        m_dgtStatus->setText(tr("not connected"));
        m_dgtStatus->setToolTip(reason + QLatin1Char('\n')
                                + tr("mbChess connects again as soon as the board answers."));
        updateDgtStatus(); // icon and menu: no board any more
    });
    connect(m_dgtScanner, &dgt::Scanner::probing, this, [this](const QString &port) {
        if (!m_dgtQuiet && dgtWanted())
            m_dgtStatus->setText(tr("checking %1 ...").arg(port));
    });
    connect(m_dgtScanner, &dgt::Scanner::portProbed, this, [this](const dgt::ProbeResult &r) {
        if (r.found && m_dgtFoundPort.isEmpty())
            m_dgtFoundPort = r.port;
    });
    connect(m_dgtScanner, &dgt::Scanner::finished, this, &MainWindow::dgtSearchFinished);
    // plugging in / switching on: the watcher looks at the ports every 2 s
    m_dgtWatcher = new QTimer(this);
    m_dgtWatcher->setInterval(2000);
    connect(m_dgtWatcher, &QTimer::timeout, this, &MainWindow::dgtWatch);
    m_dgtKnownPorts = dgtPortNames();
    updateDgtIcon();
    m_dgtWatcher->start();
#endif
    initClub();
}

void MainWindow::initClub()
{
    auto *sync = club::ClubSync::instance();
    connect(sync, &club::ClubSync::statusChanged, this, &MainWindow::updateClubStatus);
    connect(sync, &club::ClubSync::notice, this, [this](const QString &text) {
        showStatus(text, 10000);
        auto *box = new QMessageBox(QMessageBox::Information, tr("Club server"), text, QMessageBox::Ok, this);
        box->setAttribute(Qt::WA_DeleteOnClose);
        box->setWindowModality(Qt::NonModal);
        box->show();
    });
    connect(sync, &club::ClubSync::dataChanged, this, [this] {
        showStatus(tr("Club data of other computers arrived."), 5000);
    });
    // after the window is up: the server search must not hold the start
    QTimer::singleShot(500, sync, [sync] { sync->start(); });
    updateClubStatus();
}

MainWindow::~MainWindow() = default; // the game manager stops the engines

bool MainWindow::confirmQuit()
{
    const bool benchmark = m_benchmark && m_benchmark->isRunning();
    const bool game = m_gm->gameInProgress();
    const bool unsaved = m_gm->hasUnsavedChanges();
    if (!benchmark && !game && !unsaved)
        return true;
    QString text;
    if (game)
        text += tr("<p>A game is running. If you quit now, it is ended (save it first with File > Save game "
                   "as PGN if you want to keep it).</p>");
    else if (unsaved)
        text += tr("<p>Your game may contain unsaved data: moves, variations or comments that are not "
                   "saved in a PGN file yet. After quitting they cannot be saved any more.</p>");
    if (benchmark)
        text += tr("<p>The engine benchmark is still running (game %1 of %2). It is <b>cancelled</b> now; "
                   "the results are lost unless you save the games in the results window first.</p>")
                    .arg(m_benchmark->currentIndex() + 1)
                    .arg(m_benchmark->totalGames());
    text += tr("<p>Quit mbChess anyway?</p>");
    QMessageBox box(QMessageBox::Question, tr("Quit mbChess"), text, QMessageBox::NoButton, this);
    QPushButton *save = unsaved ? box.addButton(tr("&Save game..."), QMessageBox::ActionRole) : nullptr;
    QPushButton *quit = box.addButton(tr("&Quit"), QMessageBox::AcceptRole);
    QPushButton *stay = box.addButton(tr("&Cancel"), QMessageBox::RejectRole);
    box.setDefaultButton(save ? save : stay);
    box.setEscapeButton(stay);
    box.exec();
    if (save && box.clickedButton() == save) {
        savePgn();
        if (m_gm->hasUnsavedChanges())
            return false; // not saved (dialog cancelled or error): stay
        return !benchmark || confirmQuit(); // a running benchmark still asks
    }
    return box.clickedButton() == quit;
}

// The device stays awake while a game is played (engine, clock or network) or a benchmark /
// tournament runs, if the option in the View menu is on.
void MainWindow::updateKeepAwake()
{
    if (!m_keepAwakeAction)
        return;
    const bool playing = m_gm->isPlayingMode() && !m_gm->isGameOver() && !m_gm->isWaitingForGame();
    const bool benchmark = m_benchmark && m_benchmark->isRunning();
    keepawake::set(m_keepAwakeAction->isChecked() && (playing || benchmark), tr("mbChess is playing a game"));
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    keepawake::set(false, QString());
    if (!confirmQuit()) {
        event->ignore();
        return;
    }
    saveWindowState();
    m_ratedSerial = -1; // an unfinished rated game counts as lost at the next rated game
    m_online->shutdown(); // an online game is resigned, the connection closed
    club::ClubSync::instance()->shutdown(); // the last changes into the club data
    m_gm->stopPlaying();
    if (m_benchmark && m_benchmark->isRunning())
        m_benchmark->cancel();
    if (m_benchmarkWindow)
        m_benchmarkWindow->close();
#ifdef Q_OS_WIN
    htmlhelp::closeAll();
#endif
    QMainWindow::closeEvent(event);
#ifdef Q_OS_ANDROID
    qWarning("mbChess: main window closed, quitting");
    QTimer::singleShot(0, qApp, &QCoreApplication::quit);
#endif
}

// ---------------------------------------------------------------------------
// UI

void MainWindow::createUi()
{
    // Android: Qt's native menu bar has no place on screens without a menu key
    if (mobile::isMobile())
        menuBar()->setNativeMenuBar(false);
    m_fileMenu = menuBar()->addMenu(QString());
    m_playersAction = m_fileMenu->addAction(QString(), this, [this] { showPlayerCard(); });
    m_playersAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_P));
    m_rankingAction = m_fileMenu->addAction(QString(), this, &MainWindow::showRanking);
    m_rankingAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_L));
    m_clubAction = m_fileMenu->addAction(QString(), this, &MainWindow::showClubDialog);
    m_fileMenu->addSeparator();
    m_openAction = m_fileMenu->addAction(QString(), this, &MainWindow::openPgn);
    m_openAction->setShortcut(QKeySequence::Open);
    m_saveAction = m_fileMenu->addAction(QString(), this, &MainWindow::savePgn);
    m_saveAction->setShortcut(QKeySequence::Save);
    m_chessBaseMenu = m_fileMenu->addMenu(QString());
    m_convertCtgAction = m_chessBaseMenu->addAction(QString(), this, [this] { chessbaseimport::convertBook(this); });
    m_convertCbhAction = m_chessBaseMenu->addAction(QString(), this, [this] {
        const QString pgn = chessbaseimport::convertDatabase(this);
        if (!pgn.isEmpty() && QMessageBox::question(this, tr("Open game"), tr("Open the converted games now?"))
                                  == QMessageBox::Yes && confirmEndGame(tr("Open game"), tr("Opening another game ends this game.")))
            openPgnFile(pgn);
    });
    m_databaseMenu = m_fileMenu->addMenu(QString());
    m_fileMenu->addSeparator();
    m_prevGameAction = m_fileMenu->addAction(QString(), this, [this] { stepDatabaseGame(-1); });
    m_prevGameAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_PageUp));
    m_prevGameAction->setEnabled(false);
    m_nextGameAction = m_fileMenu->addAction(QString(), this, [this] { stepDatabaseGame(1); });
    m_nextGameAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_PageDown));
    m_nextGameAction->setEnabled(false);
    m_fileMenu->addSeparator();
    m_setFenAction = m_fileMenu->addAction(QString(), this, &MainWindow::setFenDialog);
    m_copyFenAction = m_fileMenu->addAction(QString(), this, &MainWindow::copyFen);
    m_exportMenu = m_fileMenu->addMenu(QString());
    m_copyDiagramAction = m_exportMenu->addAction(QString(), this, &MainWindow::copyDiagram);
    m_copyDiagramAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_C));
    m_saveDiagramAction = m_exportMenu->addAction(QString(), this, &MainWindow::saveDiagram);
    m_exportMenu->addSeparator();
    m_exportPdfAction = m_exportMenu->addAction(QString(), this, &MainWindow::exportPdf);
    m_fileMenu->addSeparator();
    m_benchmarkMenu = m_fileMenu->addMenu(QString());
    m_benchmarkStartAction = m_benchmarkMenu->addAction(QString(), this, &MainWindow::startBenchmark);
    m_benchmarkCancelAction = m_benchmarkMenu->addAction(QString(), this, &MainWindow::cancelBenchmark);
    m_benchmarkFollowAction = m_benchmarkMenu->addAction(QString());
    m_benchmarkFollowAction->setCheckable(true);
    m_benchmarkFollowAction->setChecked(QSettings().value(QStringLiteral("benchmark/follow"), true).toBool());
    connect(m_benchmarkFollowAction, &QAction::toggled, this, &MainWindow::setFollowBenchmark);
    m_benchmarkMenu->addSeparator();
    m_benchmarkResultsAction = m_benchmarkMenu->addAction(QString(), this, &MainWindow::showBenchmarkResults);
    m_fileMenu->addSeparator();
    m_quitAction = m_fileMenu->addAction(QString(), this, &QWidget::close);
    m_quitAction->setShortcut(QKeySequence::Quit);

    // Play: new game, quick starts against opponents of fixed strength or style
    m_playMenu = menuBar()->addMenu(QString());
    m_newGameAction = m_playMenu->addAction(QString(), this, [this] { newGameDialog(); });
    m_newGameAction->setShortcut(QKeySequence::New);
    m_playMenu->addSeparator();
    m_beginnerMenu = m_playMenu->addMenu(QString());
    m_computerMenu = m_playMenu->addMenu(QString());
    m_characterMenu = m_playMenu->addMenu(QString());
    const QList<QPair<QMenu *, opponents::Group>> opponentMenus = {
        { m_beginnerMenu, opponents::Group::Beginner },
        { m_computerMenu, opponents::Group::Computer },
        { m_characterMenu, opponents::Group::Character },
    };
    for (const auto &entry : opponentMenus) {
        QMenu *menu = entry.first;
        const int group = int(entry.second);
        menu->setToolTipsVisible(true);
        connect(menu, &QMenu::aboutToShow, this, [this, menu, group] { fillOpponentMenu(menu, group); });
        fillOpponentMenu(menu, group);
    }
    // Blitz: a game with a short clock at once, against the computer or two players
    m_blitzMenu = m_playMenu->addMenu(QString());
    connect(m_blitzMenu, &QMenu::aboutToShow, this, &MainWindow::fillBlitzMenu);
    fillBlitzMenu();
    m_playMenu->addSeparator();
    m_engineVsEngineAction = m_playMenu->addAction(QString(), this, [this] { newGameDialog(true); });
    m_tournamentAction = m_playMenu->addAction(QString(), this, &MainWindow::startTournament);
    m_chess960Action = m_playMenu->addAction(QString(), this, [this] { newGameDialog(false, false, true); });

    // Tutor: an engine of its own looks at the player's moves in games against the computer
    m_tutor = new Tutor(this);
    connect(m_tutor, &Tutor::verdictReady, this, &MainWindow::onTutorVerdict);
    connect(m_tutor, &Tutor::errorOccurred, this, [this](const QString &message) {
        showStatus(tr("Tutor: %1").arg(message), 8000);
    });
    m_playMenu->addSeparator();
    m_tutorGameAction = m_playMenu->addAction(QString(), this, [this] {
        m_tutorAction->setChecked(true);
        newGameDialog(false, true);
    });
    m_tutorAction = m_playMenu->addAction(QString());
    m_tutorAction->setCheckable(true);
    m_tutorAction->setChecked(Tutor::isEnabled());
    connect(m_tutorAction, &QAction::toggled, this, [this](bool on) {
        Tutor::setEnabled(on);
        updateView();
    });
    m_tutorLevelMenu = m_playMenu->addMenu(QString());
    auto *levelGroup = new QActionGroup(this);
    for (int s = Tutor::Inaccuracy; s <= Tutor::Blunder; ++s) {
        QAction *a = m_tutorLevelMenu->addAction(QString());
        a->setCheckable(true);
        a->setChecked(Tutor::level() == s);
        a->setData(s);
        levelGroup->addAction(a);
        connect(a, &QAction::triggered, this, [s] { Tutor::setLevel(Tutor::Severity(s)); });
        m_tutorLevelActions << a;
    }

    // Rated game: against an engine at the player's own mbChess rating
    m_playMenu->addSeparator();
    m_ratedGameAction = m_playMenu->addAction(QString(), this, &MainWindow::startRatedGame);
    // Games between the players of the player management
    m_challengeAction = m_playMenu->addAction(QString(), this, &MainWindow::challengePlayer);
    m_eventsAction = m_playMenu->addAction(QString(), this, [this] { showEvents(); });
    m_rankingPlayAction = m_playMenu->addAction(QString(), this, &MainWindow::showRanking);
    connect(players::notifier(), &players::Notifier::activeChanged, this, &MainWindow::onActivePlayerChanged);

    // Training: puzzles and endgames on the main board, and the mate search
    m_trainer = new Trainer(m_gm, m_languages, this);
    m_trainingMenu = menuBar()->addMenu(QString());
    m_schoolAction = m_trainingMenu->addAction(QString(), this, [this] {
        ChessSchoolDialog dialog(enginemanager::entry(analysisEnginePath()), m_board->boardTheme(),
                                 m_board->pieceSet(), m_languages->pieceLetters(), this);
        dialog.exec();
    });
    m_schoolAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S));
    m_trainingMenu->addSeparator();
    m_mateMenu = m_trainingMenu->addMenu(QString());
    connect(m_mateMenu, &QMenu::aboutToShow, this, &MainWindow::fillMateMenu);
    m_tacticsMenu = m_trainingMenu->addMenu(QString());
    m_tacticsMenu->setToolTipsVisible(true);
    connect(m_tacticsMenu, &QMenu::aboutToShow, this, &MainWindow::fillTacticsMenu);
    m_openingMenu = m_trainingMenu->addMenu(QString());
    m_openingMenu->setToolTipsVisible(true);
    connect(m_openingMenu, &QMenu::aboutToShow, this, &MainWindow::fillOpeningMenu);
    m_masterGamesAction = m_trainingMenu->addAction(QString(), this, [this] {
        MasterGamesDialog dialog(enginemanager::entry(analysisEnginePath()), m_board->boardTheme(),
                                 m_board->pieceSet(), m_languages->pieceLetters(), this);
        dialog.exec();
    });
    m_resistanceMenu = m_trainingMenu->addMenu(QString());
    connect(m_resistanceMenu, &QMenu::aboutToShow, this, &MainWindow::fillResistanceMenu);
    m_endgameMenu = m_trainingMenu->addMenu(QString());
    connect(m_endgameMenu, &QMenu::aboutToShow, this, [this] {
        m_endgameMenu->clear();
        for (int t = 0; t < Trainer::EndgameCount; ++t) {
            if (t == Trainer::PawnWin)
                m_endgameMenu->addSeparator();
            m_endgameMenu->addAction(Trainer::endgameName(t), this, [this, t] { startEndgameTraining(t); });
        }
    });
    m_boardTrainingMenu = m_trainingMenu->addMenu(QString());
    connect(m_boardTrainingMenu, &QMenu::aboutToShow, this, &MainWindow::fillBoardTrainingMenu);
    m_notationMenu = m_trainingMenu->addMenu(QString());
    connect(m_notationMenu, &QMenu::aboutToShow, this, &MainWindow::fillNotationMenu);
    m_trainingMenu->addSeparator();

    // Online: games over the network (FICS, Lichess, another mbChess)
    m_online = new OnlineController(m_gm, this);
    menuBar()->addMenu(m_online->createMenu(this));

    m_gameMenu = menuBar()->addMenu(QString());
    m_takeBackAction = m_gameMenu->addAction(QString(), m_gm, &GameManager::takeBack);
    m_takeBackAction->setShortcut(QKeySequence::Undo);
    m_moveNowAction = m_gameMenu->addAction(QString(), m_gm, &GameManager::moveNow);
    m_moveNowAction->setShortcut(QKeySequence(Qt::Key_Space));
    m_gameMenu->addSeparator();
    m_resignAction = m_gameMenu->addAction(QString(), this, [this] {
        if (m_online->inGame())
            m_online->resign(); // the server decides
        else
            m_gm->resign();
    });
    m_gameMenu->addSeparator();
    m_startAction = m_gameMenu->addAction(QString(), this, &MainWindow::goToStart);
    m_startAction->setShortcut(QKeySequence(Qt::Key_Home));
    m_backAction = m_gameMenu->addAction(QString(), this, &MainWindow::goBack);
    m_backAction->setShortcut(QKeySequence(Qt::Key_Left));
    m_forwardAction = m_gameMenu->addAction(QString(), this, &MainWindow::goForward);
    m_forwardAction->setShortcut(QKeySequence(Qt::Key_Right));
    m_endAction = m_gameMenu->addAction(QString(), this, &MainWindow::goToEnd);
    m_endAction->setShortcut(QKeySequence(Qt::Key_End));
    m_gameMenu->addSeparator();
    m_setupPositionAction = m_gameMenu->addAction(QString(), this, &MainWindow::setupPosition);
    m_setupPositionAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_E));

    m_engineMenu = menuBar()->addMenu(QString());
    m_analysis = new EngineAnalysis(this);
    connect(m_analysis, &EngineAnalysis::updated, this, &MainWindow::onAnalysisUpdated);
    connect(m_analysis, &EngineAnalysis::errorOccurred, this, [this](const QString &message) {
        m_analysisAction->setChecked(false);
        QMessageBox::warning(this, tr("Engine analysis"), message);
    });
    m_analysisAction = m_engineMenu->addAction(QString());
    m_analysisAction->setCheckable(true);
    m_analysisAction->setShortcut(QKeySequence(Qt::ALT | Qt::Key_F2));
    m_analysisAction->setIconVisibleInMenu(false); // the check mark shows the state
    connect(m_analysisAction, &QAction::toggled, this, &MainWindow::setAnalysis);
    m_analysisEngineMenu = m_engineMenu->addMenu(QString());
    m_analysisEngineGroup = new QActionGroup(this);
    connect(m_analysisEngineMenu, &QMenu::aboutToShow, this, &MainWindow::fillAnalysisEngineMenu);
    m_gameAnalysisAction = m_engineMenu->addAction(QString(), this, &MainWindow::analyseGame);
    m_gameAnalysisAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_A));
    m_replayVariationAction = m_engineMenu->addAction(QString(), this,
                                                      [this] { replayOnSeparateBoard(m_game.currentNode()); });
    m_replayVariationAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_R));
    m_analysisLinesMenu = m_engineMenu->addMenu(QString());
    m_analysisLinesGroup = new QActionGroup(this);
    {
        const int lines = qBound(1, QSettings().value(QStringLiteral("analysis/lines"), 3).toInt(), 5);
        m_analysis->setMultiPv(lines);
        for (int n = 1; n <= 5; ++n) {
            QAction *a = m_analysisLinesMenu->addAction(QString::number(n));
            a->setCheckable(true);
            a->setChecked(n == lines);
            a->setData(n);
            m_analysisLinesGroup->addAction(a);
            connect(a, &QAction::triggered, this, [this, n] {
                QSettings().setValue(QStringLiteral("analysis/lines"), n);
                m_analysis->setMultiPv(n);
            });
        }
    }
    // the mate search is in the menu Training (since 0.1.16)
    m_mateSearchAction = m_trainingMenu->addAction(QString(), this, &MainWindow::mateSearch);
    m_mateSearchAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_M));
    m_engineMenu->addSeparator();
    m_manageEnginesAction = m_engineMenu->addAction(QString(), this, &MainWindow::manageEngines);
    m_tablebaseAction = m_engineMenu->addAction(QString(), this, &MainWindow::tablebaseDialog);

    m_boardMenu = menuBar()->addMenu(QString());
    m_flipAction = m_boardMenu->addAction(QString(), this, &MainWindow::flipBoard);
    m_flipAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
    m_coordinatesAction = m_boardMenu->addAction(QString());
    m_coordinatesAction->setCheckable(true);
    m_coordinatesAction->setChecked(QSettings().value(QStringLiteral("board/coordinates"), true).toBool());
    connect(m_coordinatesAction, &QAction::toggled, this,
            [](bool on) { QSettings().setValue(QStringLiteral("board/coordinates"), on); });
    m_blindAction = m_boardMenu->addAction(QString());
    m_blindAction->setCheckable(true);   // not saved: each start shows the pieces again
    m_blindAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_B));
    connect(m_blindAction, &QAction::toggled, this, &MainWindow::setBlind);
    m_boardMenu->addSeparator();
    m_boardThemeMenu = m_boardMenu->addMenu(QString());
    m_pieceSetMenu = m_boardMenu->addMenu(QString());
    m_boardMenu->addSeparator();
    m_effectsAction = m_boardMenu->addAction(QString());
    m_speechAction = m_boardMenu->addAction(QString());
    m_voiceMenu = m_boardMenu->addMenu(QString());
    m_boardMenu->addSeparator();
    m_dgtAction = m_boardMenu->addAction(QString());
    m_dgtAction->setCheckable(true);
    m_dgtAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_D));
    m_dgtAction->setIconVisibleInMenu(false); // the check mark shows the state
    connect(m_dgtAction, &QAction::triggered, this, &MainWindow::setDgt);
    m_dgtTakeAction = m_boardMenu->addAction(QString(), this, &MainWindow::dgtTakePosition);
    m_dgtSettingsAction = m_boardMenu->addAction(QString(), this, &MainWindow::dgtDialog);

    m_viewMenu = menuBar()->addMenu(QString());   // filled below, once the docks exist

    m_languageMenu = menuBar()->addMenu(QString());
    m_languageGroup = new QActionGroup(this);
    // Language names are shown in their own language and are not translated.
    m_germanAction = m_languageMenu->addAction(QStringLiteral("Deutsch"));
    m_englishAction = m_languageMenu->addAction(QStringLiteral("English"));
    for (QAction *a : { m_germanAction, m_englishAction }) {
        a->setCheckable(true);
        m_languageGroup->addAction(a);
    }
    connect(m_germanAction, &QAction::triggered, this, [this] { m_languages->setLanguage(QStringLiteral("de")); });
    connect(m_englishAction, &QAction::triggered, this, [this] { m_languages->setLanguage(QStringLiteral("en")); });

    m_helpMenu = menuBar()->addMenu(QString());
    m_manualAction = m_helpMenu->addAction(QString(), this, &MainWindow::showManual);
    m_manualAction->setShortcut(QKeySequence::HelpContents); // F1
    m_schoolBookAction = m_helpMenu->addAction(QString(), this, &MainWindow::showSchoolBook);
    m_helpMenu->addSeparator();
    m_updateAction = m_helpMenu->addAction(QString(), this, [this] { updatecheck::checkNow(this); });
    m_updateAutoAction = m_helpMenu->addAction(QString());
    m_updateAutoAction->setCheckable(true);
    m_updateAutoAction->setChecked(updatecheck::checkAtStartup());
    m_updateAutoAction->setVisible(updatecheck::isAvailable());
    connect(m_updateAutoAction, &QAction::toggled, this, [](bool on) { updatecheck::setCheckAtStartup(on); });
    // a few seconds after the start, without holding anything up
    QTimer::singleShot(5000, this, [this] { updatecheck::checkQuietly(this); });
    m_helpMenu->addSeparator();
    m_aboutAction = m_helpMenu->addAction(QString(), this, &MainWindow::showAbout);
    m_aboutQtAction = m_helpMenu->addAction(QString(), qApp, &QApplication::aboutQt);

    // --- Central widget: the board with status and FEN below ---
    auto *central = new QWidget(this);
    auto *centralLayout = new QVBoxLayout(central);
    m_board = new BoardWidget(central);
    connect(m_board, &BoardWidget::moveMade, this, &MainWindow::onBoardMove);
    connect(m_board, &BoardWidget::annotationDrawn, this, &MainWindow::onAnnotationDrawn);
    connect(m_coordinatesAction, &QAction::toggled, m_board, &BoardWidget::setShowCoordinates);
    m_board->setShowCoordinates(m_coordinatesAction->isChecked());
    createThemeMenus();
    // status bar (desktop): "Status: ... | Opening: ... | Chessbook: ... | Benchmark ... | DGT: ..."
    m_statusField = new StatusField(this);
    m_statusField->setDivider(false);
    // desktop: the opening sits right after the status, with its own dividing line, and
    // shares the free room with it (2:3), so long opening names fit; mobile keeps the old layout
    const bool openingBesideStatus = !mobile::isMobile();
    statusBar()->addWidget(m_statusField, openingBesideStatus ? 2 : 1);
    m_statusTimer = new QTimer(this);
    m_statusTimer->setSingleShot(true);
    connect(m_statusTimer, &QTimer::timeout, this, [this] { showStatus(QString()); });
    m_chessbookLabel = new StatusField(this);
    m_chessbookLabel->hide();
    statusBar()->addPermanentWidget(m_chessbookLabel);
    m_openingLabel = new StatusField(this);
    if (openingBesideStatus) {
        statusBar()->insertWidget(1, m_openingLabel, 3);
    } else {
        m_openingLabel->setMaximumTextWidth(420);
        statusBar()->addPermanentWidget(m_openingLabel);
    }

    // benchmark: "Benchmark: [A vs. B  3/56]" with a cancel button, only while it runs
    m_benchmark = new BenchmarkRunner(this);
    m_benchmarkStatus = new QWidget(this);
    auto *benchLayout = new QHBoxLayout(m_benchmarkStatus);
    benchLayout->setContentsMargins(0, 0, 0, 0);
    auto *benchDivider = new QFrame(m_benchmarkStatus);
    benchDivider->setFrameShape(QFrame::VLine);
    benchDivider->setFrameShadow(QFrame::Sunken);
    benchLayout->addWidget(benchDivider);
    m_benchmarkLabel = new QLabel(m_benchmarkStatus);
    m_benchmarkProgress = new QProgressBar(m_benchmarkStatus);
    m_benchmarkProgress->setMinimumWidth(440);
    m_benchmarkProgress->setTextVisible(true);
    m_benchmarkCancelButton = new QToolButton(m_benchmarkStatus);
    m_benchmarkCancelButton->setAutoRaise(true);
    m_benchmarkCancelButton->setIcon(style()->standardIcon(QStyle::SP_DialogCancelButton));
    connect(m_benchmarkCancelButton, &QToolButton::clicked, this, &MainWindow::cancelBenchmark);
    benchLayout->addWidget(m_benchmarkLabel);
    benchLayout->addWidget(m_benchmarkProgress);
    benchLayout->addWidget(m_benchmarkCancelButton);
    statusBar()->addPermanentWidget(m_benchmarkStatus);
    m_playerStatus = new StatusField(this);
    m_playerStatus->setMaximumTextWidth(220);
    m_playerStatus->setCursor(Qt::PointingHandCursor);
    m_playerStatus->installEventFilter(this);
    statusBar()->addPermanentWidget(m_playerStatus);
    m_clubStatus = new StatusField(this);
    m_clubStatus->setMaximumTextWidth(200);
    m_clubStatus->setCursor(Qt::PointingHandCursor);
    m_clubStatus->installEventFilter(this);
    m_clubStatus->hide();
    statusBar()->addPermanentWidget(m_clubStatus);
    m_dgtStatus = new StatusField(this);
    m_dgtStatus->setMaximumTextWidth(360);
    m_dgtStatus->hide();
    statusBar()->addPermanentWidget(m_dgtStatus);
    m_benchmarkStatus->hide();
    connect(m_benchmark, &BenchmarkRunner::gameStarted, this,
            [this](int index, int total, const QString &, const QString &) {
                m_benchmarkProgress->setRange(0, total);
                m_benchmarkProgress->setValue(index);
                updateBenchmarkStatus();
                m_benchmarkStatus->show();
                m_benchmarkTimer->start();
            });
    connect(m_benchmark, &BenchmarkRunner::positionChanged, this, &MainWindow::syncBenchmarkGame);
    connect(m_benchmark, &BenchmarkRunner::gameFinished, this, &MainWindow::benchmarkGameFinished);
    connect(m_benchmark, &BenchmarkRunner::searchInfo, this, [this](int side, const SearchInfo &info) {
        if (!m_watching || !m_benchmark->isInGame() || (!info.hasScore && info.pv.isEmpty()))
            return;
        const Game &g = m_benchmark->currentGame();
        Evaluation eval;
        m_gm->setEngineLine(m_gm->engineInfoText(g.nodePosition(g.mainLine().isEmpty() ? Game::RootNode : g.mainLine().last()),
                                      side == 0 ? White : Black, info, &eval));
        m_engineOutput->setText(m_gm->engineLine());
    });
    m_benchmarkTimer = new QTimer(this);
    m_benchmarkTimer->setInterval(15000);
    connect(m_benchmarkTimer, &QTimer::timeout, this, &MainWindow::updateBenchmarkStatus);
    connect(m_benchmark, &BenchmarkRunner::finished, this, [this](bool cancelled) {
        m_benchmarkTimer->stop();
        m_benchmarkStatus->hide();
        stopWatching();
        updateBenchmarkActions();
        // The results window opens only on request (File > Benchmarks > Show results).
        showStatus(cancelled ? tr("Benchmark cancelled.")
                                           : tr("Benchmark finished: the results are in File > Benchmarks > Show results."),
                                 15000);
        if (!cancelled) {
            QApplication::alert(this);
            if (m_benchmark->settings().showResultsAtEnd) // optional, only after a complete run
                showBenchmarkResults();
        }
    });
    m_status = new QLabel(central);
    m_status->setWordWrap(true);
    connect(m_status, &QLabel::linkActivated, this, [this](const QString &link) {
        if (link == QLatin1String("new"))
            newGameDialog();
    });
    m_fen = new QLabel(central);
    m_fen->setTextInteractionFlags(Qt::TextSelectableByMouse);
    centralLayout->addWidget(m_board, 1);
    centralLayout->addWidget(m_status);
    centralLayout->addWidget(m_fen);
    setCentralWidget(central);

    // --- Dock windows ---
    setDockOptions(QMainWindow::AnimatedDocks | QMainWindow::AllowNestedDocks | QMainWindow::AllowTabbedDocks);
    auto makeDock = [this](const char *objectName, QWidget *content) {
        auto *dock = new QDockWidget(this);
        dock->setObjectName(QLatin1String(objectName)); // needed for saveState()
        dock->setWidget(content);
        dock->setAllowedAreas(Qt::AllDockWidgetAreas);
        return dock;
    };

    m_clockWidget = new ClockWidget(m_gm->clock(), this);
    m_clockWidget->setCompact(true); // all platforms: the clocks as flat as possible, the panels get the rest
    m_clockDock = makeDock("clockDock", m_clockWidget);

    auto *enginePanel = new QWidget(this);
    auto *engineLayout = new QVBoxLayout(enginePanel);
    m_engineTitle = new QLabel(enginePanel);
    m_engineTitle->setWordWrap(true);
    QFont bold = m_engineTitle->font();
    bold.setBold(true);
    m_engineTitle->setFont(bold);
    m_engineOutput = new QLabel(enginePanel);
    m_engineOutput->setWordWrap(true);
    m_engineOutput->setMinimumHeight(m_engineOutput->fontMetrics().lineSpacing() * 3);
    m_engineOutput->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_engineOutput->setTextInteractionFlags(Qt::TextSelectableByMouse);
    engineLayout->addWidget(m_engineTitle);
    engineLayout->addWidget(m_engineOutput, 1);
    m_engineDock = makeDock("engineDock", enginePanel);

    auto *notationPanel = new QWidget(this);
    auto *notationLayout = new QVBoxLayout(notationPanel);
    m_notation = new NotationWidget(notationPanel);
    m_notation->setGame(&m_game);
    connect(m_notation, &NotationWidget::nodeClicked, this, &MainWindow::goToNode);
    connect(m_notation, &NotationWidget::promoteRequested, m_gm, &GameManager::promoteVariation);
    connect(m_notation, &NotationWidget::deleteRequested, m_gm, &GameManager::deleteVariation);
    connect(m_notation, &NotationWidget::commentRequested, this, &MainWindow::editComment);
    connect(m_notation, &NotationWidget::replayRequested, this, &MainWindow::replayOnSeparateBoard);
    m_input = new QLineEdit(notationPanel);
    m_moveButton = new QPushButton(notationPanel);
    m_input->installEventFilter(this);
    connect(m_input, &QLineEdit::returnPressed, this, &MainWindow::enterMove);
    connect(m_moveButton, &QPushButton::clicked, this, &MainWindow::enterMove);
    auto *inputRow = new QHBoxLayout;
    inputRow->addWidget(m_input, 1);
    inputRow->addWidget(m_moveButton);
    m_inputLabel = new QLabel(notationPanel);
    m_inputLabel->setWordWrap(true);
    notationLayout->addWidget(m_notation, 1);
    notationLayout->addLayout(inputRow);
    notationLayout->addWidget(m_inputLabel);
    m_notationDock = makeDock("notationDock", notationPanel);

    m_graph = new EvalGraphWidget(this);
    m_graph->setGame(&m_game);
    connect(m_graph, &EvalGraphWidget::nodeClicked, this, &MainWindow::goToNode);
    m_graphDock = makeDock("evalGraphDock", m_graph);

    m_gameList = new GameListWidget(this);
    connect(m_gameList, &GameListWidget::gamesLoaded, this, &MainWindow::databaseLoaded);
    connect(m_gameList, &GameListWidget::loadFailed, this, [this](const QString &error) {
        if (!error.isEmpty())
            QMessageBox::warning(this, tr("Open game"), tr("The file could not be opened:\n%1").arg(error));
        updateDatabaseActions();
    });
    connect(m_gameList, &GameListWidget::gameActivated, this, [this](int index) {
        if (m_benchmark->isRunning()) {
            showStatus(tr("Not possible while the benchmark runs."), 5000);
            return;
        }
        if (confirmEndGame(tr("Open game"), tr("Opening another game ends this game.")))
            loadDatabaseGame(index);
    });
    m_gameListDock = makeDock("gameListDock", m_gameList);
    m_dbEditor = new DatabaseEditor(m_gameList, this, [this]() -> const Game & { return m_game; });
    m_dbEditor->fillMenu(m_databaseMenu);
    connect(m_dbEditor, &DatabaseEditor::statusMessage, this, [this](const QString &text, int ms) { showStatus(text, ms); });
    connect(m_gameList, &GameListWidget::reloaded, this, &MainWindow::updateDatabaseActions);

    // Opening tree: moves of the user's databases in the position on the board
    m_explorer = new OpeningExplorer(this);
    connect(m_explorer, &OpeningExplorer::moveChosen, this, &MainWindow::onBoardMove);
    m_explorerDock = makeDock("explorerDock", m_explorer);
    connect(m_explorerDock->toggleViewAction(), &QAction::triggered, this, [this](bool on) {
        if (on)
            m_explorerDock->raise(); // in front of the engine panel it shares the place with
    });
    connect(m_explorerDock, &QDockWidget::visibilityChanged, this, [this](bool visible) {
        if (visible)
            m_explorer->setPosition(m_game.position(), m_languages->pieceLetters());
    });

    m_trainingPanel = new TrainingPanel(m_trainer, this);
    m_trainingDock = makeDock("trainingDock", m_trainingPanel);
    m_explainer = new OpeningExplainer(this);
    m_explainDock = makeDock("explainDock", m_explainer);
    connect(m_explainer, &OpeningExplainer::backRequested, this, &MainWindow::goBack);
    connect(m_explainer, &OpeningExplainer::forwardRequested, this, &MainWindow::goForward);
    connect(m_explainer, &OpeningExplainer::practiseRequested, this, [this] {
        const QString source = m_explainSource;
        const Color color = m_explainColor;
        m_explainDock->hide();
        showStatus(QString());
        startOpeningTraining(source, color);
    });
    connect(m_trainer, &Trainer::changed, m_trainingPanel, &TrainingPanel::refresh);
    connect(m_trainer, &Trainer::finished, this, [this](bool solved) {
        showStatus(m_trainer->message(), 8000);
        if (!solved)
            m_sound->announce(QStringLiteral("draw")); // nothing gained
    });
    connect(m_trainingPanel, &TrainingPanel::hintRequested, this,
            [this] { m_trainingPanel->showHelp(m_trainer->hint()); });
    connect(m_trainingPanel, &TrainingPanel::solutionRequested, this,
            [this] { m_trainingPanel->showHelp(m_trainer->solution()); });
    connect(m_trainingPanel, &TrainingPanel::againRequested, this, &MainWindow::trainingAgain);
    connect(m_trainingPanel, &TrainingPanel::nextRequested, this, &MainWindow::trainingNext);
    connect(m_trainingPanel, &TrainingPanel::stopRequested, this, &MainWindow::trainingStop);
    connect(m_trainingPanel, &TrainingPanel::showOpeningRequested, this,
            [this] { showOpening(m_trainer->openingSource(), m_trainer->openingColor()); });

    m_onlineDock = makeDock("onlineDock", m_online->panel());
    m_online->confirmEndGame = [this](const QString &title, const QString &what) { return confirmEndGame(title, what); };
    m_online->startGame = [this](const GameSettings &s, const Position &start) { startGame(s, start); };
    m_online->showStatus = [this](const QString &text, int ms) { showStatus(text, ms); };
    m_online->showPanel = [this] {
        m_onlineDock->show();
        m_onlineDock->raise();
    };
    m_cameraDock = makeDock("cameraDock", m_online->cameraPanel());
    m_online->showCamera = [this] {
        if (m_cameraDock->isFloating() && !m_cameraDock->isVisible()) {
            // the first time: a small window at the top right of the board
            const QRect r = geometry();
            m_cameraDock->resize(400, 420);
            m_cameraDock->move(r.right() - 420 - 440, r.top() + 80);
        }
        m_cameraDock->show();
        m_cameraDock->raise();
    };

    // Default layout: clock, engine and notation right of the board; below board and
    // right column a strip across the whole width (evaluation graph, later more).
    // The separators between them are splitters: dragging the vertical one scales the board.
    setCorner(Qt::BottomLeftCorner, Qt::BottomDockWidgetArea);
    setCorner(Qt::BottomRightCorner, Qt::BottomDockWidgetArea);
    addDockWidget(Qt::RightDockWidgetArea, m_clockDock);
    splitDockWidget(m_clockDock, m_engineDock, Qt::Vertical);
    splitDockWidget(m_engineDock, m_notationDock, Qt::Vertical);
    addDockWidget(Qt::BottomDockWidgetArea, m_graphDock);
    resizeDocks({ m_graphDock }, { 140 }, Qt::Vertical);
    // The game list shares the bottom strip with the graph (tabs); shown when a file
    // with several games is opened.
    tabifyDockWidget(m_graphDock, m_gameListDock);
    m_gameListDock->hide();
    // The training panel shares the place of the engine panel; shown with a task.
    tabifyDockWidget(m_engineDock, m_trainingDock);
    m_trainingDock->hide();
    tabifyDockWidget(m_engineDock, m_explainDock);
    m_explainDock->hide();
    // The online panel too; shown when connecting.
    tabifyDockWidget(m_engineDock, m_onlineDock);
    m_onlineDock->hide();
    tabifyDockWidget(m_engineDock, m_explorerDock);
    m_explorerDock->hide();
    // The camera window (games against another mbChess) floats over the window by default.
    addDockWidget(Qt::RightDockWidgetArea, m_cameraDock);
    m_cameraDock->setFloating(true);
    m_cameraDock->hide();
    resizeDocks({ m_notationDock }, { 420 }, Qt::Horizontal);
    applySeparatorStyle(this);

    m_saveStateTimer = new QTimer(this);
    m_saveStateTimer->setSingleShot(true);
    m_saveStateTimer->setInterval(1000);
    connect(m_saveStateTimer, &QTimer::timeout, this, &MainWindow::saveWindowState);
    for (QDockWidget *dock : { m_clockDock, m_engineDock, m_notationDock, m_graphDock, m_gameListDock, m_trainingDock, m_explainDock, m_onlineDock, m_explorerDock, m_cameraDock }) {
        connect(dock, &QDockWidget::dockLocationChanged, m_saveStateTimer, qOverload<>(&QTimer::start));
        connect(dock, &QDockWidget::visibilityChanged, m_saveStateTimer, qOverload<>(&QTimer::start));
        connect(dock, &QDockWidget::topLevelChanged, m_saveStateTimer, qOverload<>(&QTimer::start));
    }
    createToolBar();

    m_viewMenu->addAction(m_toolBar->toggleViewAction());
    for (QDockWidget *dock : { m_clockDock, m_engineDock, m_notationDock, m_graphDock, m_gameListDock, m_trainingDock, m_explainDock, m_onlineDock, m_explorerDock, m_cameraDock })
        m_viewMenu->addAction(dock->toggleViewAction());
    m_viewMenu->addSeparator();
    // keep the device awake while mbChess plays (else a tablet sleeps in the middle of a game)
    m_keepAwakeAction = m_viewMenu->addAction(QString());
    m_keepAwakeAction->setCheckable(true);
    m_keepAwakeAction->setChecked(keepawake::enabled());
    connect(m_keepAwakeAction, &QAction::toggled, this, [this](bool on) {
        keepawake::setEnabled(on);
        updateKeepAwake();
    });
    m_keepAwakeTimer = new QTimer(this);
    m_keepAwakeTimer->setInterval(3000);
    connect(m_keepAwakeTimer, &QTimer::timeout, this, &MainWindow::updateKeepAwake);
    m_keepAwakeTimer->start();
    m_viewMenu->addSeparator();
    m_guiThemeMenu = m_viewMenu->addMenu(QString());
    m_guiThemeGroup = new QActionGroup(this);
    for (const QString &id : guitheme::ids()) {
        QAction *a = m_guiThemeMenu->addAction(QString());
        a->setData(id);
        a->setCheckable(true);
        a->setChecked(id == guitheme::current());
        m_guiThemeGroup->addAction(a);
        if (id == guitheme::defaultId())
            m_guiThemeMenu->addSeparator();
        connect(a, &QAction::triggered, this, [this, id] {
            guitheme::apply(id);
            applySeparatorStyle(this);
            QSettings().setValue(QStringLiteral("ui/guiTheme"), id);
            updateToolBarIcons();
        });
    }
    m_resetLayoutAction = m_viewMenu->addAction(QString(), this, [this] {
        m_toolBar->show();
        if (mobile::isMobile()) {
            applyMobileLayout();
            return;
        }
        for (QDockWidget *dock : { m_clockDock, m_engineDock, m_notationDock, m_graphDock, m_gameListDock, m_trainingDock, m_explainDock, m_explorerDock })
            dock->setFloating(false);
        restoreState(m_defaultLayout, kLayoutVersion);
    });
    m_viewMenu->addSeparator();
    m_splashAction = m_viewMenu->addAction(QString());
    m_splashAction->setCheckable(true);
    m_splashAction->setChecked(SplashScreen::enabled());
    connect(m_splashAction, &QAction::toggled, this, [](bool on) { SplashScreen::setEnabled(on); });
}

void MainWindow::restoreWindowState()
{
    m_defaultLayout = saveState(kLayoutVersion);
    if (mobile::isMobile()) {
        // full screen; the layout follows the orientation and is not stored
        applyMobileLayout();
        return;
    }
    QSettings s;
    const QByteArray geometry = s.value(QStringLiteral("window/geometry")).toByteArray();
    if (geometry.isEmpty() || !restoreGeometry(geometry))
        resize(1180, 800);
    restoreState(s.value(QStringLiteral("window/state")).toByteArray(), kLayoutVersion);
    m_windowRestored = true;
}

void MainWindow::saveWindowState()
{
    if (!m_windowRestored)
        return;
    QSettings s;
    s.setValue(QStringLiteral("window/geometry"), saveGeometry());
    s.setValue(QStringLiteral("window/state"), saveState(kLayoutVersion));
}

void MainWindow::moveEvent(QMoveEvent *event)
{
    QMainWindow::moveEvent(event);
    if (m_saveStateTimer)
        m_saveStateTimer->start(); // saved a second after the last change, not only at the end
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    if (mobile::isMobile()) {
        // turned (phone, tablet): board on top in portrait, docks at the side in landscape
        if (m_mobilePortrait != -1)
            QTimer::singleShot(0, this, &MainWindow::applyMobileLayout);
        return;
    }
    if (m_saveStateTimer)
        m_saveStateTimer->start();
}

void MainWindow::applyMobileLayout()
{
    const QList<QDockWidget *> docks = { m_clockDock, m_engineDock, m_notationDock, m_graphDock, m_gameListDock,
                                         m_trainingDock, m_explainDock, m_onlineDock, m_explorerDock };
    const bool portrait = height() > width();
    const bool first = m_mobilePortrait == -1;
    const bool turned = int(portrait) != m_mobilePortrait;
    m_mobilePortrait = portrait;
    if (first || turned) {
        QHash<QDockWidget *, bool> shown;
        for (QDockWidget *d : docks) {
            shown.insert(d, !d->isHidden());
            d->setFeatures(QDockWidget::DockWidgetClosable); // no dragging around with the finger
            d->setFloating(false);
            if (!d->titleBarWidget())
                d->setTitleBarWidget(new QWidget(d)); // the tabs name the panels, title bars cost room
            removeDockWidget(d);
        }
        setTabPosition(Qt::AllDockWidgetAreas, QTabWidget::North);
        if (portrait) {
            // board across the whole width, clock above, all panels as tabs below
            addDockWidget(Qt::TopDockWidgetArea, m_clockDock);
            addDockWidget(Qt::BottomDockWidgetArea, m_notationDock);
            for (QDockWidget *d : { m_engineDock, m_graphDock, m_gameListDock, m_trainingDock, m_explainDock,
                                    m_onlineDock, m_explorerDock })
                tabifyDockWidget(m_notationDock, d);
        } else {
            // tablet / phone turned: board on the left, a column on the right
            addDockWidget(Qt::RightDockWidgetArea, m_clockDock);
            if (mobile::isPhone()) {
                // a phone on its side has little height: clock, below it all panels as tabs
                splitDockWidget(m_clockDock, m_notationDock, Qt::Vertical);
                for (QDockWidget *d : { m_engineDock, m_graphDock, m_gameListDock, m_trainingDock,
                                        m_explainDock, m_onlineDock, m_explorerDock })
                    tabifyDockWidget(m_notationDock, d);
            } else {
                splitDockWidget(m_clockDock, m_engineDock, Qt::Vertical);
                splitDockWidget(m_engineDock, m_notationDock, Qt::Vertical);
                for (QDockWidget *d : { m_trainingDock, m_explainDock, m_onlineDock, m_explorerDock })
                    tabifyDockWidget(m_engineDock, d);
                for (QDockWidget *d : { m_graphDock, m_gameListDock })
                    tabifyDockWidget(m_notationDock, d);
            }
        }
        for (QDockWidget *d : docks)
            d->setVisible(shown.value(d));
        if (!m_notationDock->isHidden())
            m_notationDock->raise();
        if (m_fen)
            m_fen->setVisible(!mobile::isPhone()); // the FEN line costs a whole line on a phone
        if (m_inputLabel) // phone on its side: no room for the two lines of explanation
            m_inputLabel->setVisible(!(mobile::isPhone() && !portrait));
    }
    // the board gets a square, the panels the rest
    const int bars = (m_toolBar && m_toolBar->isVisible() ? m_toolBar->height() : 0)
        + (menuBar()->isVisible() ? menuBar()->height() : 0) + statusBar()->sizeHint().height();
    const int clock = m_clockDock->isHidden() ? 0 : m_clockDock->sizeHint().height();
    if (portrait) {
        const int rest = height() - bars - clock - width() - 8;
        resizeDocks({ m_notationDock }, { qMax(140, rest) }, Qt::Vertical);
    } else {
        const int board = height() - bars - 8;
        resizeDocks({ m_notationDock }, { qMax(260, width() - board - 8) }, Qt::Horizontal);
        // the column on the right: the clock only as high as its line, the panels below
        // get everything else (no dragging needed after turning the device)
        if (clock > 0) {
            const int column = height() - bars - 8;
            if (mobile::isPhone())
                resizeDocks({ m_clockDock, m_notationDock }, { clock, qMax(120, column - clock) }, Qt::Vertical);
            else
                resizeDocks({ m_clockDock, m_engineDock, m_notationDock },
                            { clock, qMax(80, (column - clock) / 3), qMax(160, (column - clock) * 2 / 3) },
                            Qt::Vertical);
        }
    }
    // While turning, the window keeps the minimum size of the old layout for a moment
    // (portrait needs more height than a phone on its side has) and then stays too large:
    // its lower part (input line, status bar) lay below the screen. Once the new layout
    // is in place, the window gets the screen again.
    // (At most twice per turn, so it can never fight with the system over the size.)
    if (first || turned)
        setProperty("mbcScreenFits", 0);
    QTimer::singleShot(0, this, [this] {
        const QScreen *sc = screen();
        const int tries = property("mbcScreenFits").toInt();
        if (!sc || !isVisible() || tries >= 2)
            return;
        const QRect avail = sc->availableGeometry();
        if (width() > avail.width() || height() > avail.height()) {
            setProperty("mbcScreenFits", tries + 1);
            setGeometry(avail);
        }
    });
}

void MainWindow::createToolBar()
{
    m_toolBar = addToolBar(QString());
    m_toolBar->setObjectName(QStringLiteral("mainToolBar"));
    m_toolBar->setIconSize(QSize(24, 24));
    m_toolBar->setMovable(true);
    if (mobile::isMobile()) {
        // big enough for a finger
        m_toolBar->setMovable(false);
        m_toolBar->setIconSize(mobile::isPhone() ? QSize(30, 30) : QSize(36, 36));
        if (mobile::isPhone()) {
            // the menu bar would need several lines: all menus behind one button
            m_mobileMenuButton = new QToolButton(m_toolBar);
            auto *menu = new QMenu(m_mobileMenuButton);
            for (QAction *a : menuBar()->actions())
                menu->addAction(a);
            m_mobileMenuButton->setMenu(menu);
            m_mobileMenuButton->setPopupMode(QToolButton::InstantPopup);
            m_mobileMenuButton->setIconSize(m_toolBar->iconSize());
            m_toolBar->addWidget(m_mobileMenuButton);
            menuBar()->hide();
        }
    }
    connect(m_toolBar, &QToolBar::visibilityChanged, m_saveStateTimer, qOverload<>(&QTimer::start));
    updateToolBarIcons();
    m_toolBar->addActions({ m_newGameAction, m_openAction, m_saveAction });
    m_toolBar->addSeparator();
    m_toolBar->addActions({ m_takeBackAction, m_moveNowAction, m_resignAction });
    m_toolBar->addSeparator();
    m_toolBar->addActions({ m_startAction, m_backAction, m_forwardAction, m_endAction });
    m_toolBar->addSeparator();
    m_toolBar->addActions({ m_flipAction, m_analysisAction, m_setupPositionAction, m_mateSearchAction });
    if (SoundPlayer::isAvailable())
        m_toolBar->addActions({ m_effectsAction, m_speechAction });
    m_toolBar->addAction(m_dgtAction);
}

void MainWindow::updateToolBarIcons()
{
    // light icons on dark window themes
    auto icon = [](const char *name) { return guitheme::toolbarIcon(QLatin1String(name)); };
    m_newGameAction->setIcon(icon("new"));
    m_openAction->setIcon(icon("open"));
    m_saveAction->setIcon(icon("save"));
    m_takeBackAction->setIcon(icon("takeback"));
    m_moveNowAction->setIcon(icon("movenow"));
    m_resignAction->setIcon(icon("resign"));
    m_startAction->setIcon(icon("first"));
    m_backAction->setIcon(icon("back"));
    m_forwardAction->setIcon(icon("forward"));
    m_endAction->setIcon(icon("last"));
    m_flipAction->setIcon(icon("flip"));
    m_analysisAction->setIcon(icon("analysis"));
    m_setupPositionAction->setIcon(icon("setup"));
    m_mateSearchAction->setIcon(icon("mate"));
    if (m_mobileMenuButton) {
        // three bars, in the text colour of the window theme
        QPixmap pm(64, 64);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(QApplication::palette().color(QPalette::ButtonText));
        for (int i = 0; i < 3; ++i)
            p.drawRoundedRect(QRectF(8, 13 + i * 16, 48, 7), 3, 3);
        p.end();
        m_mobileMenuButton->setIcon(QIcon(pm));
    }
    updateSoundIcons();
    updateDgtIcon();
}

void MainWindow::setBlind(bool on)
{
    // Blindfold chess: hide the pieces, announce the moves, type the own moves.
    m_board->setBlind(on);
    if (!on) {
        statusBar()->showMessage(tr("Blindfold chess off: the pieces are shown again."), 4000);
        return;
    }
    if (SoundPlayer::isAvailable() && !m_speechAction->isChecked())
        m_speechAction->setChecked(true);
    statusBar()->showMessage(SoundPlayer::isAvailable()
                                 ? tr("Blindfold chess: the pieces are hidden and moves are announced. "
                                      "Type your moves into the input field (e.g. Nf3).")
                                 : tr("Blindfold chess: the pieces are hidden. Type your moves into the "
                                      "input field (e.g. Nf3)."),
                             10000);
    if (m_input)
        m_input->setFocus();
}

void MainWindow::updateSoundIcons()
{
    auto icon = [](const char *name) { return guitheme::toolbarIcon(QLatin1String(name)); };
    const bool effects = m_effectsAction->isChecked();
    const bool speech = m_speechAction->isChecked();
    m_effectsAction->setIcon(icon(effects ? "sound" : "sound-off"));
    m_speechAction->setIcon(icon(speech ? "speech" : "speech-off"));
    // In the menu a check mark shows the state (an icon would hide it).
    m_effectsAction->setIconVisibleInMenu(false);
    m_speechAction->setIconVisibleInMenu(false);
    m_effectsAction->setToolTip(effects ? tr("Move sounds are on (click to switch off)")
                                        : tr("Move sounds are off (click to switch on)"));
    m_speechAction->setToolTip(speech ? tr("Moves are announced (click to switch off)")
                                      : tr("Moves are not announced (click to switch on)"));
}

void MainWindow::retranslateUi()
{
    setWindowTitle(tr("mbChess"));
    m_fileMenu->setTitle(tr("&File"));
    m_playMenu->setTitle(tr("&Play"));
    m_newGameAction->setText(tr("&New game..."));
    m_beginnerMenu->setTitle(tr("&Beginners"));
    m_computerMenu->setTitle(tr("Against the &computer"));
    m_characterMenu->setTitle(tr("Opponents with c&haracter"));
    m_blitzMenu->setTitle(tr("B&litz"));
    fillBlitzMenu();
    m_engineVsEngineAction->setText(tr("&Engine against engine..."));
    m_tournamentAction->setText(tr("Engine &tournament..."));
    m_chess960Action->setText(tr("Chess&960 (Fischer random)..."));
    m_gameAnalysisAction->setText(tr("Analyse &game..."));
    m_replayVariationAction->setText(tr("Replay alternative on a &separate board..."));
    m_replayVariationAction->setToolTip(tr("The variation at the current move (e.g. the better move of the game "
                                           "analysis) on a board of its own (Ctrl+Shift+R)"));
    m_tutorGameAction->setText(tr("Game with &tutor..."));
    m_tutorAction->setText(tr("T&utor helps"));
    m_ratedGameAction->setText(tr("&Rated game..."));
    m_challengeAction->setText(tr("C&hallenge a player..."));
    m_challengeAction->setToolTip(tr("A game, a rated game or a match between two players of this computer"));
    m_eventsAction->setText(tr("Matches and t&ournaments..."));
    m_playersAction->setText(tr("&Players and business card..."));
    m_rankingAction->setText(tr("&Ranking list of the players..."));
    m_rankingAction->setToolTip(tr("The players as a bar chart: mbChess rating, Elo/DWZ, points in club games and tournaments"));
    m_rankingPlayAction->setText(tr("Ran&king list of the players..."));
    m_rankingPlayAction->setToolTip(m_rankingAction->toolTip());
    m_playerStatus->setCaption(tr("Player"));
    m_playerStatus->setToolTip(tr("Click to change the player (File > Players and business card)"));
    m_clubAction->setText(tr("&Club server and sync..."));
    m_clubStatus->setCaption(tr("Club"));
    m_tutorAction->setToolTip(tr("In games against the computer the tutor looks at each of your moves and speaks up "
                                 "before a bad one is played"));
    m_tutorLevelMenu->setTitle(tr("Tutor speaks &up at"));
    m_tutorLevelActions.at(0)->setText(tr("&Inaccuracies"));
    m_tutorLevelActions.at(1)->setText(tr("&Mistakes"));
    m_tutorLevelActions.at(2)->setText(tr("&Blunders only"));
    for (QMenu *menu : { m_beginnerMenu, m_computerMenu, m_characterMenu })
        menu->clear(); // refilled in the new language when opened
    m_openAction->setText(tr("&Open game (PGN, ChessBase)..."));
    m_chessBaseMenu->setTitle(tr("C&hessBase"));
    m_databaseMenu->setTitle(tr("Data&base"));
    if (m_dbEditor)
        m_dbEditor->retranslate();
    m_convertCtgAction->setText(tr("Convert a ChessBase &book (.ctg) to PolyGlot..."));
    m_convertCbhAction->setText(tr("Convert a ChessBase &database (.cbh) to PGN..."));
    m_saveAction->setText(tr("&Save game as PGN..."));
    m_setFenAction->setText(tr("Set position from &FEN..."));
    m_copyFenAction->setText(tr("&Copy FEN"));
    m_exportMenu->setTitle(tr("&Diagram and PDF"));
    m_copyDiagramAction->setText(tr("&Copy diagram as picture"));
    m_saveDiagramAction->setText(tr("&Save diagram as picture..."));
    m_exportPdfAction->setText(tr("Export the game as &PDF..."));
    m_quitAction->setText(tr("&Quit"));
    m_benchmarkMenu->setTitle(tr("&Benchmarks"));
    m_benchmarkStartAction->setText(tr("&Engine benchmark..."));
    m_benchmarkCancelAction->setText(tr("&Cancel benchmark"));
    m_benchmarkResultsAction->setText(tr("Show &results"));
    m_benchmarkFollowAction->setText(tr("&Follow the games on the board"));
    m_benchmarkLabel->setText(tr("Benchmark:"));
    m_statusField->setCaption(tr("Status:"));
    if (m_statusMessage.isEmpty())
        m_statusField->setText(tr("Ready"));
    m_chessbookLabel->setCaption(tr("Chessbook:"));
    m_openingLabel->setCaption(tr("Opening:"));
    m_dgtStatus->setCaption(tr("DGT:"));
    if (mobile::isPhone()) { // narrow status bar: the values speak for themselves
        m_statusField->setCaption(QString());
        m_chessbookLabel->setCaption(QString());
        m_openingLabel->setCaption(QString());
        m_playerStatus->setCaption(QString());
        m_clubStatus->setCaption(QString());
    }
    m_benchmarkCancelButton->setToolTip(tr("Cancel the benchmark"));
    updateBenchmarkActions();
    m_gameMenu->setTitle(tr("&Game"));
    m_trainingMenu->setTitle(tr("&Training"));
    m_mateMenu->setTitle(tr("Find the &mate"));
    m_endgameMenu->setTitle(tr("&Endgames"));
    m_tacticsMenu->setTitle(tr("&Tactics"));
    m_openingMenu->setTitle(tr("&Openings"));
    m_masterGamesAction->setText(tr("Master &games..."));
    m_schoolAction->setText(tr("&Chess school..."));
    m_resistanceMenu->setTitle(tr("&Hold out"));
    m_boardTrainingMenu->setTitle(tr("&Board and memory"));
    m_notationMenu->setTitle(tr("Reading &notation"));
    m_trainingDock->setWindowTitle(tr("Training"));
    m_explainDock->setWindowTitle(tr("Explanation"));
    m_explainer->retranslate();
    m_trainingPanel->retranslate();
    m_onlineDock->setWindowTitle(tr("Online"));
    m_cameraDock->setWindowTitle(tr("Camera"));
    m_online->retranslate();
    fillMateMenu();
    m_engineMenu->setTitle(tr("&Engines"));
    m_manageEnginesAction->setText(tr("Manage e&ngines..."));
    m_tablebaseAction->setText(tr("&Endgame tablebases..."));
    m_analysisAction->setText(tr("Engine &analysis"));
    m_analysisAction->setToolTip(tr("Engine analysis: an engine searches the position on the board (Alt+F2)"));
    m_analysisEngineMenu->setTitle(tr("Analysis en&gine"));
    m_analysisLinesMenu->setTitle(tr("Analysis &lines"));
    m_mateSearchAction->setText(tr("Mate &search..."));
    m_mateSearchAction->setToolTip(tr("Mate search: an engine looks for a mate in the position on the board (Ctrl+M)"));
    m_setupPositionAction->setText(tr("Set &up position..."));
    m_setupPositionAction->setToolTip(tr("Set up a position with the board editor (Ctrl+E)"));
    m_takeBackAction->setText(tr("&Take back move"));
    m_moveNowAction->setText(tr("&Move now!"));
    m_resignAction->setText(tr("&Resign"));
    m_boardMenu->setTitle(tr("&Board"));
    m_flipAction->setText(tr("&Flip board"));
    m_coordinatesAction->setText(tr("Show &coordinates"));
    m_blindAction->setText(tr("&Blindfold chess (hide the pieces)"));
    m_blindAction->setToolTip(tr("The pieces are not shown. Enter your moves in the input field below the "
                                 "move list (e.g. Nf3 or g1f3) or click the squares; moves are announced."));
    retranslateThemeMenus();
    m_startAction->setText(tr("Go to the &start"));
    m_backAction->setText(tr("Move &back"));
    m_forwardAction->setText(tr("Move &forward"));
    m_endAction->setText(tr("Go to the &end"));
    m_viewMenu->setTitle(tr("&View"));
    m_clockDock->setWindowTitle(tr("Clock"));
    m_engineDock->setWindowTitle(tr("Engine"));
    m_notationDock->setWindowTitle(tr("Notation"));
    m_graphDock->setWindowTitle(tr("Evaluation"));
    m_gameListDock->setWindowTitle(tr("Games"));
    m_explorerDock->setWindowTitle(tr("Opening tree"));
    m_prevGameAction->setText(tr("P&revious game"));
    m_nextGameAction->setText(tr("Ne&xt game"));
    m_resetLayoutAction->setText(tr("&Reset window layout"));
    m_keepAwakeAction->setText(tr("&Keep the device awake during a game"));
    m_keepAwakeAction->setToolTip(tr("While mbChess plays (against the computer, over the network or a benchmark) "
                                     "the screen stays on and the computer does not go to sleep."));
    m_guiThemeMenu->setTitle(tr("Window &theme"));
    m_splashAction->setText(tr("Show the &start screen"));
    m_splashAction->setToolTip(tr("The start screen with the progress of loading, when mbChess starts"));
    for (QAction *a : m_guiThemeGroup->actions()) {
        const QString id = a->data().toString();
        a->setText(id == QLatin1String("dark") ? tr("Dark design") : tr("System"));
    }
    m_toolBar->setWindowTitle(tr("Toolbar"));
    if (m_mobileMenuButton)
        m_mobileMenuButton->setToolTip(tr("Menu"));
    m_languageMenu->setTitle(tr("&Language"));
    m_helpMenu->setTitle(tr("&Help"));
    m_aboutAction->setText(tr("&About mbChess"));
    m_manualAction->setText(tr("&Manual"));
    m_schoolBookAction->setText(tr("&Book \"Learn chess with mbChess\" (PDF)"));
    m_updateAction->setText(tr("Check for &updates..."));
    m_updateAutoAction->setText(tr("Check for updates at &start"));
    m_aboutQtAction->setText(tr("About &Qt"));
    m_input->setPlaceholderText(tr("e.g. e4, Nf3, O-O or g1f3"));
    if (mobile::isMobile()) // touch screen: no mouse
        m_inputLabel->setText(tr("Tap the piece, then the target square (or drag the piece with your finger), "
                                 "or type a move in algebraic or UCI notation."));
    else
        m_inputLabel->setText(tr("Move with the mouse (click the piece, then the target square, or drag it), "
                                 "or type a move in algebraic or UCI notation."));
    m_moveButton->setText(tr("&Move"));

    const bool german = m_languages->language() == QLatin1String("de");
    updateSpeechLanguage();
    m_germanAction->setChecked(german);
    m_englishAction->setChecked(!german);

    m_gm->updatePlayerNames();
    m_clockWidget->refresh();
    onActivePlayerChanged();
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    // While the move input is empty, the arrow keys, Home and End move through the game
    // instead of the (non-existent) text.
    if (watched == m_input && event->type() == QEvent::ShortcutOverride && m_input->text().isEmpty()) {
        const auto *k = static_cast<QKeyEvent *>(event);
        if (k->modifiers() == Qt::NoModifier
            && (k->key() == Qt::Key_Left || k->key() == Qt::Key_Right || k->key() == Qt::Key_Home
                || k->key() == Qt::Key_End)) {
            event->ignore();
            return true;
        }
    }
    if (watched == m_playerStatus && event->type() == QEvent::MouseButtonRelease) {
        showPlayerCard();
        return true;
    }
    if (watched == m_clubStatus && event->type() == QEvent::MouseButtonRelease) {
        showClubDialog();
        return true;
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange && m_fileMenu)
        retranslateUi();
    QMainWindow::changeEvent(event);
}

// ---------------------------------------------------------------------------
// Game flow

void MainWindow::fillOpponentMenu(QMenu *menu, int group)
{
    menu->clear();
    const QVector<opponents::Opponent> list = opponents::list(opponents::Group(group));
    const bool running = m_benchmark && m_benchmark->isRunning();
    for (int i = 0; i < list.size(); ++i) {
        const opponents::Opponent &o = list.at(i);
        //: menu Play > Beginners: "1  Novice (about 400 Elo)"
        QAction *a = menu->addAction(group == int(opponents::Group::Beginner)
                                         ? QStringLiteral("&%1  %2").arg(i + 1).arg(opponents::menuText(o))
                                         : opponents::menuText(o),
                                     this, [this, group, i] { startOpponent(group, i); });
        a->setToolTip(opponents::toolTip(o));
        a->setEnabled(!running && opponents::isAvailable(o));
    }
}

void MainWindow::startOpponent(int group, int index)
{
    const QVector<opponents::Opponent> list = opponents::list(opponents::Group(group));
    if (index < 0 || index >= list.size() || (m_benchmark && m_benchmark->isRunning()))
        return;
    const opponents::Opponent &o = list.at(index);
    if (!opponents::isAvailable(o)) {
        QMessageBox::warning(this, tr("New game"), opponents::toolTip(o));
        return;
    }
    if (!confirmEndGame(tr("New game"), tr("A new game ends this game.")))
        return;
    const GameSettings s = opponents::quickSettings(opponents::Group(group), o);
    startGame(s, Position::startPosition());
    showStatus(tr("New game against \"%1\".").arg(opponents::displayName(o)), 5000);
}

void MainWindow::fillBlitzMenu()
{
    m_blitzMenu->clear();
    static const int kTimes[][2] = { { 3, 0 }, { 3, 2 }, { 5, 0 }, { 5, 3 } };
    for (const bool computer : { true, false }) {
        addMenuHeading(m_blitzMenu, computer ? tr("Against the computer") : tr("Two players at one board"));
        for (const auto &t : kTimes) {
            const int minutes = t[0], increment = t[1];
            QAction *a = m_blitzMenu->addAction(tr("Blitz %1+%2").arg(minutes).arg(increment), this,
                                                [this, minutes, increment, computer] {
                                                    startBlitz(minutes, increment, computer);
                                                });
            a->setEnabled(!(m_benchmark && m_benchmark->isRunning()));
        }
    }
    m_blitzMenu->addSeparator();
    m_blitzMenu->addAction(tr("Other time control..."), this, [this] { newGameDialog(); });
}

void MainWindow::startBlitz(int minutes, int increment, bool againstComputer)
{
    if (m_benchmark && m_benchmark->isRunning())
        return;
    // the settings of the last new game (engine, strength, colour, book), with the blitz clock
    GameSettings s = GameSettings::load();
    if (againstComputer) {
        if (s.enginePath.isEmpty() || !QFileInfo::exists(s.enginePath))
            s.enginePath = GameSettings::detectEngine();
        if (s.enginePath.isEmpty()) {
            QMessageBox::warning(this, tr("Blitz"), tr("No engine found. Choose one under Play > New game."));
            return;
        }
        bool white = s.colorChoice != GameSettings::PlayBlack;
        if (s.colorChoice == GameSettings::PlayRandom)
            white = QRandomGenerator::global()->bounded(2) == 0;
        s.mode = white ? GameSettings::HumanWhiteVsEngine : GameSettings::HumanBlackVsEngine;
    } else {
        s.mode = GameSettings::HumanVsHuman;
    }
    s.timeControl.baseMs = qint64(minutes) * 60000;
    s.timeControl.incrementMs = qint64(increment) * 1000;
    s.moveTimeMs = 0;
    if (!confirmEndGame(tr("New game"), tr("A new game ends this game.")))
        return;
    s.extraTags.insert(QStringLiteral("Event"), tr("Blitz %1+%2").arg(minutes).arg(increment));
    startGame(s, Position::startPosition());
    showStatus(tr("Blitz game %1, good luck!").arg(s.timeControl.label()), 5000);
}

void MainWindow::newGameDialog(bool engineVsEngine, bool againstEngine, bool chess960)
{
    if (!confirmEndGame(tr("New game"), tr("A new game ends this game.")))
        return;
    NewGameDialog dlg(GameSettings::load(), this);
    if (engineVsEngine)
        dlg.setEngineVsEngine();
    else if (againstEngine)
        dlg.setAgainstEngine();
    if (chess960)
        dlg.setChess960();
    // the position on the board, if it is not the initial one
    const Position board = m_game.position();
    const bool offer = !m_watching && board.toFen() != QLatin1String(Position::StartFen)
        && !board.legalMoves().empty();
    if (offer)
        dlg.offerBoardPosition(m_gm->isPositionSetUp());
    if (dlg.exec() != QDialog::Accepted)
        return;
    const GameSettings s = dlg.settings();
    s.save();
    startGame(s, dlg.fromBoardPosition() ? board : dlg.startPosition());
}

void MainWindow::startGame(const GameSettings &settings, const Position &start)
{
    if (m_watching)
        m_benchmarkFollowAction->setChecked(false); // an own game ends following the benchmark
    m_board->setFlipped(settings.online ? settings.remoteColor == White : settings.mode == GameSettings::HumanBlackVsEngine);
    m_board->setAutoQueen(settings.autoQueen);
    m_gm->startGame(settings, start);
}

void MainWindow::onGameEnded(Result result, const QString &reason)
{
    if (m_ratedSerial >= 0 && m_ratedSerial == m_gm->gameSerial()) {
        const bool white = m_ratedWhite;
        const double score = result == Result::Draw ? 0.5
            : result == Result::Unknown            ? 0
            : (result == Result::WhiteWins) == white ? 1 : 0;
        finishRatedGame(score, result == Result::Unknown);
    }
    const GameSettings &gs = m_gm->settings();
    if (m_eventSerial >= 0 && m_eventSerial == m_gm->gameSerial()) {
        finishEventGame(result);
    } else if (result != Result::Unknown && !m_watching && !m_trainer->isOnBoard() && gs.hasEngine()
               && !gs.engineVsEngine() && gs.builtinPlayer != GameSettings::BuiltinTrainer) {
        // the player's statistic against the computer
        const bool white = gs.mode == GameSettings::HumanWhiteVsEngine;
        players::addResult(players::activeId(), players::Against::Computer,
                           result == Result::Draw ? 0.5 : (result == Result::WhiteWins) == white ? 1 : 0);
    }
    QString note;
    if (!m_watching && !m_trainer->isOnBoard() && gs.hasEngine() && !gs.engineVsEngine()
        && gs.builtinPlayer != GameSettings::BuiltinTrainer && m_eventSerial != m_gm->gameSerial()) {
        // where the player left an own repertoire: noted for "Repeat my mistakes"
        const QStringList left = review::checkGame(m_game, gs.mode == GameSettings::HumanWhiteVsEngine ? White : Black);
        if (!left.isEmpty())
            note = QLatin1Char(' ') + tr("You left the repertoire \"%1\"; the position is noted for practice "
                                         "(Training > Openings).").arg(left.join(QStringLiteral("\", \"")));
    }
    if (result == Result::Draw)
        m_sound->announce(m_game.status() == GameStatus::Stalemate ? QStringLiteral("stalemate")
                                                                    : QStringLiteral("draw"));
    showStatus(reason + QLatin1Char(' ') + resultToString(result) + note, note.isEmpty() ? 8000 : 15000);
}











void MainWindow::onEngineError(const QString &message)
{
    QMessageBox::warning(this, tr("Engine"), message);
    updateView();
}













void MainWindow::onBoardMove(Move move)
{
    if (!m_gm->humanMayMove()) {
        updateView();
        return;
    }
    if (m_tutor->isChecking())
        return;
    if (!m_trainer->userMove(move)) { // not the solution of the puzzle: the piece goes back
        updateView();
        return;
    }
    playUserMove(move);
}

// A game against the computer where the tutor helps (not in a training task)
bool MainWindow::tutorGameActive() const
{
    return m_tutor && Tutor::isEnabled() && !m_watching && m_gm->isPlayingMode() && !m_gm->isGameOver()
        && m_gm->settings().hasEngine() && !m_gm->settings().engineVsEngine() && !m_trainer->isOnBoard()
        && !analysisEnginePath().isEmpty() && !ratedGameActive();
}

bool MainWindow::ratedGameActive() const
{
    return m_ratedSerial >= 0 && m_ratedSerial == m_gm->gameSerial() && !m_gm->isGameOver() && m_gm->isPlayingMode();
}

void MainWindow::startRatedGame()
{
    if (m_benchmark && m_benchmark->isRunning()) {
        showStatus(tr("Not possible while the benchmark runs."), 5000);
        return;
    }
    rated::Record old;
    if (!ratedGameActive() && rated::resolvePending(&old)) // left unfinished last time
        QMessageBox::information(this, tr("Rated game"), RatedGameDialog::resultText(old));
    if (!confirmEndGame(tr("Rated game"), tr("A new game ends this game.")))
        return;
    RatedGameDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const GameSettings s = dialog.settings();
    startGame(s, Position::startPosition());
    m_ratedSerial = m_gm->gameSerial();
    m_ratedWhite = s.mode == GameSettings::HumanWhiteVsEngine;
    rated::begin(s);
    showStatus(tr("Rated game against %1.").arg(s.opponentName), 6000);
    updateView();
}

// ---------------------------------------------------------------------------
// Player management, games between players

void MainWindow::showPlayerCard(bool atStart)
{
    const QString before = players::activeId();
    PlayerDialog dialog(this, atStart);
    connect(&dialog, &PlayerDialog::helpRequested, this, &MainWindow::showManual);
    connect(&dialog, &PlayerDialog::aboutRequested, this, &MainWindow::showAbout);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (players::activeId() != before && (ratedGameActive() || (m_eventSerial >= 0 && m_eventSerial == m_gm->gameSerial()
                                                                  && !m_gm->isGameOver()))) {
        // the rating of the running game belongs to the player who started it
        players::setActive(before);
        QMessageBox::information(this, tr("Players and business card"),
                                 tr("The player can be changed when the running rated game is over. "
                                    "The changes of the cards are stored."));
    }
}

void MainWindow::showClubDialog()
{
    ClubDialog dialog(this);
    connect(&dialog, &ClubDialog::helpRequested, this, &MainWindow::showManual);
    dialog.exec();
    updateClubStatus();
}

void MainWindow::updateClubStatus()
{
    if (!m_clubStatus)
        return;
    auto *sync = club::ClubSync::instance();
    const bool on = sync->mode() != club::Mode::Off;
    m_clubStatus->setVisible(on);
    m_clubStatus->setText(sync->statusText());
    m_clubStatus->setToolTip(sync->statusDetail() + QLatin1Char('\n') + tr("Click for File > Club server and sync"));
}

void MainWindow::onActivePlayerChanged()
{
    const players::Profile p = players::active();
    m_playerStatus->setText(p.displayName());
    if (m_tutorAction) {
        const QSignalBlocker block(m_tutorAction);
        m_tutorAction->setChecked(Tutor::isEnabled());
        for (QAction *a : std::as_const(m_tutorLevelActions))
            a->setChecked(a->data().toInt() == int(Tutor::level()));
    }
    updateView();
}

void MainWindow::showRanking()
{
    RankingDialog dialog(this);
    connect(&dialog, &RankingDialog::managePlayersRequested, this, [this] { showPlayerCard(); });
    dialog.exec();
}

void MainWindow::challengePlayer()
{
    if (m_benchmark && m_benchmark->isRunning()) {
        showStatus(tr("Not possible while the benchmark runs."), 5000);
        return;
    }
    if (players::count() < 2) {
        if (QMessageBox::question(this, tr("Challenge a player"),
                                  tr("A challenge needs a second player. Add players now?"))
            == QMessageBox::Yes)
            showPlayerCard();
        if (players::count() < 2)
            return;
    }
    ChallengeDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const events::Event e = dialog.createdEvent();
    events::save(e);
    startEventGame(e.id, 0);
}

void MainWindow::showEvents(const QString &selectId)
{
    EventsDialog dialog(this, selectId);
    QString pgnFile;
    connect(&dialog, &EventsDialog::openPgnRequested, this, [&pgnFile](const QString &file) { pgnFile = file; });
    connect(&dialog, &EventsDialog::managePlayersRequested, this, [this] { showPlayerCard(); });
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (!pgnFile.isEmpty()) {
        openPgnFile(pgnFile);
        return;
    }
    if (!dialog.eventToPlay().isEmpty())
        startEventGame(dialog.eventToPlay(), dialog.pairingToPlay());
}

void MainWindow::startEventGame(const QString &eventId, int index)
{
    if (m_benchmark && m_benchmark->isRunning()) {
        showStatus(tr("Not possible while the benchmark runs."), 5000);
        return;
    }
    events::Event e = events::load(eventId);
    if (!e.isValid() || index < 0 || index >= e.pairings.size())
        return;
    const events::Pairing p = e.pairings.at(index);
    if (p.played() || p.isBye())
        return;
    if (!confirmEndGame(e.name, tr("A new game ends this game.")))
        return;
    // players of the player management or guests of a tournament
    const players::Profile w = players::get(p.white), b = players::get(p.black);
    const events::Participant pw = e.participant(p.white), pb = e.participant(p.black);
    auto pgnName = [](const players::Profile &profile, const events::Participant &part) {
        if (profile.isValid())
            return profile.pgnName();
        const QString n = part.name.simplified();
        const int space = int(n.lastIndexOf(QLatin1Char(' ')));
        return space < 0 || n.contains(QLatin1Char(',')) ? n : n.mid(space + 1) + QStringLiteral(", ") + n.left(space);
    };
    GameSettings g = GameSettings::load(); // books, auto queen, ...
    g.mode = GameSettings::HumanVsHuman;
    g.timeControl.baseMs = e.baseMs;
    g.timeControl.incrementMs = e.incrementMs;
    g.opponentName.clear();
    g.whiteName = e.playerName(p.white);
    g.blackName = e.playerName(p.black);
    g.extraTags.clear();
    g.extraTags.insert(QStringLiteral("Event"), e.name);
    if (!e.site.isEmpty())
        g.extraTags.insert(QStringLiteral("Site"), e.site);
    else if (w.isValid() && !w.city.isEmpty())
        g.extraTags.insert(QStringLiteral("Site"), w.city);
    g.extraTags.insert(QStringLiteral("Round"), e.type == events::Type::Game ? QStringLiteral("-")
                                                : e.type == events::Type::Match
                                                ? QString::number(p.round)
                                                : QStringLiteral("%1.%2").arg(p.round).arg(p.board));
    if (e.isTournament())
        g.extraTags.insert(QStringLiteral("Board"), QString::number(p.board));
    g.extraTags.insert(QStringLiteral("White"), pgnName(w, pw));
    g.extraTags.insert(QStringLiteral("Black"), pgnName(b, pb));
    if (pw.elo > 0)
        g.extraTags.insert(QStringLiteral("WhiteElo"), QString::number(pw.elo));
    if (pb.elo > 0)
        g.extraTags.insert(QStringLiteral("BlackElo"), QString::number(pb.elo));
    if (!pw.title.isEmpty())
        g.extraTags.insert(QStringLiteral("WhiteTitle"), pw.title);
    if (!pb.title.isEmpty())
        g.extraTags.insert(QStringLiteral("BlackTitle"), pb.title);
    if (!pw.club.isEmpty())
        g.extraTags.insert(QStringLiteral("WhiteTeam"), pw.club);
    if (!pb.club.isEmpty())
        g.extraTags.insert(QStringLiteral("BlackTeam"), pb.club);
    if (!pw.fideId.isEmpty())
        g.extraTags.insert(QStringLiteral("WhiteFideId"), pw.fideId);
    if (!pb.fideId.isEmpty())
        g.extraTags.insert(QStringLiteral("BlackFideId"), pb.fideId);
    startGame(g, Position::startPosition());
    m_eventSerial = m_gm->gameSerial();
    m_eventId = e.id;
    m_eventPairing = index;
    // the other club computers see where this game is being played
    if (e.isTournament()) {
        e.pairings[index].playingOn = QSysInfo::machineHostName();
        events::save(e);
    }
    showStatus(tr("%1: %2 (White) against %3 (Black).").arg(e.name, g.whiteName, g.blackName), 8000);
    updateView();
}

void MainWindow::finishEventGame(Result result)
{
    m_eventSerial = -1;
    if (result == Result::Unknown) {
        // not counted; the game can be played again
        events::Event e = events::load(m_eventId);
        if (e.isValid() && m_eventPairing >= 0 && m_eventPairing < e.pairings.size()
            && !e.pairings.at(m_eventPairing).playingOn.isEmpty()) {
            e.pairings[m_eventPairing].playingOn.clear();
            events::save(e);
        }
        return;
    }
    events::Event e = events::load(m_eventId);
    if (!e.isValid() || m_eventPairing < 0 || m_eventPairing >= e.pairings.size())
        return;
    const events::Pairing p = e.pairings.at(m_eventPairing);
    const double score = result == Result::Draw ? 0.5 : result == Result::WhiteWins ? 1 : 0;
    const int whiteBefore = rated::elo(p.white), blackBefore = rated::elo(p.black);
    if (!events::setResult(e, m_eventPairing, score, false))
        return;
    events::save(e);
    events::appendPgn(e.id, pgn::write(m_game));

    QString text = tr("<p><b>%1 – %2: %3</b></p>")
                       .arg(e.playerName(p.white), e.playerName(p.black), events::resultText(score));
    if (e.rated)
        text += tr("<p>mbChess ratings: %1 %2 → %3, %4 %5 → %6</p>")
                    .arg(e.playerName(p.white))
                    .arg(whiteBefore)
                    .arg(rated::elo(p.white))
                    .arg(e.playerName(p.black))
                    .arg(blackBefore)
                    .arg(rated::elo(p.black));
    if (e.type != events::Type::Game) {
        const QVector<events::Standing> table = events::standings(e);
        QStringList rows;
        for (const events::Standing &s : table.mid(0, 5))
            rows << tr("%1. %2: %3").arg(s.rank).arg(s.name, events::pointsText(s.points));
        text += tr("<p>%1 (%2):<br>%3</p>").arg(e.name, events::statusText(e), rows.join(QStringLiteral("<br>")));
    }
    const int next = e.nextOpenPairing();
    bool nextPlayable = false;
    if (next >= 0) {
        const events::Pairing &n = e.pairings.at(next);
        nextPlayable = !n.isBye() && n.playingOn.isEmpty();
        if (nextPlayable)
            text += tr("<p>Next game: %1 – %2</p>").arg(e.playerName(n.white), e.playerName(n.black));
    }
    const QString id = e.id;
    QTimer::singleShot(0, this, [this, text, id, next, nextPlayable] {
        QMessageBox box(QMessageBox::Information, tr("Matches and tournaments"), text, QMessageBox::Close, this);
        QPushButton *play = nextPlayable ? box.addButton(tr("&Next game"), QMessageBox::AcceptRole) : nullptr;
        QPushButton *table = box.addButton(tr("&Table..."), QMessageBox::ActionRole);
        box.exec();
        if (play && box.clickedButton() == play)
            startEventGame(id, next);
        else if (box.clickedButton() == table)
            showEvents(id);
    });
}

void MainWindow::finishRatedGame(double score, bool abandoned)
{
    m_ratedSerial = -1;
    const rated::Record r = rated::finish(score, abandoned);
    QTimer::singleShot(0, this, [this, r] {
        QMessageBox::information(this, tr("Rated game"), RatedGameDialog::resultText(r));
    });
}

void MainWindow::playUserMove(Move move)
{
    if (!tutorGameActive()) {
        m_gm->applyMove(move);
        return;
    }
    // the tutor looks at the move first; meanwhile it is shown on the board
    m_tutorMove = move;
    m_tutorSerial = m_gm->gameSerial();
    m_tutorFen = m_game.position().toFen();
    showStatus(tr("The tutor looks at your move ..."), 0);
    m_tutor->check(move);
    if (m_tutor->isChecking())
        updateView();
}

void MainWindow::updateTutor()
{
    if (!m_tutor || m_tutor->isChecking())
        return;
    if (!tutorGameActive()) {
        m_tutor->stop();
        return;
    }
    const bool userToMove = m_gm->humanMayMove() && m_game.isAtLineEnd();
    m_tutor->setPosition(userToMove, enginemanager::entry(analysisEnginePath()), m_game.startPosition(),
                         m_game.uciMoves());
}

void MainWindow::onTutorVerdict(const Tutor::Verdict &verdict)
{
    showStatus(QString(), 0);
    auto stillValid = [this] {
        return m_gm->gameSerial() == m_tutorSerial && m_game.position().toFen() == m_tutorFen && m_gm->humanMayMove();
    };
    if (!stillValid()) {
        updateView();
        return;
    }
    if (verdict.severity < Tutor::level()) {
        m_gm->applyMove(m_tutorMove);
        return;
    }
    updateView();
    m_board->setPosition(m_game.position().after(m_tutorMove)); // the move stays visible
    m_board->setLastMove(m_tutorMove);
    m_board->setMovableColors(false, false);
    TutorDialog dialog(verdict, m_languages->pieceLetters(), this);
    dialog.exec();
    if (!stillValid()) {
        updateView();
        return;
    }
    switch (dialog.choice()) {
    case TutorDialog::TakeBack:
        updateView();
        showStatus(tr("Think again: it is still your move."), 5000);
        break;
    case TutorDialog::PlayBest:
        m_gm->applyMove(verdict.best);
        break;
    case TutorDialog::PlayAnyway:
        m_gm->applyMove(m_tutorMove);
        break;
    }
}


void MainWindow::goToNode(Game::NodeId id)
{
    if (!m_game.isValidNode(id) || id == m_game.currentNode())
        return;
    m_game.goToNode(id);
    updateView();
}

void MainWindow::goBack()
{
    if (m_game.goBack())
        updateView();
}

void MainWindow::goForward()
{
    if (m_game.goForward())
        updateView();
}

void MainWindow::goToStart()
{
    goToNode(Game::RootNode);
}

void MainWindow::goToEnd()
{
    m_game.goToLineEnd();
    updateView();
}




void MainWindow::editComment(Game::NodeId id)
{
    if (!m_game.isValidNode(id))
        return;
    bool ok = false;
    const QString move = localizeSan(m_game.nodeSan(id), m_languages->pieceLetters());
    const QString text = QInputDialog::getMultiLineText(this, tr("Comment"), tr("Comment after %1:").arg(move),
                                                        m_game.comment(id), &ok);
    if (!ok)
        return;
    m_game.setComment(id, text.trimmed());
    updateView();
}

// ---------------------------------------------------------------------------
// Themes and sounds

void MainWindow::createThemeMenus()
{
    QSettings s;
    m_sound = new SoundPlayer(this);

    // One action per theme, in submenus by group ("Lucas Chess/Felicia" -> two levels).
    auto addThemes = [this](QMenu *root, QActionGroup *group, const QStringList &ids, bool boards) {
        QHash<QString, QMenu *> submenus;
        std::function<QMenu *(const QString &)> menuFor = [&](const QString &path) -> QMenu * {
            if (path.isEmpty())
                return root;
            if (QMenu *m = submenus.value(path))
                return m;
            const int slash = path.lastIndexOf(QLatin1Char('/'));
            QMenu *parent = menuFor(slash < 0 ? QString() : path.left(slash));
            QMenu *m = parent->addMenu(path.mid(slash + 1));
            submenus.insert(path, m);
            return m;
        };
        // Ungrouped themes first, then the groups
        QList<themes::ThemeInfo> infos;
        for (const QString &id : ids)
            infos << (boards ? themes::boardInfo(id) : themes::pieceInfo(id));
        std::stable_sort(infos.begin(), infos.end(), [](const themes::ThemeInfo &x, const themes::ThemeInfo &y) {
            if (x.group.isEmpty() != y.group.isEmpty())
                return x.group.isEmpty();
            const int c = QString::compare(x.group, y.group, Qt::CaseInsensitive);
            return c != 0 ? c < 0 : QString::compare(x.name, y.name, Qt::CaseInsensitive) < 0;
        });
        for (const themes::ThemeInfo &info : infos) {
            if (!info.group.isEmpty() && submenus.isEmpty())
                root->addSeparator(); // between the program's own theme and the collections
            QMenu *menu = menuFor(info.group);
            QAction *a = menu->addAction(info.name);
            a->setData(info.id);
            a->setProperty("themeName", info.name);
            a->setCheckable(true);
            group->addAction(a);
            const QString id = info.id;
            connect(a, &QAction::triggered, this, [this, id, boards] {
                if (boards) {
                    m_board->setBoardTheme(id);
                    QSettings().setValue(QStringLiteral("board/theme"), m_board->boardTheme());
                } else {
                    m_board->setPieceSet(id);
                    QSettings().setValue(QStringLiteral("board/pieces"), m_board->pieceSet());
                }
            });
        }
    };
    m_boardThemeGroup = new QActionGroup(this);
    m_pieceSetGroup = new QActionGroup(this);
    addThemes(m_boardThemeMenu, m_boardThemeGroup, themes::boardThemes(), true);
    addThemes(m_pieceSetMenu, m_pieceSetGroup, themes::pieceSets(), false);
    m_board->setBoardTheme(s.value(QStringLiteral("board/theme"), themes::defaultBoard()).toString());
    m_board->setPieceSet(s.value(QStringLiteral("board/pieces"), themes::defaultPieces()).toString());
    for (QAction *a : m_boardThemeGroup->actions())
        a->setChecked(a->data().toString() == m_board->boardTheme());
    for (QAction *a : m_pieceSetGroup->actions())
        a->setChecked(a->data().toString() == m_board->pieceSet());

    // Sounds: both optional, saved; hidden when the program was built without Qt Multimedia
    m_effectsAction->setCheckable(true);
    m_speechAction->setCheckable(true);
    m_effectsAction->setChecked(s.value(QStringLiteral("sound/effects"), false).toBool());
    m_speechAction->setChecked(s.value(QStringLiteral("sound/speech"), false).toBool());
    m_sound->setEffectsEnabled(m_effectsAction->isChecked());
    m_sound->setSpeechEnabled(m_speechAction->isChecked());
    m_effectsAction->setVisible(SoundPlayer::isAvailable());
    m_speechAction->setVisible(SoundPlayer::isAvailable());
    m_voiceMenu->menuAction()->setVisible(SoundPlayer::isAvailable());

    // Voice: by the program language, or a fixed one
    m_voiceGroup = new QActionGroup(this);
    const QString voice = s.value(QStringLiteral("sound/voice"), QStringLiteral("auto")).toString();
    for (const char *id : { "auto", "thorsten-de", "libritts-en", "amichess" }) {
        QAction *a = m_voiceMenu->addAction(QString());
        a->setData(QLatin1String(id));
        a->setCheckable(true);
        a->setChecked(voice == QLatin1String(id));
        m_voiceGroup->addAction(a);
        connect(a, &QAction::triggered, this, [this, a] {
            QSettings().setValue(QStringLiteral("sound/voice"), a->data().toString());
            updateSpeechLanguage();
        });
        if (qstrcmp(id, "auto") == 0)
            m_voiceMenu->addSeparator();
    }
    // Own voices (tools/voicerecorder) in the folder themes/sounds next to the program
    bool separator = false;
    for (const QString &id : themes::soundSets()) {
        if (id == QLatin1String("effects") || id == QLatin1String("thorsten-de") || id == QLatin1String("libritts-en")
            || id == QLatin1String("amichess"))
            continue;
        const QString folder = themes::soundFolder(id);
        if (folder.startsWith(QLatin1Char(':')) || !QFileInfo::exists(folder + QStringLiteral("/a.wav")))
            continue;
        if (!separator) {
            m_voiceMenu->addSeparator();
            separator = true;
        }
        const QString name = QSettings(folder + QStringLiteral("/theme.ini"), QSettings::IniFormat)
                                 .value(QStringLiteral("theme/name"), id).toString();
        QAction *a = m_voiceMenu->addAction(name);
        a->setData(id);
        a->setCheckable(true);
        a->setChecked(voice == id);
        m_voiceGroup->addAction(a);
        connect(a, &QAction::triggered, this, [this, a] {
            QSettings().setValue(QStringLiteral("sound/voice"), a->data().toString());
            updateSpeechLanguage();
        });
    }
    if (!m_voiceGroup->checkedAction())
        m_voiceGroup->actions().constFirst()->setChecked(true);

    s.remove(QStringLiteral("sound/preloading")); // crash guard of older versions
    connect(m_effectsAction, &QAction::toggled, this, [this](bool on) {
        m_sound->setEffectsEnabled(on);
        if (on)
            m_sound->preload(m_sound->effectsFolder());
        QSettings().setValue(QStringLiteral("sound/effects"), on);
        updateSoundIcons();
    });
    connect(m_speechAction, &QAction::toggled, this, [this](bool on) {
        m_sound->setSpeechEnabled(on);
        if (on)
            m_sound->preload(m_sound->speechFolder());
        QSettings().setValue(QStringLiteral("sound/speech"), on);
        updateSoundIcons();
    });
    updateSoundIcons();
    updateSpeechLanguage();
    // Switched-on sounds load in the background, starting shortly after the window is up.
    if (m_sound->effectsEnabled())
        m_sound->preload(m_sound->effectsFolder());
    // Greeting ("welcome.wav" of the voice, e.g. recorded with tools/voicerecorder)
    if (m_sound->speechEnabled())
        QTimer::singleShot(700, this, [this] { m_sound->announce(QStringLiteral("welcome")); });
}

void MainWindow::updateSpeechLanguage()
{
    if (!m_sound)
        return;
    // Announcements in the chosen voice, or in the language of the program
    QString voice = m_voiceGroup && m_voiceGroup->checkedAction() ? m_voiceGroup->checkedAction()->data().toString()
                                                                  : QStringLiteral("auto");
    if (voice == QLatin1String("auto"))
        voice = m_languages->language() == QLatin1String("de") ? QStringLiteral("thorsten-de")
                                                               : QStringLiteral("libritts-en");
    m_sound->setSpeechSet(voice);
    if (m_sound->speechEnabled())
        m_sound->preload(m_sound->speechFolder());
}

QString MainWindow::themeDisplayName(const QString &id) const
{
    // Built-in names are translated; the others are shown as their theme.ini says.
    if (id == themes::defaultBoard())
        return tr("Grey (mbChess)");
    if (id == themes::classicBoard())
        return tr("mbChess (classic)");
    if (id == themes::defaultPieces())
        return tr("Wooden discs (mbChess)");
    if (id == themes::classicPieces())
        return tr("Classic (cburnett)");
    static const char *const names[][2] = {
        { "Crystal", QT_TR_NOOP("Crystal") },         { "Default", QT_TR_NOOP("AmiChess") },
        { "Fire", QT_TR_NOOP("Fire") },               { "Ice", QT_TR_NOOP("Ice") },
        { "MarbleBrown", QT_TR_NOOP("Marble, brown") }, { "MarbleGrey", QT_TR_NOOP("Marble, grey") },
        { "Metal", QT_TR_NOOP("Metal") },             { "Plasma", QT_TR_NOOP("Plasma") },
        { "Redwood", QT_TR_NOOP("Redwood") },         { "Water", QT_TR_NOOP("Water") },
        { "Wood1", QT_TR_NOOP("Wood, light") },       { "Wood2", QT_TR_NOOP("Wood, parquet") },
    };
    for (const auto &n : names)
        if (id == QLatin1String(n[0]))
            return tr(n[1]);
    return QString();
}

void MainWindow::retranslateThemeMenus()
{
    m_boardThemeMenu->setTitle(tr("Board &style"));
    m_pieceSetMenu->setTitle(tr("&Pieces"));
    m_effectsAction->setText(tr("Move &sounds"));
    m_speechAction->setText(tr("&Announce moves"));
    m_voiceMenu->setTitle(tr("&Voice"));
    m_dgtAction->setText(tr("Use the &DGT board"));
    m_dgtTakeAction->setText(tr("Take the position from the DG&T board..."));
    m_dgtSettingsAction->setText(tr("DGT boa&rd settings..."));
    updateDgtIcon();
    updateDgtStatus();
    const QStringList voiceNames = { tr("Automatic (program language)"), tr("German (Thorsten)"),
                                     tr("English (LibriTTS)"), tr("English (AmiChess original)") };
    const QList<QAction *> voices = m_voiceGroup->actions();
    for (int i = 0; i < voices.size() && i < voiceNames.size(); ++i)
        voices.at(i)->setText(voiceNames.at(i));
    for (QActionGroup *group : { m_boardThemeGroup, m_pieceSetGroup })
        for (QAction *a : group->actions()) {
            const QString translated = themeDisplayName(a->data().toString());
            a->setText(translated.isEmpty() ? a->property("themeName").toString() : translated);
        }
}

// ---------------------------------------------------------------------------
// Files, positions, input

void MainWindow::openPgn()
{
    if (!confirmEndGame(tr("Open game"), tr("Opening another game ends this game.")))
        return;
    QSettings s;
    const QString file = QFileDialog::getOpenFileName(this, tr("Open game"),
                                                      s.value(QStringLiteral("files/lastDir"), QDir::homePath()).toString(),
                                                      tr("Games (*.pgn *.cbh);;PGN files (*.pgn);;"
                                                         "ChessBase databases (*.cbh);;All files (*)"));
    if (file.isEmpty())
        return;
    s.setValue(QStringLiteral("files/lastDir"), QFileInfo(file).absolutePath());
    openPgnFile(file);
}

bool MainWindow::openPgnFile(const QString &file)
{
    // The file is indexed (in the background if it is large); databaseLoaded() follows.
    if (!QFileInfo(file).isFile()) {
        QMessageBox::warning(this, tr("Open game"), tr("The file could not be opened:\n%1").arg(file));
        return false;
    }
    QString path = file;
    if (file.endsWith(QLatin1String(".cbh"), Qt::CaseInsensitive)) {
        // ChessBase: converted once to PGN in the cache, then opened like any PGN file
        path = chessbaseimport::cachedPgn(this, file);
        if (path.isEmpty())
            return false;
    }
    showStatus(tr("Reading \"%1\"...").arg(QFileInfo(file).fileName()));
    m_gameList->openFile(path);
    return true;
}

void MainWindow::databaseLoaded(int count)
{
    updateDatabaseActions();
    if (count == 0) {
        showStatus(QString());
        QMessageBox::warning(this, tr("Open game"), tr("The file contains no games."));
        return;
    }
    m_explorer->setOpenDatabase(m_gameList->fileName());
    if (count > 1) {
        const bool wasHidden = m_gameListDock->isHidden();
        m_gameListDock->show();
        m_gameListDock->raise();
        // room for a few rows of the list
        if (wasHidden && !m_gameListDock->isFloating() && m_gameListDock->height() < 240)
            resizeDocks({ m_gameListDock }, { 240 }, Qt::Vertical);
    }
    loadDatabaseGame(0);
}

void MainWindow::loadDatabaseGame(int index)
{
    if (m_watching)
        m_benchmarkFollowAction->setChecked(false);
    Game game;
    QString error;
    if (!m_gameList->loadGame(index, &game, &error)) {
        QMessageBox::warning(this, tr("Open game"), tr("The game could not be read:\n%1").arg(error));
        return;
    }

    m_board->setFlipped(false);
    m_board->setAutoQueen(m_gm->settings().autoQueen);
    m_gm->loadGame(game);
    m_gameList->setCurrentGame(index);
    updateDatabaseActions();

    const QString file = QFileInfo(m_gameList->fileName()).fileName();
    const int count = m_gameList->gameCount();
    showStatus(count > 1 ? tr("Game %1 of %2 from \"%3\".").arg(index + 1).arg(count).arg(file)
                                       : tr("Loaded \"%1\".").arg(file),
                             8000);
    if (!error.isEmpty())
        QMessageBox::information(this, tr("Open game"), tr("Some moves could not be read:\n%1").arg(error));
}

void MainWindow::stepDatabaseGame(int step)
{
    const int game = m_gameList->neighbourGame(step);
    if (game >= 0 && confirmEndGame(tr("Open game"), tr("Opening another game ends this game.")))
        loadDatabaseGame(game);
}

void MainWindow::updateDatabaseActions()
{
    const bool many = m_gameList->gameCount() > 1 && !(m_benchmark && m_benchmark->isRunning());
    m_prevGameAction->setEnabled(many && m_gameList->neighbourGame(-1) >= 0);
    m_nextGameAction->setEnabled(many && m_gameList->neighbourGame(1) >= 0);
}

void MainWindow::savePgn()
{
    QSettings s;
    QString name = QStringLiteral("%1 - %2 %3.pgn")
                       .arg(m_game.tag(QStringLiteral("White")), m_game.tag(QStringLiteral("Black")),
                            QDate::currentDate().toString(Qt::ISODate));
    name.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]")), QStringLiteral("_"));
    const QString dir = s.value(QStringLiteral("files/lastDir"), QDir::homePath()).toString();
    QString file = QFileDialog::getSaveFileName(this, tr("Save game"), QDir(dir).filePath(name),
                                                tr("PGN files (*.pgn)"));
    if (file.isEmpty())
        return;
    if (!file.endsWith(QLatin1String(".pgn"), Qt::CaseInsensitive))
        file += QStringLiteral(".pgn");
    s.setValue(QStringLiteral("files/lastDir"), QFileInfo(file).absolutePath());

    QString error;
    if (!pgn::writeFile(file, m_game, &error)) {
        QMessageBox::warning(this, tr("Save game"), tr("The game could not be saved:\n%1").arg(error));
        return;
    }
    m_gm->markSaved();
    showStatus(tr("Game saved to \"%1\".").arg(QDir::toNativeSeparators(file)), 6000);
}



bool MainWindow::setPositionFromFen(const QString &fen, QString *error)
{
    Position p;
    if (!p.setFromFen(fen, error))
        return false;
    m_gm->usePosition(p);
    return true;
}



bool MainWindow::confirmEndGame(const QString &title, const QString &what, bool discards)
{
    // a running game ends; a game with unsaved moves or comments is lost (if "discards")
    const bool running = m_gm->gameInProgress();
    const bool unsaved = discards && m_gm->hasUnsavedChanges();
    if (!running && !unsaved)
        return true;
    QString text = running ? tr("<p>A game is running.</p><p>%1</p>").arg(what)
            + (ratedGameActive() ? tr("<p>It is a rated game: it then counts as lost.</p>") : QString())
                           : tr("<p>Your game may contain unsaved data: moves, variations or comments that "
                                "are not saved in a PGN file yet. If you go on, they are lost.</p>");
    if (!unsaved)
        text += tr("<p>Save it first with File > Save game as PGN if you want to keep it.</p>");
    QMessageBox box(QMessageBox::Warning, title, text, QMessageBox::NoButton, this);
    QPushButton *save = unsaved ? box.addButton(tr("&Save game..."), QMessageBox::ActionRole) : nullptr;
    QPushButton *go = box.addButton(unsaved ? tr("&Discard") : tr("&Continue"), QMessageBox::AcceptRole);
    QPushButton *back = box.addButton(running ? tr("&Back to the game") : tr("&Cancel"), QMessageBox::RejectRole);
    box.setDefaultButton(save ? save : back);
    box.setEscapeButton(back);
    box.exec();
    bool ok = box.clickedButton() == go;
    if (save && box.clickedButton() == save) {
        savePgn();
        ok = !m_gm->hasUnsavedChanges(); // saved: go on; dialog cancelled: stay
    }
    if (ok && ratedGameActive())
        finishRatedGame(0, true); // a rated game left unfinished counts as lost
    if (ok && running && m_online->inGame())
        m_online->leaveGame(); // an online game: aborted or resigned on the server
    return ok;
}

void MainWindow::toAnalysisBoard()
{
    m_gm->stopPlaying();
    m_gm->clock()->setTimeControl(TimeControl());
    m_gm->updatePlayerNames();
    updateView();
}

void MainWindow::setupPosition()
{
    if (!confirmEndGame(tr("Set up position"),
                        tr("If you apply a new position in the board editor, the game is ended. "
                           "With \"Discard\" it goes on.")))
        return;
    // An empty board to set up on; "Current position" in the dialog brings the game's back.
    BoardEditorDialog dlg(Position(), m_game.position(), m_board->boardTheme(), m_board->pieceSet(), this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    m_gm->usePosition(dlg.position());
    showStatus(tr("Position set up. Play it with Play > New game, or look for a mate with "
                                "Training > Mate search."), 10000);
}

void MainWindow::mateSearch()
{
    if (!confirmEndGame(tr("Mate search"),
                        tr("Help from an engine ends the game: the board becomes an analysis board."), false))
        return;
    if (m_gm->gameInProgress())
        toAnalysisBoard();
    const bool wasAnalysing = m_analysisAction->isChecked();
    if (wasAnalysing)
        m_analysisAction->setChecked(false); // the engines would share the processor
    MateSearchDialog dlg(m_game.position(), m_languages->pieceLetters(), m_gm->settings().threads, m_gm->settings().hashMb,
                         !m_watching && !m_gm->isPlayingMode(), this);
    const bool insert = dlg.exec() == QDialog::Accepted && !dlg.solution().isEmpty();
    if (insert && !m_watching && !m_gm->isPlayingMode()) {
        const Game::NodeId oldEnd = m_gm->mainLineEnd();
        const Game::NodeId from = m_game.currentNode();
        Game::NodeId first = -1;
        for (const QString &u : dlg.solution()) {
            const Move m = parseUci(m_game.position(), u);
            if (m.isNull() || !m_game.addMove(m))
                break;
            if (first < 0)
                first = m_game.currentNode();
        }
        if (first >= 0 && m_game.comment(first).isEmpty())
            m_game.setComment(first, dlg.solutionComment());
        m_game.goToNode(from);
        m_gm->afterTreeChange(oldEnd);
        showStatus(tr("The solution was added to the game (step through it with the right arrow key)."), 8000);
    }
    if (wasAnalysing && analysisAllowed())
        m_analysisAction->setChecked(true);
}

// ---------------------------------------------------------------------------
// Training

void MainWindow::fillMateMenu()
{
    m_mateMenu->clear();
    for (int n = 1; n <= 3; ++n)
        m_mateMenu->addAction(Trainer::mateMenuText(n), this, [this, n] { startMateTraining(n); });
    m_mateMenu->addSeparator();
    addPuzzleRatingActions(m_mateMenu);
    m_mateMenu->addAction(tr("&Reset progress..."), this, [this] {
        if (QMessageBox::question(this, tr("Find the mate"),
                                  tr("Mark all puzzles as unsolved and start again with the easiest ones?"))
            == QMessageBox::Yes)
            Trainer::resetMateProgress();
    });
}

void MainWindow::addPuzzleRatingActions(QMenu *menu)
{
    // puzzle rating (Elo of the learner): shown, used to pick puzzles, can be reset
    const int count = training::ratedPuzzleCount();
    QAction *info = menu->addAction(count > 0 ? tr("Your puzzle rating: %1 (%n puzzle(s))", nullptr, count)
                                                    .arg(training::puzzleRating())
                                              : tr("Your puzzle rating: %1 (start value)").arg(training::puzzleRating()));
    info->setEnabled(false);
    QAction *adaptive = menu->addAction(tr("Puzzles &matching my rating"));
    adaptive->setCheckable(true);
    adaptive->setChecked(training::adaptivePuzzles());
    adaptive->setToolTip(tr("On: the next puzzle is about as hard as your rating. Off: the puzzles come "
                            "in order of difficulty."));
    connect(adaptive, &QAction::toggled, this, [](bool on) { training::setAdaptivePuzzles(on); });
    menu->addAction(tr("Reset puzzle &rating..."), this, [this] {
        if (QMessageBox::question(this, tr("Puzzle rating"),
                                  tr("Start the puzzle rating again at 1500? Solved puzzles stay solved."))
            == QMessageBox::Yes)
            training::resetPuzzleRating();
    });
    menu->addSeparator();
}

void MainWindow::fillBoardTrainingMenu()
{
    m_boardTrainingMenu->clear();
    for (int mode = 0; mode < BoardTrainingDialog::ModeCount; ++mode) {
        if (mode == BoardTrainingDialog::Memory || mode == BoardTrainingDialog::ChecksCaptures)
            m_boardTrainingMenu->addSeparator();
        m_boardTrainingMenu->addAction(BoardTrainingDialog::menuText(mode), this, [this, mode] {
            BoardTrainingDialog dialog(BoardTrainingDialog::Mode(mode), m_board->boardTheme(), m_board->pieceSet(),
                                       m_languages->pieceLetters(), this);
            dialog.exec();
        });
    }
    m_boardTrainingMenu->addSeparator();
    m_boardTrainingMenu->addAction(tr("&Reset results..."), this, [this] {
        if (QMessageBox::question(this, tr("Board and memory"), tr("Forget all best times and results?"))
            == QMessageBox::Yes)
            BoardTrainingDialog::resetResults();
    });
}

void MainWindow::fillNotationMenu()
{
    m_notationMenu->clear();
    auto open = [this](int mode) {
        NotationTrainerDialog dialog(NotationTrainerDialog::Mode(mode), m_board->boardTheme(), m_board->pieceSet(),
                                     m_languages->pieceLetters(), this);
        dialog.exec();
    };
    m_notationMenu->addAction(NotationTrainerDialog::menuText(NotationTrainerDialog::Examples), this,
                              [open] { open(NotationTrainerDialog::Examples); });
    m_notationMenu->addAction(tr("The &chapter in the chess school..."), this, [this] {
        QSettings().setValue(QStringLiteral("school/last"), QStringLiteral("readingnotation/-1"));
        m_schoolAction->trigger();
    });
    m_notationMenu->addSeparator();
    for (int mode = NotationTrainerDialog::PlayMove; mode < NotationTrainerDialog::ModeCount; ++mode)
        m_notationMenu->addAction(NotationTrainerDialog::menuText(mode), this, [open, mode] { open(mode); });
    m_notationMenu->addSeparator();
    m_notationMenu->addAction(tr("&Reset results..."), this, [this] {
        if (QMessageBox::question(this, tr("Reading notation"), tr("Forget all best times of the notation drills?"))
            == QMessageBox::Yes)
            NotationTrainerDialog::resetResults();
    });
}

void MainWindow::fillTacticsMenu()
{
    m_tacticsMenu->clear();
    QApplication::setOverrideCursor(Qt::WaitCursor); // the puzzles are read on first use
    m_tacticsMenu->addAction(Trainer::tacticsMenuText(QString()), this, [this] { startTacticsTraining(QString()); });
    int group = -1;
    for (const training::TacticTheme &t : training::tacticThemes()) {
        if (t.group != group) {
            group = t.group;
            addMenuHeading(m_tacticsMenu, training::tacticGroupName(group));
        }
        const QString id = QLatin1String(t.id);
        m_tacticsMenu->addAction(Trainer::tacticsMenuText(id), this, [this, id] { startTacticsTraining(id); });
    }
    QApplication::restoreOverrideCursor();
    m_tacticsMenu->addSeparator();
    {
        const int retry = Trainer::retryCount();
        QAction *a = m_tacticsMenu->addAction(tr("Repeat &mistakes (%n puzzle(s))", nullptr, retry), this,
                                              [this] { startTacticsTraining(QLatin1String(training::RetryTheme)); });
        a->setEnabled(retry > 0);
    }
    addPuzzleRatingActions(m_tacticsMenu);
    m_tacticsMenu->addAction(tr("&Reset progress..."), this, [this] {
        if (QMessageBox::question(this, tr("Tactics"),
                                  tr("Mark all tactics puzzles as unsolved and start again with the easiest ones?"))
            == QMessageBox::Yes)
            Trainer::resetTacticsProgress();
    });
}

void MainWindow::fillOpeningMenu()
{
    m_openingMenu->clear();
    addMenuHeading(m_openingMenu, tr("Repertoire"));
    // White first, then Black, then those for both colours
    QVector<training::Repertoire> list = training::repertoires();
    std::stable_sort(list.begin(), list.end(), [](const training::Repertoire &a, const training::Repertoire &b) {
        return (a.color < 0 ? 2 : a.color) < (b.color < 0 ? 2 : b.color);
    });
    for (const training::Repertoire &r : list) {
        const QString path = r.path;
        // each repertoire: first explained on the board, then practised
        QMenu *sub = m_openingMenu->addMenu(r.name);
        const Color viewColor = r.color == 1 ? Black : White;
        sub->addAction(tr("&Explain and play through"), this,
                       [this, path, viewColor] { showOpening(path, viewColor); });
        sub->addSeparator();
        QVector<Color> colors;
        if (r.color >= 0) {
            const Color c = Color(r.color);
            colors << c;
            sub->addAction(Trainer::openingMenuText(c == White ? tr("&Practise as White") : tr("&Practise as Black"), path, c),
                           this, [this, path, c] { startOpeningTraining(path, c); });
        } else {
            colors << White << Black;
            for (const Color c : { White, Black })
                sub->addAction(Trainer::openingMenuText(c == White ? tr("Practise as &White") : tr("Practise as &Black"), path, c),
                               this, [this, path, c] { startOpeningTraining(path, c); });
        }
        // repertoire from the own mistakes
        for (const Color c : colors) {
            const int total = int(review::items(path, c).size());
            if (total == 0)
                continue;
            const int due = review::dueCount(path, c);
            const QString side = colors.size() > 1 ? (c == White ? tr(" as White") : tr(" as Black")) : QString();
            QAction *a = sub->addAction(tr("Repeat my &mistakes%1 (%2 due, %3 in all)").arg(side).arg(due).arg(total),
                                        this, [this, path, c] { startOpeningReview(path, c); });
            a->setEnabled(due > 0);
            if (due == 0) {
                QDate next;
                for (const review::Item &i : review::items(path, c))
                    if (!next.isValid() || i.due < next)
                        next = i.due;
                a->setToolTip(tr("Next practice on %1.").arg(QLocale(LanguageManager::activeLanguage() == QLatin1String("de") ? QLocale::German : QLocale::English).toString(next, QLocale::ShortFormat)));
            }
            sub->addAction(tr("Forget my mistakes%1").arg(side), this, [this, path, c] {
                if (QMessageBox::question(this, tr("Openings"), tr("Forget the positions noted for practice?"))
                    == QMessageBox::Yes)
                    review::clear(path, c);
            });
        }
        sub->setToolTipsVisible(true);
    }
    QAction *folder = m_openingMenu->addAction(tr("Own repertoires (folder)..."), this, [this] {
        const QString dir = training::repertoireFolder();
        QDir().mkpath(dir);
        if (!QDesktopServices::openUrl(QUrl::fromLocalFile(dir)))
            QMessageBox::information(this, tr("Openings"), tr("Put PGN files with your repertoire (variations "
                                                              "allowed) into the folder %1.")
                                                               .arg(QDir::toNativeSeparators(dir)));
    });
    folder->setToolTip(tr("PGN files with variations in this folder appear here. The tag [Repertoire \"White\"] "
                          "or [Repertoire \"Black\"] says which side it is for."));
    addMenuHeading(m_openingMenu, tr("Opening book"));
    for (const Color c : { White, Black })
        m_openingMenu->addAction(Trainer::openingMenuText(c == White ? tr("Book moves as &White")
                                                                     : tr("Book moves as &Black"),
                                                          QStringLiteral("book"), c),
                                 this, [this, c] { startOpeningTraining(QStringLiteral("book"), c); });
}


void MainWindow::showOpening(const QString &source, Color color)
{
    if (source.isEmpty() || source == QLatin1String("book"))
        return;
    if (m_benchmark && m_benchmark->isRunning()) {
        showStatus(tr("Not possible while the benchmark runs."), 5000);
        return;
    }
    QVector<Game> games;
    QString error;
    if (!mbc::pgn::readFile(source, &games, &error) || games.isEmpty()) {
        QMessageBox::warning(this, tr("Openings"), tr("The repertoire %1 cannot be read. %2")
                                                       .arg(QDir::toNativeSeparators(source), error));
        return;
    }
    // a running training ends without asking (the repertoire is what it trains)
    if (m_trainer->isOnBoard()) {
        if (m_trainer->isRunning())
            toAnalysisBoard();
        m_trainer->stop();
        m_trainingDock->hide();
    } else if (!confirmEndGame(tr("Openings"), tr("Showing the opening ends this game."))) {
        return;
    }
    if (games.size() > 1 && !source.startsWith(QLatin1Char(':'))) {
        // an own file with several games: as a database, like File > Open
        m_board->setFlipped(color == Black);
        openPgnFile(source);
        return;
    }
    QString name = QFileInfo(source).completeBaseName();
    for (const training::Repertoire &r : training::repertoires())
        if (r.path == source)
            name = r.name;
    Game g = games.first();
    notationexplain::localizeComments(&g, LanguageManager::activeLanguage());
    g.setTag(QStringLiteral("White"), QStringLiteral("?"));
    g.setTag(QStringLiteral("Black"), QStringLiteral("?"));
    g.goToStart();
    m_board->setFlipped(color == Black);
    m_board->setAutoQueen(m_gm->settings().autoQueen);
    m_gm->loadGame(g);
    m_explainSource = source;
    m_explainColor = color;
    m_explainSerial = m_gm->gameSerial();
    m_explainer->setOpening(name);
    m_explainDock->show();
    m_explainDock->raise();
    goToStart();
    m_notationDock->show();
    showStatus(tr("%1: step through the moves and variations with the arrow keys or by clicking them. "
                  "Then practise it under Training > Openings.")
                   .arg(name),
               20000);
}

void MainWindow::updateExplainer()
{
    if (!m_explainer || m_explainSerial < 0)
        return;
    if (m_explainSerial != m_gm->gameSerial()) {
        // another game came on the board
        m_explainSerial = -1;
        m_explainer->setEnded();
        m_explainDock->hide();
        return;
    }
    const QString letters = m_languages->pieceLetters();
    QString moves;
    const std::vector<Game::NodeId> &line = m_game.currentLine();
    for (std::size_t i = 1; i < line.size(); ++i) {
        const int ply = m_game.nodePly(line[i]);
        if (ply % 2 == 1)
            moves += QString::number((ply + 1) / 2) + QStringLiteral(". ");
        moves += mbc::localizeSan(m_game.nodeSan(line[i]), letters) + QLatin1Char(' ');
    }
    const Game::NodeId id = m_game.currentNode();
    QString text = mbc::pgn::commentText(m_game.comment(id));
    // the other continuations here: variations the player can click in the notation
    const QVector<Game::NodeId> &next = m_game.children(id);
    if (next.size() > 1) {
        const int ply = m_game.nodePly(next.first());
        const QString number = QString::number((ply + 1) / 2) + (ply % 2 == 1 ? QStringLiteral(". ") : QStringLiteral("... "));
        QStringList others;
        for (int i = 1; i < next.size(); ++i)
            others << number + mbc::localizeSan(m_game.nodeSan(next.at(i)), letters);
        const QString line = tr("Main move: %1. The repertoire also covers %2 (click it in the notation).")
                                 .arg(number + mbc::localizeSan(m_game.nodeSan(next.first()), letters), others.join(QStringLiteral(", ")));
        text += (text.isEmpty() ? QString() : QStringLiteral("\n\n")) + line;
    }
    m_explainer->setPosition(moves.trimmed(), text, id == Game::RootNode, m_game.isAtLineEnd());
}

void MainWindow::startOpeningTraining(const QString &source, Color color)
{
    if (m_benchmark && m_benchmark->isRunning()) {
        showStatus(tr("Not possible while the benchmark runs."), 5000);
        return;
    }
    if (!m_trainer->isOnBoard() && !confirmEndGame(tr("Training"), tr("A training task ends this game.")))
        return;
    GameSettings s;
    Position start;
    QString error;
    const bool ok = m_trainer->prepareOpening(source, color, &s, &start, &error);
    startTraining(s, start, error, ok);
}

void MainWindow::startOpeningReview(const QString &source, Color color)
{
    if (m_benchmark && m_benchmark->isRunning()) {
        showStatus(tr("Not possible while the benchmark runs."), 5000);
        return;
    }
    if (!m_trainer->isOnBoard() && !confirmEndGame(tr("Training"), tr("A training task ends this game.")))
        return;
    GameSettings s;
    Position start;
    QString error;
    const bool ok = m_trainer->prepareOpeningReview(source, color, &s, &start, &error);
    startTraining(s, start, error, ok);
}

void MainWindow::startTacticsTraining(const QString &theme)
{
    if (m_benchmark && m_benchmark->isRunning()) {
        showStatus(tr("Not possible while the benchmark runs."), 5000);
        return;
    }
    if (!m_trainer->isOnBoard() && !confirmEndGame(tr("Training"), tr("A training task ends this game.")))
        return;
    GameSettings s;
    Position start;
    QString error;
    const bool ok = m_trainer->prepareTactics(theme, &s, &start, &error);
    startTraining(s, start, error, ok);
}

bool MainWindow::startTraining(const GameSettings &settings, const Position &start, const QString &error, bool ok)
{
    if (!ok) {
        QMessageBox::warning(this, tr("Training"), error);
        return false;
    }
    if (m_analysisAction->isChecked())
        m_analysisAction->setChecked(false); // no help from an engine
    startGame(settings, start);
    m_trainer->started();
    m_trainingPanel->showHelp(QString());
    showTrainingPanel();
    return true;
}

void MainWindow::showTrainingPanel()
{
    m_trainingDock->show();
    m_trainingDock->raise();
}

void MainWindow::startMateTraining(int moves)
{
    if (m_benchmark && m_benchmark->isRunning()) {
        showStatus(tr("Not possible while the benchmark runs."), 5000);
        return;
    }
    if (!m_trainer->isOnBoard() && !confirmEndGame(tr("Training"), tr("A training task ends this game.")))
        return;
    GameSettings s;
    Position start;
    QString error;
    const bool ok = m_trainer->prepareMate(moves, &s, &start, &error);
    startTraining(s, start, error, ok);
}

void MainWindow::fillResistanceMenu()
{
    m_resistanceMenu->clear();
    const int limit = Trainer::resistanceLimit();
    for (Color c : { White, Black }) {
        const int record = Trainer::resistanceRecord(c, limit);
        const QString name = c == White ? tr("Play as &White") : tr("Play as &Black");
        m_resistanceMenu->addAction(record > 0 ? tr("%1 (record: %n move(s))", nullptr, record).arg(name) : name, this,
                                    [this, c] { startResistanceTraining(c); });
    }
    addMenuHeading(m_resistanceMenu, tr("The game ends below"));
    auto *limits = new QActionGroup(m_resistanceMenu);
    for (int pawns : { 1, 2, 3, 5 }) {
        QAction *a = m_resistanceMenu->addAction(tr("-%n pawn(s)", nullptr, pawns));
        a->setCheckable(true);
        a->setChecked(pawns == limit);
        limits->addAction(a);
        connect(a, &QAction::triggered, this, [pawns] { Trainer::setResistanceLimit(pawns); });
    }
    addMenuHeading(m_resistanceMenu, tr("Engine time per move"));
    auto *times = new QActionGroup(m_resistanceMenu);
    const int seconds = Trainer::resistanceSeconds();
    for (int s : { 1, 2, 5, 10 }) {
        QAction *a = m_resistanceMenu->addAction(tr("%n second(s)", nullptr, s));
        a->setCheckable(true);
        a->setChecked(s == seconds);
        times->addAction(a);
        connect(a, &QAction::triggered, this, [s] { Trainer::setResistanceSeconds(s); });
    }
    m_resistanceMenu->addSeparator();
    m_resistanceMenu->addAction(tr("&Reset records..."), this, [this] {
        if (QMessageBox::question(this, tr("Hold out"), tr("Forget all records?")) == QMessageBox::Yes)
            Trainer::resetResistanceRecords();
    });
}

void MainWindow::startResistanceTraining(Color color)
{
    if (m_benchmark && m_benchmark->isRunning()) {
        showStatus(tr("Not possible while the benchmark runs."), 5000);
        return;
    }
    if (!m_trainer->isOnBoard() && !confirmEndGame(tr("Training"), tr("A training task ends this game.")))
        return;
    GameSettings s;
    Position start;
    QString error;
    const bool ok = m_trainer->prepareResistance(color, &s, &start, &error);
    startTraining(s, start, error, ok);
}

void MainWindow::startEndgameTraining(int type)
{
    if (m_benchmark && m_benchmark->isRunning()) {
        showStatus(tr("Not possible while the benchmark runs."), 5000);
        return;
    }
    if (!m_trainer->isOnBoard() && !confirmEndGame(tr("Training"), tr("A training task ends this game.")))
        return;
    GameSettings s;
    Position start;
    QString error;
    QApplication::setOverrideCursor(Qt::WaitCursor); // the KPK table is computed on first use
    const bool ok = m_trainer->prepareEndgame(type, &s, &start, &error);
    QApplication::restoreOverrideCursor();
    startTraining(s, start, error, ok);
}

void MainWindow::trainingAgain()
{
    if (!m_trainer->isOnBoard() && !confirmEndGame(tr("Training"), tr("A training task ends this game.")))
        return;
    GameSettings s;
    Position start;
    QString error;
    const bool ok = m_trainer->prepareAgain(&s, &start, &error);
    startTraining(s, start, error, ok);
}

void MainWindow::trainingNext()
{
    if (m_trainer->kind() == Trainer::Kind::Mate)
        startMateTraining(m_trainer->mateMoves());
    else if (m_trainer->kind() == Trainer::Kind::Tactics)
        startTacticsTraining(m_trainer->tacticTheme());
    else if (m_trainer->kind() == Trainer::Kind::Endgame)
        startEndgameTraining(m_trainer->endgame());
    else if (m_trainer->kind() == Trainer::Kind::Opening && m_trainer->isReview()
             && review::dueCount(m_trainer->openingSource(), m_trainer->openingColor()) > 0)
        startOpeningReview(m_trainer->openingSource(), m_trainer->openingColor());
    else if (m_trainer->kind() == Trainer::Kind::Opening)
        startOpeningTraining(m_trainer->openingSource(), m_trainer->openingColor());
    else if (m_trainer->kind() == Trainer::Kind::Resistance)
        startResistanceTraining(m_trainer->openingColor());
}

void MainWindow::trainingStop()
{
    if (m_trainer->isRunning())
        toAnalysisBoard();
    m_trainer->stop();
    m_trainingDock->hide();
}

// ---------------------------------------------------------------------------
// DGT e-board

#ifdef MBCHESS_HAVE_DGT
namespace {
QVector<Piece> placementOf(const Position &pos)
{
    QVector<Piece> v(64, NoPiece);
    for (int sq = 0; sq < 64; ++sq)
        v[sq] = pos.pieceAt(sq);
    return v;
}
} // namespace
#endif

void MainWindow::updateDgtIcon()
{
    if (!m_dgtAction)
        return;
    // The check mark and the icon show a connected board; "wanted" alone (switched on, but no
    // board found yet) looks like off, with a tooltip that mbChess waits for the board.
#ifdef MBCHESS_HAVE_DGT
    const bool connected = m_dgt && m_dgt->isConnected();
#else
    const bool connected = false;
#endif
    m_dgtAction->setChecked(connected); // no signal: setDgt() follows only the user's clicks
    m_dgtAction->setIcon(guitheme::toolbarIcon(connected ? QStringLiteral("dgt") : QStringLiteral("dgt-off")));
    m_dgtAction->setToolTip(connected ? tr("DGT board on (Ctrl+D): moves on the board are played here")
                            : dgtWanted() ? tr("No DGT board connected: mbChess uses it as soon as it is "
                                               "plugged in or switched on (Ctrl+D: search now)")
                                          : tr("DGT board off (Ctrl+D)"));
}

bool MainWindow::dgtWanted() const
{
#ifdef MBCHESS_HAVE_DGT
    return dgtsettings::enabled();
#else
    return false;
#endif
}

void MainWindow::setDgt(bool on)
{
#ifdef MBCHESS_HAVE_DGT
    // A click on the unchecked entry while the board is wanted but not there: search again.
    dgtsettings::setEnabled(on);
    m_dgtUserOff = !on;
    if (on) {
        dgtStartupCheck(false);
    } else {
        m_dgtScanner->cancel();
        m_dgt->close();
    }
#else
    if (on) {
        const QSignalBlocker block(m_dgtAction);
        m_dgtAction->setChecked(false);
        QMessageBox::information(this, tr("DGT board"),
                                 tr("This mbChess was built without Qt Serial Port, so it cannot talk to a DGT "
                                    "board. Add \"Qt Serial Port\" to the Qt kit with the Qt Maintenance Tool "
                                    "and build mbChess again (qmake, then build)."));
    }
#endif
    updateDgtIcon();
    updateDgtStatus();
}

bool MainWindow::dgtSearching() const
{
#ifdef MBCHESS_HAVE_DGT
    return m_dgtScanner && m_dgtScanner->isRunning();
#else
    return false;
#endif
}

QStringList MainWindow::dgtPortNames() const
{
    QStringList names;
#ifdef MBCHESS_HAVE_DGT
    for (const dgt::PortInfo &p : dgt::availablePorts())
        names << p.name;
#endif
    return names;
}

bool MainWindow::dgtStartupCheck(bool quiet)
{
#ifdef MBCHESS_HAVE_DGT
    // first the stored port, then "blind" all others (new port, other board)
    if (m_dgt->isOpen() || m_dgtDialogOpen)
        return false;
    const bool want = dgtWanted() || (dgtsettings::autoDetect() && !m_dgtUserOff);
    if (!want)
        return false;
    QVector<dgt::PortInfo> ports;
    const QString stored = dgtsettings::port();
    const QVector<dgt::PortInfo> all = dgt::availablePorts();
    if (!stored.isEmpty()) {
        dgt::PortInfo p;
        p.name = stored;
        for (const dgt::PortInfo &i : all)
            if (i.name == stored)
                p = i;
        ports << p;
    }
    if (stored.isEmpty() || dgtsettings::autoScan())
        for (const dgt::PortInfo &i : all)
            if (i.name != stored)
                ports << i;
    if (ports.isEmpty()) {
        if (dgtWanted()) {
            m_dgtStatus->setText(tr("no board found"));
            m_dgtStatus->setToolTip(tr("No serial port found."));
        }
        return false;
    }
    dgtSearch(ports, quiet);
    return true;
#else
    Q_UNUSED(quiet)
    return false;
#endif
}

#ifdef MBCHESS_HAVE_DGT
void MainWindow::dgtSearch(const QVector<dgt::PortInfo> &ports, bool quiet)
{
    if (m_dgtScanner->isRunning() || ports.isEmpty())
        return;
    m_dgtQuiet = quiet;
    m_dgtFoundPort.clear();
    if (dgtWanted() && !quiet) {
        m_dgtStatus->setText(tr("looking for the board ..."));
        m_dgtStatus->setToolTip(QString());
    }
    updateDgtStatus();
    m_dgtScanner->scan(ports);
}

void MainWindow::dgtSearchFinished()
{
    if (m_dgtDialogOpen || m_dgt->isOpen())
        return;
    const bool want = dgtWanted() || (dgtsettings::autoDetect() && !m_dgtUserOff);
    if (!m_dgtFoundPort.isEmpty() && want) {
        const int orientation = dgtsettings::orientation();
        m_dgt->setAutoFlip(orientation == 0);
        if (orientation != 0)
            m_dgt->setFlipped(orientation == 2);
        QString error;
        if (m_dgt->open(m_dgtFoundPort, &error)) {
            dgtsettings::setPort(m_dgtFoundPort);
            dgtsettings::setEnabled(true);
            updateDgtIcon();
            m_dgtStatus->setText(tr("connecting to %1 ...").arg(m_dgtFoundPort));
            m_dgtStatus->setToolTip(QString());
            updateDgtStatus();
            return;
        }
        m_dgtStatus->setText(tr("not connected"));
        m_dgtStatus->setToolTip(error);
        return;
    }
    if (!dgtWanted())
        return;
    m_dgtStatus->setText(tr("no board found"));
    m_dgtStatus->setToolTip(tr("mbChess connects as soon as the board is plugged in or switched on."));
    if (!m_dgtQuiet) {
        const auto answer = QMessageBox::question(
            this, tr("DGT board"),
            tr("No DGT board was found. Is it connected and switched on?\n\nOpen the DGT board settings?"));
        if (answer == QMessageBox::Yes)
            dgtDialog();
    }
}
#endif

void MainWindow::dgtWatch()
{
#ifdef MBCHESS_HAVE_DGT
    const QStringList current = dgtPortNames();
    QStringList added;
    for (const QString &name : current)
        if (!m_dgtKnownPorts.contains(name))
            added << name;
    m_dgtKnownPorts = current;
    if (m_dgt->isOpen() || m_dgtScanner->isRunning() || m_dgtDialogOpen)
        return;
    const bool want = dgtWanted() || (dgtsettings::autoDetect() && !m_dgtUserOff);
    if (!want)
        return;
    QVector<dgt::PortInfo> ports;
    for (const dgt::PortInfo &p : dgt::availablePorts())
        if (added.contains(p.name))
            ports << p;
    // a board that was switched off (Bluetooth: the port stays) is asked again every 6 s
    if (ports.isEmpty() && dgtWanted() && ++m_dgtWatchTicks % 3 == 0 && !dgtsettings::port().isEmpty()) {
        dgt::PortInfo p;
        p.name = dgtsettings::port();
        ports << p;
    }
    dgtSearch(ports, true);
#endif
}

void MainWindow::dgtDialog()
{
#ifdef MBCHESS_HAVE_DGT
    // the dialog probes the ports: free ours
    m_dgtScanner->cancel();
    const bool wasOn = dgtWanted();
    m_dgt->close();
    m_dgtDialogOpen = true;
    DgtDialog dlg(this);
    const bool accepted = dlg.exec() == QDialog::Accepted;
    m_dgtDialogOpen = false;
    const bool on = accepted ? dlg.useBoard() : wasOn;
    m_dgtUserOff = !on;
    dgtsettings::setEnabled(on);
    if (on)
        dgtStartupCheck(false);
    updateDgtIcon();
    updateDgtStatus();
#else
    setDgt(true);
#endif
}

void MainWindow::onDgtBoardChanged()
{
#ifdef MBCHESS_HAVE_DGT
    if (!m_dgt->isConnected())
        return;
    if (!dgtPauseReason().isEmpty()) { // benchmark or engine against engine: the board keeps out
        updateDgtStatus();
        return;
    }
    const QVector<Piece> board = m_dgt->pieces();
    const Position &pos = m_game.position();
    // a move on the board: the position after exactly one legal move
    if (board != placementOf(pos) && m_gm->humanMayMove() && !QApplication::activeModalWidget()) {
        for (const Move &m : pos.legalMoves()) {
            if (placementOf(pos.after(m)) == board) {
                onBoardMove(m);
                return; // updateView() shows the state
            }
        }
    }
#endif
    updateDgtStatus();
}

QString MainWindow::dgtPauseReason() const
{
    if (m_watching || (m_benchmark && m_benchmark->isRunning()))
        return tr("paused while the benchmark runs");
    if (m_gm->settings().engineVsEngine() && !m_gm->isGameOver() && !m_gm->isWaitingForGame())
        return tr("paused: engine against engine");
    return QString();
}

void MainWindow::showStatus(const QString &text, int timeout)
{
    m_statusMessage = text;
    m_statusField->setText(text.isEmpty() ? tr("Ready") : text);
    if (timeout > 0 && !text.isEmpty())
        m_statusTimer->start(timeout);
    else
        m_statusTimer->stop();
}

void MainWindow::updateDgtStatus()
{
    if (!m_dgtStatus)
        return;
    updateDgtIcon(); // connected or not
    // Taking the position needs a connected board, and no benchmark that owns the board.
#ifdef MBCHESS_HAVE_DGT
    const bool boardThere = m_dgt && m_dgt->isConnected() && dgtWanted();
#else
    const bool boardThere = false;
#endif
    m_dgtTakeAction->setEnabled(boardThere && !(m_benchmark && m_benchmark->isRunning()));
    if (!dgtWanted()) {
        m_dgtStatus->hide();
        return;
    }
    m_dgtStatus->show();
#ifdef MBCHESS_HAVE_DGT
    if (!m_dgt || !m_dgt->isConnected())
        return; // "connecting", "looking", "not connected" stay
    QString tip = tr("DGT board on %1").arg(m_dgt->portName());
    if (!m_dgt->version().isEmpty())
        tip += QLatin1Char('\n') + tr("Version %1").arg(m_dgt->version());
    if (m_dgt->isFlipped())
        tip += QLatin1Char('\n') + tr("Black at the connector side");
    const QString paused = dgtPauseReason();
    if (!paused.isEmpty()) {
        m_dgtStatus->setText(paused);
        m_dgtStatus->setToolTip(tip + QLatin1Char('\n')
                                + tr("Moves on the board are ignored until the run is over."));
        return;
    }
    const QVector<Piece> board = m_dgt->pieces();
    const Position &pos = m_game.position();
    const QVector<Piece> game = placementOf(pos);
    if (board == game) {
        m_dgtStatus->setText(tr("\u2713 matches the game"));
        tip += QLatin1Char('\n') + tr("The board matches the game.");
    } else {
        const Game::NodeId node = m_game.currentNode();
        if (node != Game::RootNode && board == placementOf(m_game.nodePosition(m_game.parent(node)))) {
            const QString san = localizeSan(m_game.nodeSan(node), m_languages->pieceLetters());
            m_dgtStatus->setText(tr("please play %1 on the board").arg(san));
        } else {
            int diff = 0;
            for (int sq = 0; sq < 64; ++sq)
                diff += board.at(sq) != game.at(sq);
            m_dgtStatus->setText(tr("the board differs on %n square(s)", nullptr, diff));
            tip += QLatin1Char('\n') + tr("Board: %1").arg(dgt::placementFen(board));
        }
    }
    m_dgtStatus->setToolTip(tip);
#else
    m_dgtStatus->setText(tr("not available"));
#endif
}

void MainWindow::dgtTakePosition()
{
#ifdef MBCHESS_HAVE_DGT
    if (!m_dgt->isConnected()) {
        QMessageBox::information(this, tr("DGT board"), tr("No DGT board is connected (Board > Use the DGT board)."));
        return;
    }
    if (!dgtPauseReason().isEmpty()) {
        QMessageBox::information(this, tr("DGT board"),
                                 tr("The DGT board is paused while a benchmark or an engine-against-engine game "
                                    "runs."));
        return;
    }
    if (!confirmEndGame(tr("Set up position"),
                        tr("If you apply the position of the DGT board, the game is ended. "
                           "With \"Discard\" it goes on.")))
        return;
    Position p;
    const QVector<Piece> board = m_dgt->pieces();
    for (int sq = 0; sq < 64; ++sq)
        p.setPiece(sq, board.at(sq));
    p.setSideToMove(BoardEditorDialog::automaticSideToMove(p));
    p.setCastlingRights(WhiteKingSide | WhiteQueenSide | BlackKingSide | BlackQueenSide);
    BoardEditorDialog dlg(p, m_board->boardTheme(), m_board->pieceSet(), this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    m_gm->usePosition(dlg.position());
#else
    setDgt(true);
#endif
}

void MainWindow::setFenDialog()
{
    if (!confirmEndGame(tr("Set position"), tr("A new position from a FEN ends the game.")))
        return;
    bool ok = false;
    const QString fen = QInputDialog::getText(this, tr("Set position"), tr("FEN:"), QLineEdit::Normal,
                                              m_game.position().toFen(), &ok);
    if (!ok)
        return;
    QString error;
    if (!setPositionFromFen(fen, &error))
        QMessageBox::warning(this, tr("Invalid FEN"), tr("The FEN could not be read:\n%1").arg(error));
}

namespace {
diagram::Style diagramStyle(const BoardWidget *board, bool coordinates)
{
    diagram::Style st;
    st.boardTheme = board->boardTheme();
    st.pieceSet = board->pieceSet();
    st.flipped = board->isFlipped();
    st.coordinates = coordinates;
    return st;
}
} // namespace

void MainWindow::copyDiagram()
{
    const QImage img = diagram::render(m_game.position(), m_game.lastMove(),
                                       diagramStyle(m_board, m_coordinatesAction->isChecked()), 640,
                                       m_game.comment(m_game.currentNode()));
    QGuiApplication::clipboard()->setImage(img);
    statusBar()->showMessage(tr("The diagram is on the clipboard."), 4000);
}

void MainWindow::saveDiagram()
{
    QSettings s;
    const QString dir = s.value(QStringLiteral("files/lastDir"), QDir::homePath()).toString();
    QString file = QFileDialog::getSaveFileName(this, tr("Save diagram"), QDir(dir).filePath(QStringLiteral("diagram.png")),
                                                tr("PNG pictures (*.png)"));
    if (file.isEmpty())
        return;
    if (!file.endsWith(QLatin1String(".png"), Qt::CaseInsensitive))
        file += QLatin1String(".png");
    s.setValue(QStringLiteral("files/lastDir"), QFileInfo(file).absolutePath());
    const QImage img = diagram::render(m_game.position(), m_game.lastMove(),
                                       diagramStyle(m_board, m_coordinatesAction->isChecked()), 800,
                                       m_game.comment(m_game.currentNode()));
    if (!img.save(file, "PNG"))
        QMessageBox::warning(this, tr("Save diagram"), tr("Could not write %1.").arg(QDir::toNativeSeparators(file)));
    else
        statusBar()->showMessage(tr("Diagram saved: %1").arg(QDir::toNativeSeparators(file)), 5000);
}

void MainWindow::exportPdf()
{
    QSettings s;
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Export the game as PDF"));
    auto *form = new QFormLayout(&dlg);
    auto *every = new QSpinBox(&dlg);
    every->setRange(0, 60);
    every->setSpecialValueText(tr("never"));
    every->setValue(s.value(QStringLiteral("pdf/every"), 10).toInt());
    form->addRow(tr("Diagram every n moves:"), every);
    auto *graphics = new QCheckBox(tr("Diagram after comments with arrows or coloured squares"), &dlg);
    graphics->setChecked(s.value(QStringLiteral("pdf/commentDiagrams"), true).toBool());
    form->addRow(graphics);
    auto *final = new QCheckBox(tr("Diagram of the final position"), &dlg);
    final->setChecked(s.value(QStringLiteral("pdf/final"), true).toBool());
    form->addRow(final);
    auto *variations = new QCheckBox(tr("Variations"), &dlg);
    variations->setChecked(s.value(QStringLiteral("pdf/variations"), true).toBool());
    form->addRow(variations);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(buttons);
    if (dlg.exec() != QDialog::Accepted)
        return;
    s.setValue(QStringLiteral("pdf/every"), every->value());
    s.setValue(QStringLiteral("pdf/commentDiagrams"), graphics->isChecked());
    s.setValue(QStringLiteral("pdf/final"), final->isChecked());
    s.setValue(QStringLiteral("pdf/variations"), variations->isChecked());

    const QString white = m_game.tag(QStringLiteral("White")), black = m_game.tag(QStringLiteral("Black"));
    QString name = QStringLiteral("%1-%2.pdf").arg(white.isEmpty() ? QStringLiteral("Weiss") : white,
                                                    black.isEmpty() ? QStringLiteral("Schwarz") : black);
    name.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|,]")), QStringLiteral("_"));
    name.replace(QLatin1Char(' '), QLatin1Char('_'));
    const QString dir = s.value(QStringLiteral("files/lastDir"), QDir::homePath()).toString();
    QString file = QFileDialog::getSaveFileName(this, tr("Export the game as PDF"), QDir(dir).filePath(name),
                                                tr("PDF documents (*.pdf)"));
    if (file.isEmpty())
        return;
    if (!file.endsWith(QLatin1String(".pdf"), Qt::CaseInsensitive))
        file += QLatin1String(".pdf");
    s.setValue(QStringLiteral("files/lastDir"), QFileInfo(file).absolutePath());

    diagram::PdfOptions opt;
    opt.every = every->value();
    opt.commentDiagrams = graphics->isChecked();
    opt.finalDiagram = final->isChecked();
    opt.variations = variations->isChecked();
    opt.pieceLetters = m_languages->pieceLetters();
    QString error;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const bool ok = diagram::exportPdf(m_game, file, diagramStyle(m_board, true), opt, &error);
    QApplication::restoreOverrideCursor();
    if (!ok) {
        QMessageBox::warning(this, tr("Export the game as PDF"),
                             tr("Could not write %1:\n%2").arg(QDir::toNativeSeparators(file), error));
        return;
    }
    statusBar()->showMessage(tr("PDF written: %1").arg(QDir::toNativeSeparators(file)), 5000);
    QDesktopServices::openUrl(QUrl::fromLocalFile(file));
}

void MainWindow::copyFen()
{
    QApplication::clipboard()->setText(m_game.position().toFen());
    showStatus(tr("FEN copied to the clipboard."), 3000);
}

void MainWindow::enterMove()
{
    QString text = m_input->text().trimmed();
    if (text.isEmpty())
        return;
    if (!m_gm->humanMayMove()) {
        if (m_gm->isGameOver() && m_game.currentNode() == m_gm->mainLineEnd())
            showStatus(tr("The game is over."), 3000);
        else if (m_gm->isPlayingMode() && !m_game.isAtLineEnd())
            showStatus(tr("Go to the end of the game to make a move."), 3000);
        else
            showStatus(tr("Please wait, the engine is to move."), 3000);
        return;
    }
    // Accept local piece letters (e.g. German "Sf3") by mapping them to English first.
    const QString local = m_languages->pieceLetters();
    const QString english = QStringLiteral("KQRBN");
    if (local.size() == 5 && text.at(0).isUpper() && local.contains(text.at(0)))
        text[0] = english.at(local.indexOf(text.at(0)));

    Move m = parseSan(m_game.position(), text);
    if (m.isNull())
        m = parseUci(m_game.position(), text);
    if (m.isNull()) {
        showStatus(tr("\"%1\" is not a legal move here.").arg(m_input->text()), 4000);
        return;
    }
    if (m_tutor->isChecking())
        return;
    if (!m_trainer->userMove(m)) {
        updateView();
        return;
    }
    m_input->clear();
    playUserMove(m);
}

void MainWindow::flipBoard()
{
    m_board->setFlipped(!m_board->isFlipped());
}

QString MainWindow::manualFile() const
{
    // Installed by the Windows installer as <program folder>/Handbuch/mbChess-Handbuch.pdf
    // or Manual/mbChess-Manual.pdf; the build copies both next to the program.
    const bool german = m_languages->language() == QLatin1String("de");
    const QStringList bases = german
        ? QStringList{ QStringLiteral("Handbuch/mbChess-Handbuch"), QStringLiteral("Manual/mbChess-Manual") }
        : QStringList{ QStringLiteral("Manual/mbChess-Manual"), QStringLiteral("Handbuch/mbChess-Handbuch") };
    return documentFile(bases, true);
}

QString MainWindow::schoolBookFile() const
{
    // The book of the chess school (tools/school-book), next to the manual of its language
    const bool german = m_languages->language() == QLatin1String("de");
    const QStringList bases = german
        ? QStringList{ QStringLiteral("Handbuch/Lerne-Schach-mit-mbChess"), QStringLiteral("Manual/Learn-Chess-with-mbChess") }
        : QStringList{ QStringLiteral("Manual/Learn-Chess-with-mbChess"), QStringLiteral("Handbuch/Lerne-Schach-mit-mbChess") };
    return documentFile(bases, false);
}

QString MainWindow::documentFile(const QStringList &bases, bool chm) const
{
    // next to the program, and in the folder of the data folders (macOS: Application Support)
    QStringList folders{ QCoreApplication::applicationDirPath(), datafolders::baseFolder() };
#ifdef Q_OS_MACOS
    folders << QCoreApplication::applicationDirPath() + QStringLiteral("/../Resources")
            << QCoreApplication::applicationDirPath() + QStringLiteral("/../../.."); // next to the bundle
#endif
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
    folders << QStringLiteral("/usr/share/doc/mbchess") << QStringLiteral("/usr/share/doc/mbchess-schoolbook");
#endif
#ifdef Q_OS_ANDROID
    folders = QStringList{ datafolders::baseFolder() }; // copied there from the APK at the start
#endif
    QStringList suffixes;
#ifdef Q_OS_WIN
    if (chm)
        suffixes << QStringLiteral(".chm"); // the compiled help comes first on Windows
#else
    Q_UNUSED(chm)
#endif
    suffixes << QStringLiteral(".pdf");
    for (const QString &suffix : suffixes)
        for (const QString &base : bases)
            for (const QString &folder : folders) {
                const QString path = QDir(folder).filePath(base + suffix);
                if (QFileInfo::exists(path))
                    return QDir::cleanPath(path);
                // also directly in the folder (e.g. /usr/share/doc/mbchess/mbChess-Manual.pdf)
                const QString flat = QDir(folder).filePath(QFileInfo(base).fileName() + suffix);
                if (QFileInfo::exists(flat))
                    return QDir::cleanPath(flat);
            }
    return QString();
}

void MainWindow::showManual()
{
    const QString file = manualFile();
    if (file.isEmpty()) {
        QMessageBox::information(this, tr("Manual"),
                                 tr("The manual was not found. It belongs in the folder \"%1\" next to the program.")
                                     .arg(m_languages->language() == QLatin1String("de") ? QStringLiteral("Handbuch")
                                                                                          : QStringLiteral("Manual")));
        return;
    }
#ifdef Q_OS_WIN
    // The .chm goes through the HTML Help API: it keeps a single help window per program and
    // only brings it to the front again, where opening the file would start one hh.exe each time.
    if (file.endsWith(QLatin1String(".chm"), Qt::CaseInsensitive) && htmlhelp::show(file))
        return;
#endif
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(file)))
        QMessageBox::warning(this, tr("Manual"),
                             tr("No program to show \"%1\" was found. Please install a PDF viewer.")
                                 .arg(QDir::toNativeSeparators(file)));
}

void MainWindow::showSchoolBook()
{
    const QString file = schoolBookFile();
    if (file.isEmpty()) {
        QMessageBox::information(this, tr("Learn chess with mbChess"),
                                 tr("The book of the chess school is not installed. It belongs in the folder \"%1\" "
                                    "next to the program (installer: component \"Book\"). The same course is in "
                                    "Training > Chess school.")
                                     .arg(m_languages->language() == QLatin1String("de") ? QStringLiteral("Handbuch")
                                                                                          : QStringLiteral("Manual")));
        return;
    }
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(file)))
        QMessageBox::warning(this, tr("Learn chess with mbChess"),
                             tr("No program to show \"%1\" was found. Please install a PDF viewer.")
                                 .arg(QDir::toNativeSeparators(file)));
}

void MainWindow::showAbout()
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("About mbChess"));

    // Picture on the left, scaled to the height of the text (sharp on HiDPI screens)
    auto *picture = new QLabel(&dialog);
    QPixmap pixmap(QStringLiteral(":/images/about.jpg"));
    const qreal dpr = devicePixelRatioF();
    const int height = 315; // same size as in the installer
    if (!pixmap.isNull()) {
        pixmap = pixmap.scaledToHeight(qRound(height * dpr), Qt::SmoothTransformation);
        pixmap.setDevicePixelRatio(dpr);
        picture->setPixmap(pixmap);
    }
    picture->setFrameShape(QFrame::StyledPanel);

    auto *text = new QLabel(&dialog);
    text->setTextFormat(Qt::RichText);
    text->setWordWrap(true);
    text->setOpenExternalLinks(true);
    text->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    text->setMinimumWidth(300);
    text->setText(tr("<h3>mbChess %1</h3>"
                     "<p>A chess program for Windows 10/11, Linux, macOS, Raspberry Pi and Android.</p>"
                     "<p>&copy; Michael Bergmann 2026</p>"
                     "<p>Licensed under the GNU General Public License, version 3 or later.</p>"
                     "<p>Chess pieces: \"cburnett\" by Colin M.L. Burnett (GPL-2.0-or-later).</p>"
                     "<p>Built with Qt %2.</p>")
                      .arg(tr("%1 \"%2\"", "version number and version name")
                               .arg(QApplication::applicationVersion(), QStringLiteral(MBCHESS_CODENAME)),
                           QString::fromLatin1(qVersion())));
    text->setText(text->text() + QStringLiteral("<p>")
                  + tr("DGT smart board support by kind courtesy of Digital Game Technology, the Netherlands.")
                  + QStringLiteral("</p>"));
    const QString betaText = beta::aboutText();
    if (!betaText.isEmpty())
        text->setText(text->text() + QStringLiteral("<p><b>") + betaText.toHtmlEscaped() + QStringLiteral("</b></p>"));

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);

    auto *right = new QVBoxLayout;
    right->addWidget(text, 1);
    right->addWidget(buttons);
    auto *layout = new QHBoxLayout(&dialog);
    layout->setSpacing(16);
    layout->addWidget(picture, 0, Qt::AlignTop);
    layout->addLayout(right, 1);
    dialog.exec();
}

// Opening book and opening names






void MainWindow::updateBenchmarkActions()
{
    const bool running = m_benchmark->isRunning();
    m_benchmarkStartAction->setEnabled(!running);
    m_benchmarkCancelAction->setEnabled(running);
    m_benchmarkResultsAction->setEnabled(running || !m_benchmark->games().isEmpty());
    // While the benchmark runs the board and the engines belong to it: everything that would
    // start or load another game, or change the engines, is greyed out until it is over.
    for (QAction *action : { m_newGameAction, m_engineVsEngineAction, m_tournamentAction, m_chess960Action,
                             m_gameAnalysisAction, m_openAction, m_setFenAction,
                             m_setupPositionAction, m_mateSearchAction, m_manageEnginesAction }) {
        if (action)
            action->setEnabled(!running);
    }
    updateDatabaseActions();
    updateDgtStatus(); // the DGT board pauses during a benchmark
}


void MainWindow::updateBenchmarkStatus()
{
    if (!m_benchmark->isRunning())
        return;
    const int index = m_benchmark->currentIndex();
    QString text = tr("%1 vs. %2  (%3/%4)")
                       .arg(m_benchmark->currentWhite(), m_benchmark->currentBlack())
                       .arg(index + 1)
                       .arg(m_benchmark->totalGames());
    QString tip = tr("Game %1 of %2: %3 against %4")
                      .arg(index + 1)
                      .arg(m_benchmark->totalGames())
                      .arg(m_benchmark->currentWhite(), m_benchmark->currentBlack());
    const qint64 remaining = m_benchmark->remainingMs();
    if (remaining >= 0) {
        text += QStringLiteral(" \u2013 ") + tr("about %1 left").arg(BenchmarkDialog::durationText(remaining));
        tip += QLatin1Char('\n') + tr("Expected end: about %1").arg(BenchmarkDialog::endTimeText(remaining));
    }
    m_benchmarkProgress->setFormat(text);
    m_benchmarkProgress->setToolTip(tip);
}

void MainWindow::startTournament()
{
    startBenchmarkOrTournament(true);
}

void MainWindow::startBenchmark()
{
    startBenchmarkOrTournament(false);
}

void MainWindow::startBenchmarkOrTournament(bool tournament)
{
    const QString title = tournament ? tr("Engine tournament") : tr("Engine benchmark");
    if (m_benchmark->isRunning())
        return;
    if (enginemanager::engines().size() < 2) {
        QMessageBox::information(this, title,
                                 tournament ? tr("A tournament needs at least two engines (menu Engines > Manage engines).")
                                            : tr("The benchmark needs at least two engines (menu Engines > Manage engines)."));
        return;
    }
    BenchmarkDialog dialog(this, tournament);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const BenchmarkSettings settings = dialog.settings();
    // following the benchmark takes the board: a running game ends (warn first)
    if (settings.followOnBoard
        && !confirmEndGame(title,
                           tournament
                               ? tr("If you follow the tournament on the board, this game is <b>ended</b>: the board "
                                    "shows the tournament games.")
                               : tr("If you follow the benchmark on the board, this game is <b>ended</b>: the board "
                                    "shows the benchmark games from the initial position.")))
        return;
    const QString duration = BenchmarkDialog::durationText(BenchmarkRunner::estimatedMs(settings));
    const QString question = tournament
        ? tr("<p>The tournament plays %1 games and can take a long time: up to about <b>%2</b> "
             "(finished about %3).</p>"
             "<p>The engines use the computer heavily meanwhile. You follow the progress in the status "
             "bar and can cancel the tournament at any time (the button next to the progress bar).</p>"
             "<p><b>While the tournament runs</b> you cannot start a new game, open games, set up a "
             "position, paste a FEN, search for mates, take the position from the DGT board or manage "
             "the engines. These menu items are greyed out until the tournament is finished or "
             "cancelled. The DGT board pauses meanwhile.</p><p>Start the tournament now?</p>")
        : tr("<p>The benchmark plays %1 games and can take a long time: up to about <b>%2</b> "
           "(finished about %3).</p>"
           "<p>The engines use the computer heavily meanwhile. You follow the progress in the status "
           "bar and can cancel the benchmark at any time (menu File > Benchmarks or the button next "
           "to the progress bar).</p>"
           "<p><b>While the benchmark runs</b> you cannot start a new game, open games, set up a "
           "position, paste a FEN, search for mates, take the position from the DGT board or manage "
           "the engines. These menu items are greyed out until the benchmark is finished or "
           "cancelled. The DGT board pauses meanwhile.</p><p>Start the benchmark now?</p>");
    const auto answer = QMessageBox::question(
        this, title,
        question.arg(BenchmarkRunner::gameCount(settings))
            .arg(duration, BenchmarkDialog::endTimeText(BenchmarkRunner::estimatedMs(settings))),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
    if (answer != QMessageBox::Yes)
        return;
    m_benchmark->start(settings);
    if (m_benchmarkFollowAction->isChecked() != settings.followOnBoard)
        m_benchmarkFollowAction->setChecked(settings.followOnBoard); // starts following via toggled()
    else if (settings.followOnBoard)
        startWatching();
    updateBenchmarkActions();
}

void MainWindow::setFollowBenchmark(bool on)
{
    if (on && m_benchmark->isRunning() && !m_watching
        && !confirmEndGame(tr("Engine benchmark"),
                           tr("If you follow the benchmark on the board, this game is <b>ended</b>: the board "
                              "shows the benchmark games from the initial position."))) {
        const QSignalBlocker block(m_benchmarkFollowAction);
        m_benchmarkFollowAction->setChecked(false);
        return;
    }
    QSettings().setValue(QStringLiteral("benchmark/follow"), on);
    if (on && m_benchmark->isRunning())
        startWatching();
    else if (!on)
        stopWatching();
}

void MainWindow::startWatching()
{
    if (m_watching)
        return;
    // The board belongs to the benchmark now: the own game and its engines stop.
    m_gm->stopPlaying();
    m_gm->setSuspended(true); // no moves, no engine, no time forfeits of the own game
    m_watching = true;
    m_watchIndex = -1;
    m_benchmark->setPauseBetweenGames(3000); // time to look at the end of a game
    // clear the board at once: the old game must not stay while the engines start
    m_game.reset();
    m_gm->setGameOver(false);
    m_gm->setEngineLine(QString());
    m_gm->clock()->setTimeControl(TimeControl());
    m_clockWidget->setNames(tr("White"), tr("Black"));
    m_watchTitle = tr("Engine benchmark");
    syncBenchmarkGame();
    updateView();
}

void MainWindow::stopWatching()
{
    if (!m_watching)
        return;
    m_watching = false;
    m_gm->setSuspended(false);
    m_benchmark->setPauseBetweenGames(300);
    m_gm->clock()->stop();
    m_gm->setEngineLine(QString());
    m_gm->clock()->setTimeControl(TimeControl());
    updateView();
}

void MainWindow::syncBenchmarkGame()
{
    if (!m_watching || !m_benchmark->isInGame())
        return;
    const bool newGame = m_benchmark->currentIndex() != m_watchIndex;
    const Game::NodeId oldEnd = m_gm->mainLineEnd();
    const Game::NodeId oldNode = m_game.currentNode();
    const bool following = newGame || oldNode == oldEnd; // the user may look at earlier moves
    const int oldPlies = newGame ? -1 : m_game.plyCount();
    m_game = m_benchmark->currentGame();
    m_game.goToNode(following || !m_game.isValidNode(oldNode) ? m_gm->mainLineEnd() : oldNode);
    if (newGame) {
        m_watchIndex = m_benchmark->currentIndex();
        m_gm->setGameOver(false);
        m_gm->setEngineLine(QString());
        const BenchmarkSettings &s = m_benchmark->settings();
        TimeControl tc;
        tc.baseMs = s.baseMs;
        tc.incrementMs = s.incrementMs;
        m_gm->clock()->setTimeControl(tc);
        m_clockWidget->setNames(m_benchmark->currentWhite(), m_benchmark->currentBlack());
    }
    m_watchTitle = tr("Benchmark game %1 of %2: %3 against %4")
                       .arg(m_benchmark->currentIndex() + 1)
                       .arg(m_benchmark->totalGames())
                       .arg(m_benchmark->currentWhite(), m_benchmark->currentBlack());
    // clocks: the benchmark's own times, the side that thinks counts down
    m_gm->clock()->stop();
    m_gm->clock()->setRemaining(White, m_benchmark->clockMs(0));
    m_gm->clock()->setRemaining(Black, m_benchmark->clockMs(1));
    const int side = m_benchmark->thinkingSide();
    if (side >= 0)
        m_gm->clock()->start(side == 0 ? White : Black);
    if (oldPlies >= 0 && m_game.plyCount() > oldPlies) {
        m_sound->playMove(m_game.nodeSan(m_gm->mainLineEnd()));
        m_gm->setEngineLine(QString());
    }
    updateView();
}

void MainWindow::benchmarkGameFinished(const BenchmarkGame &game)
{
    if (!m_watching)
        return;
    const Game::NodeId oldNode = m_game.currentNode();
    const bool following = oldNode == m_gm->mainLineEnd();
    const int oldPlies = m_game.plyCount();
    m_game = game.game;
    m_game.goToNode(following || !m_game.isValidNode(oldNode) ? m_gm->mainLineEnd() : oldNode);
    if (m_game.plyCount() > oldPlies)
        m_sound->playMove(m_game.nodeSan(m_gm->mainLineEnd()));
    m_gm->clock()->stop();
    m_gm->setGameOver(true, game.reason + QLatin1Char('.'));
    updateView();
    showStatus(tr("%1 against %2: %3 (%4)")
                                 .arg(m_benchmark->settings().engines.at(game.white).name,
                                      m_benchmark->settings().engines.at(game.black).name,
                                      resultToString(game.result), game.reason),
                             8000);
}

void MainWindow::cancelBenchmark()
{
    if (!m_benchmark->isRunning())
        return;
    const auto answer = QMessageBox::question(this, tr("Engine benchmark"),
                                              tr("Cancel the running benchmark? The games played so far are kept."),
                                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer == QMessageBox::Yes)
        m_benchmark->cancel();
}

void MainWindow::showBenchmarkResults()
{
    if (!m_benchmarkWindow)
        m_benchmarkWindow = new BenchmarkWindow(m_benchmark, this);
    m_benchmarkWindow->refresh();
    m_benchmarkWindow->show();
    m_benchmarkWindow->raise();
    m_benchmarkWindow->activateWindow();
}

QString MainWindow::analysisEnginePath() const
{
    const QVector<EngineEntry> engines = enginemanager::engines();
    const QString saved = QSettings().value(QStringLiteral("analysis/engine")).toString();
    for (const EngineEntry &e : engines)
        if (e.path == saved)
            return saved;
    return engines.isEmpty() ? QString() : engines.constFirst().path; // Stockfish first
}

void MainWindow::fillAnalysisEngineMenu()
{
    m_analysisEngineMenu->clear();
    for (QAction *a : m_analysisEngineGroup->actions())
        m_analysisEngineGroup->removeAction(a);
    const QString current = analysisEnginePath();
    for (const EngineEntry &e : enginemanager::engines()) {
        QAction *a = m_analysisEngineMenu->addAction(e.name);
        a->setCheckable(true);
        a->setChecked(e.path == current);
        m_analysisEngineGroup->addAction(a);
        const QString path = e.path;
        connect(a, &QAction::triggered, this, [this, path] {
            QSettings().setValue(QStringLiteral("analysis/engine"), path);
            if (m_analysis->isRunning()) {
                m_analysis->stop();
                updateAnalysis(); // starts the new engine
            }
        });
    }
}

bool MainWindow::analysisAllowed() const
{
    // No help from the analysis while playing a game against an engine or the clock.
    return !m_watching && (!m_gm->isPlayingMode() || m_gm->isGameOver() || m_gm->isWaitingForGame());
}

void MainWindow::setAnalysis(bool on)
{
    if (!on) {
        m_analysis->stop();
        m_analysisNode = -1;
        m_gm->setEngineLine(QString());
        updateView();
        return;
    }
    if (!analysisAllowed()) {
        m_analysisAction->setChecked(false);
        showStatus(m_watching ? tr("No engine analysis while you follow the benchmark.")
                                            : tr("No engine analysis during a game: resign or finish it first."),
                                 8000);
        return;
    }
    if (analysisEnginePath().isEmpty()) {
        m_analysisAction->setChecked(false);
        QMessageBox::information(this, tr("Engine analysis"), tr("There is no engine (menu Engines > Manage engines)."));
        return;
    }
    // A finished game (or none yet) becomes an analysis board: moves add variations.
    if (m_gm->isPlayingMode() || m_gm->isWaitingForGame())
        m_gm->stopPlaying();
    updateView(); // starts the analysis
}

void MainWindow::updateAnalysis()
{
    if (!m_analysisAction || !m_analysisAction->isChecked())
        return;
    if (!analysisAllowed()) {
        m_analysisAction->setChecked(false); // a game was started: setAnalysis(false)
        return;
    }
    const EngineEntry entry = enginemanager::entry(analysisEnginePath());
    m_analysis->start(entry, m_gm->settings().threads, m_gm->settings().hashMb);
    m_analysisNode = m_game.currentNode();
    m_analysis->analyse(m_game.startPosition(), m_game.uciMoves());
}

QString MainWindow::analysisText() const
{
    if (m_analysis->isStarting())
        return tr("Starting the engine...");
    const QVector<EngineAnalysis::Line> &lines = m_analysis->lines();
    const Position &root = m_analysis->position();
    if (lines.isEmpty())
        return root.legalMoves().empty() ? tr("No moves possible in this position.") : tr("Analysing...");
    const QString letters = m_languages->pieceLetters();
    QStringList rows;
    for (const EngineAnalysis::Line &l : lines) {
        if (l.pv.isEmpty())
            continue;
        const int s = l.eval.value;
        QString score = l.eval.mate ? (s > 0 ? QStringLiteral("#%1").arg(s) : QStringLiteral("-#%1").arg(-s))
                                    : QStringLiteral("%1%2").arg(s >= 0 ? QStringLiteral("+") : QString())
                                          .arg(s / 100.0, 0, 'f', 2);
        QStringList moves;
        Position pos = root;
        for (int i = 0; i < l.pv.size() && i < 8; ++i) { // short enough for one row
            const Move m = parseUci(pos, l.pv.at(i));
            if (m.isNull())
                break;
            QString san = localizeSan(toSan(pos, m), letters);
            if (pos.sideToMove() == White)
                san = QStringLiteral("%1.").arg(pos.fullmoveNumber()) + san;
            else if (i == 0)
                san = QStringLiteral("%1...").arg(pos.fullmoveNumber()) + san;
            moves << san;
            pos.makeMove(m);
        }
        rows << QStringLiteral("%1  (%2)  %3").arg(score, tr("depth %1").arg(l.depth), moves.join(QLatin1Char(' ')));
    }
    return rows.join(QLatin1Char('\n'));
}

void MainWindow::onAnalysisUpdated()
{
    if (!m_analysis->isRunning())
        return;
    QString title = tr("Analysis: %1 (%n line(s))", nullptr, m_analysis->effectiveLines())
                        .arg(m_analysis->engineName());
    if (m_analysis->effectiveLines() < m_analysis->multiPv())
        title += QLatin1Char(' ') + tr("- this engine shows only one line");
    if (!m_analysis->lines().isEmpty() && m_analysis->lines().constFirst().nps > 0)
        title += QStringLiteral("  \u00b7  ") + tr("%1 kN/s").arg(m_analysis->lines().constFirst().nps / 1000);
    m_engineTitle->setText(title);
    m_engineOutput->setText(analysisText());
    // The best line's score goes to the move (evaluation graph, PGN), if it is deeper
    // than what is there. Scores from a PGN file without depth are kept.
    const QVector<EngineAnalysis::Line> &lines = m_analysis->lines();
    if (lines.isEmpty() || !lines.constFirst().eval.valid || lines.constFirst().depth < 10)
        return;
    const Game::NodeId node = m_analysisNode;
    if (node < 0 || !m_game.isValidNode(node) || node == Game::RootNode
        || m_game.nodePosition(node).toFen() != m_analysis->position().toFen())
        return;
    const Evaluation old = m_game.evaluation(node);
    if (old.valid && (old.depth == 0 || old.depth >= lines.constFirst().depth))
        return;
    m_game.setEvaluation(node, lines.constFirst().eval);
    m_graph->refresh();
}

// ---------------------------------------------------------------------------
// Game analysis (menu Engines > Analyse game)

void MainWindow::analyseGame()
{
    if (m_gameAnalyzer && m_gameAnalyzer->isRunning())
        return;
    if (!analysisAllowed()) {
        QMessageBox::information(this, tr("Analyse game"),
                                 tr("No game analysis during a game: resign or finish it first."));
        return;
    }
    int plies = 0;
    for (const Game::NodeId id : m_game.mainLine())
        plies += id == Game::RootNode ? 0 : 1;
    if (plies == 0) {
        QMessageBox::information(this, tr("Analyse game"),
                                 tr("There are no moves to analyse. Open a game (File > Open) or play one first."));
        return;
    }
    if (enginemanager::engines().isEmpty()) {
        QMessageBox::information(this, tr("Analyse game"), tr("There is no engine (menu Engines > Manage engines)."));
        return;
    }
    GameAnalysisDialog dialog(analysisEnginePath(), plies, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    GameAnalysisSettings settings = dialog.settings();
    settings.hashMb = m_gm->settings().hashMb;
    settings.save();
    if (m_analysisAction->isChecked())
        m_analysisAction->setChecked(false); // one engine at a time
    if (m_gm->isPlayingMode() || m_gm->isWaitingForGame())
        m_gm->stopPlaying(); // the finished game becomes an analysis board

    if (!m_gameAnalyzer) {
        m_gameAnalyzer = new GameAnalyzer(this);
        connect(m_gameAnalyzer, &GameAnalyzer::errorOccurred, this, [this](const QString &message) {
            QMessageBox::warning(this, tr("Analyse game"), message);
        });
    }
    auto *progress = new QProgressDialog(tr("Analysing the game..."), tr("Cancel"), 0, plies + 1, this);
    progress->setWindowTitle(tr("Analyse game"));
    progress->setWindowModality(Qt::WindowModal);
    progress->setMinimumDuration(0);
    progress->setAttribute(Qt::WA_DeleteOnClose);
    const Game::NodeId startNode = m_game.currentNode();
    const QString letters = m_languages->pieceLetters();
    QMetaObject::Connection c1 = connect(m_gameAnalyzer, &GameAnalyzer::progress, this,
                                         [this, progress](int index, int total, Game::NodeId node) {
        progress->setMaximum(total);
        progress->setValue(index);
        progress->setLabelText(tr("Analysing move %1 of %2...").arg(qMax(1, index)).arg(total - 1));
        if (m_game.isValidNode(node)) {
            m_game.goToNode(node); // the board follows the analysis
            updateView();
        }
    });
    connect(progress, &QProgressDialog::canceled, m_gameAnalyzer, &GameAnalyzer::cancel);
    auto c2 = std::make_shared<QMetaObject::Connection>();
    *c2 = connect(m_gameAnalyzer, &GameAnalyzer::finished, this,
                  [this, progress, c1, c2, startNode, letters](bool cancelled) {
        disconnect(c1);
        disconnect(*c2);
        progress->close();
        if (cancelled) {
            if (m_game.isValidNode(startNode))
                m_game.goToNode(startNode);
            updateView();
            showStatus(tr("Game analysis cancelled."), 5000);
            return;
        }
        GameAnalyzer::SideSummary sum[2];
        QVector<GameAnalyzer::Finding> findings;
        const Game::NodeId oldEnd = m_gm->mainLineEnd();
        m_gameAnalyzer->apply(&m_game, letters, sum, &findings);
        m_game.setTag(QStringLiteral("Annotator"),
                      m_gameAnalyzer->engineName().isEmpty() ? QStringLiteral("mbChess")
                                                             : QStringLiteral("mbChess (%1)").arg(m_gameAnalyzer->engineName()));
        m_gm->afterTreeChange(oldEnd);
        m_game.goToStart();
        updateView();
        m_graph->refresh();
        if (QWidget *dock = m_graph->parentWidget())
            if (auto *d = qobject_cast<QDockWidget *>(dock)) {
                d->show();
                d->raise();
            }
        auto row = [this](const QString &name, const GameAnalyzer::SideSummary &s) {
            if (s.moves == 0)
                return QString();
            return tr("<tr><td><b>%1</b></td><td align=right>%2</td><td align=right>%3</td><td align=right>%4</td>"
                      "<td align=right>%5</td><td align=right>%6 %</td></tr>")
                .arg(name.toHtmlEscaped())
                .arg(s.inaccuracies)
                .arg(s.mistakes)
                .arg(s.blunders)
                .arg(qRound(s.averageLoss))
                .arg(s.accuracy, 0, 'f', 1);
        };
        const QString white = m_game.tag(QStringLiteral("White")).isEmpty() ? tr("White") : m_game.tag(QStringLiteral("White"));
        const QString black = m_game.tag(QStringLiteral("Black")).isEmpty() ? tr("Black") : m_game.tag(QStringLiteral("Black"));
        const QString table = tr("<table cellspacing=6><tr><th></th><th>?!</th><th>?</th><th>?\?</th>"
                                 "<th>%1</th><th>%2</th></tr>")
                                  .arg(tr("Avg. loss (cp)"), tr("Accuracy"))
            + row(white, sum[0]) + row(black, sum[1]) + QStringLiteral("</table>");
        if (m_analysisReport)
            m_analysisReport->close();
        auto *report = new GameAnalysisReport(tr("Analysis of %1 - %2 by %3").arg(white, black, m_gameAnalyzer->engineName()),
                                              table, findings, this);
        report->setAttribute(Qt::WA_DeleteOnClose);
        connect(report, &GameAnalysisReport::nodeRequested, this, [this](Game::NodeId node) {
            if (m_game.isValidNode(node))
                goToNode(node);
        });
        connect(report, &GameAnalysisReport::replayRequested, this, &MainWindow::replayOnSeparateBoard);
        m_analysisReport = report;
        report->show();
    });
    m_gameAnalyzer->start(m_game, settings);
}

void MainWindow::replayOnSeparateBoard(Game::NodeId node)
{
    if (!m_game.isValidNode(node))
        return;
    if (!m_variationBoard) {
        m_variationBoard = new VariationBoard(m_board->boardTheme(), m_board->pieceSet(), m_languages->pieceLetters(), this);
        m_variationBoard->setAttribute(Qt::WA_DeleteOnClose);
    }
    // no help from an engine during a game
    if (analysisAllowed())
        m_variationBoard->setEngine(enginemanager::entry(analysisEnginePath()), GameAnalysisSettings::load().threads,
                                    m_gm->settings().hashMb);
    else
        m_variationBoard->setEngine(EngineEntry(), 1, 16);
    m_variationBoard->showLine(m_game, node, m_board->isFlipped());
}

void MainWindow::tablebaseDialog()
{
    TablebaseDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    showStatus(tr("Endgame tablebases take effect with the next game."), 6000);
}

void MainWindow::manageEngines()
{
    EngineDialog dialog(m_gm->settings().enginePath, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    m_gm->updatePlayerNames();
    showStatus(tr("Changed engine settings take effect with the next game."), 6000);
}



void MainWindow::updateOpeningName()
{
    if (!m_openingLabel)
        return;
    if (!m_openingsLoaded) {
        m_openingsLoaded = true;
        for (const char *f : { "a", "b", "c", "d", "e" }) {
            QFile file(QStringLiteral(":/openings/%1.tsv").arg(QLatin1String(f)));
            if (file.open(QIODevice::ReadOnly))
                m_openings.addTsv(QString::fromUtf8(file.readAll()));
        }
        // German names (tools/translate-openings.py)
        QFile names(QStringLiteral(":/openings/names_de.tsv"));
        if (names.open(QIODevice::ReadOnly)) {
            const QStringList lines = QString::fromUtf8(names.readAll()).split(QLatin1Char('\n'));
            for (const QString &line : lines) {
                const int tab = line.indexOf(QLatin1Char('\t'));
                if (tab > 0)
                    m_openingNamesDe.insert(line.left(tab), line.mid(tab + 1).trimmed());
            }
        }
    }
    if (m_game.startPosition().isChess960()) {
        const int number = Position::chess960Number(m_game.startPosition());
        m_openingLabel->setText(number >= 0 ? tr("Chess960 no. %1").arg(number) : tr("Chess960"));
        m_openingLabel->setToolTip(QString());
        return;
    }
    // the last named position on the way to the current move
    book::Opening opening;
    for (Game::NodeId n = m_game.currentNode(); n != Game::RootNode && !opening.isValid(); n = m_game.parent(n))
        opening = m_openings.find(m_game.nodePosition(n));
    QString name = opening.name;
    if (m_languages->language() == QLatin1String("de"))
        name = m_openingNamesDe.value(name, name);
    m_openingLabel->setText(opening.isValid() ? QStringLiteral("%1  %2").arg(opening.eco, name) : QStringLiteral("\u2013"));
    m_openingLabel->setToolTip(opening.isValid() ? opening.name : QString()); // the international name
}

QString MainWindow::statusText() const
{
    if (m_gm->isWaitingForGame() && mobile::isMobile()) // no keyboard shortcuts on a touch screen
        return tr("No game yet: <a href=\"new\">start a new game</a> or open one.");
    if (m_gm->isWaitingForGame())
        return tr("No game yet: <a href=\"new\">start a new game</a> (%1) or open one.")
            .arg(m_newGameAction->shortcut().toString(QKeySequence::NativeText));
    if (m_gm->isGameOver() && m_game.currentNode() == m_gm->mainLineEnd())
        return QStringLiteral("%1 %2").arg(m_gm->endReason(), resultToString(m_game.result()));
    if (m_watching) {
        QString s = m_watchTitle + QLatin1Char('.');
        if (!m_benchmark->isInGame() || m_benchmark->thinkingSide() < 0)
            s += QLatin1Char(' ') + tr("Starting the engines...");
        if (m_benchmark->isInGame() && m_benchmark->currentOpeningPlies() > 0)
            //: %1 = opening name, %2 = number of moves; the benchmark sets these moves up at once
            s += QLatin1Char(' ') + tr("Set opening: %1 (%2 moves, set up at once).")
                     .arg(m_benchmark->currentOpening())
                     .arg((m_benchmark->currentOpeningPlies() + 1) / 2);
        s += QLatin1Char(' ') + tr("You are watching: moves are not possible (menu File > Benchmarks).");
        return s;
    }
    const GameStatus status = m_game.status();
    if (status != GameStatus::Ongoing)
        return m_gm->statusReason(status);
    const Position &pos = m_game.position();
    const QString side = pos.sideToMove() == White ? tr("White") : tr("Black");
    QString s = pos.inCheck() ? tr("%1 to move, in check.").arg(side) : tr("%1 to move.").arg(side);
    if (m_gm->anyEngineThinking() && m_gm->isSearching())
        s += QLatin1Char(' ') + tr("The engine is thinking...");
    else if (m_gm->anyEngineStarting())
        s += QLatin1Char(' ') + tr("Starting the engine...");
    else if (m_gm->isPondering())
        s += QLatin1Char(' ') + tr("The engine thinks on your time (ponder).");
    if (m_gm->isPlayingMode() && !m_game.isAtLineEnd())
        s += QLatin1Char(' ') + tr("You are looking at an earlier move (End key: back to the game).");
    // Gaviota tables, only for analysis (no help during a game)
    if (!m_gm->isPlayingMode()) {
        const QString tb = tablebases::gaviotaText(pos);
        if (!tb.isEmpty())
            //: %1 = "White mates in 5 moves", "Draw" ...
            s += QLatin1Char(' ') + tr("Tablebase: %1.").arg(tb);
    }
    return s;
}

void MainWindow::showCommentGraphics()
{
    // Coloured squares and arrows of the current move's comment ([%csl], [%cal]), as
    // ChessBase courses have them. Only outside games against the engine.
    m_board->clearMarks();
    m_board->clearOverlays();
    showAnnotations();
}

void MainWindow::showAnnotations()
{
    // Analysis and replay: the comment's graphics; playing and training: what the user
    // drew on this position (not saved).
    const bool temporary = m_gm->isPlayingMode() || (m_trainer && m_trainer->isRunning());
    QString source;
    if (temporary) {
        if (m_tempGraphicsKey == m_game.position().toFen())
            source = m_tempGraphics;
    } else {
        source = m_game.comment(m_game.currentNode());
    }
    m_board->setCommentAnnotations(source);
}

void MainWindow::onAnnotationDrawn(int from, int to, QChar color)
{
    // Right mouse button: in analysis and replay the marks go into the comment of the
    // current move ([%csl]/[%cal], saved with the game); while playing or training they
    // only stay until the position changes.
    if (m_gm->isPlayingMode() || (m_trainer && m_trainer->isRunning())) {
        const QString key = m_game.position().toFen();
        if (m_tempGraphicsKey != key) {
            m_tempGraphicsKey = key;
            m_tempGraphics.clear();
        }
        m_tempGraphics = mbc::pgn::toggleCommentMark(m_tempGraphics, from, to, color);
        showAnnotations();
        return;
    }
    const Game::NodeId id = m_game.currentNode();
    m_game.setComment(id, mbc::pgn::toggleCommentMark(m_game.comment(id), from, to, color));
    updateView();
}

void MainWindow::updateView()
{
    if (!m_board)
        return;

    m_board->setPosition(m_game.position());
    m_board->setLastMove(m_game.lastMove());
    const bool mayMove = m_gm->humanMayMove();
    bool white = mayMove, black = mayMove;
    if (mayMove && m_gm->settings().hasEngine()) {
        white = !m_gm->settings().isEngineSide(White);
        black = !m_gm->settings().isEngineSide(Black);
    }
    m_board->setMovableColors(white, black);
    showCommentGraphics();
    const bool tutorChecking = m_tutor && m_tutor->isChecking();
    if (tutorChecking) { // the move waits for the tutor
        m_board->setPosition(m_game.position().after(m_tutorMove));
        m_board->setLastMove(m_tutorMove);
        m_board->setMovableColors(false, false);
    }

    // Notation and evaluation graph
    m_notation->setPieceLetters(m_languages->pieceLetters());
    m_notation->setEditable(!m_gm->isPlayingMode() && !m_watching);
    // the opening tree helps only outside a game (as the analysis)
    if (m_explorer && !m_explorerDock->isHidden())
        m_explorer->setPosition(analysisAllowed() ? m_game.position() : Position(), m_languages->pieceLetters());
    m_notation->refresh();
    m_graph->refresh();

    // Engine panel
    if (m_analysis->isRunning()) {
        onAnalysisUpdated();
    } else if (m_watching) {
        const int side = m_benchmark->thinkingSide();
        QString title = m_watchTitle;
        if (side >= 0)
            title += QLatin1Char('\n') + tr("Engine: %1")
                         .arg(side == 0 ? m_benchmark->currentWhite() : m_benchmark->currentBlack());
        m_engineTitle->setText(title);
        m_engineOutput->setText(m_gm->engineLine());
    } else if (m_gm->settings().online) {
        const GameSettings &gs = m_gm->settings();
        QString title = tr("Online game against %1").arg(gs.remoteColor == White ? gs.onlineWhite : gs.onlineBlack);
        if (gs.hasEngine())
            title += QLatin1Char('\n') + tr("Engine: %1").arg(m_gm->engineDisplayName(m_gm->engine()));
        m_engineTitle->setText(title);
        m_engineOutput->setText(gs.hasEngine() ? m_gm->engineLine() : QString());
    } else if (m_gm->settings().hasEngine() && !m_gm->settings().opponentName.isEmpty()) {
        const GameSettings &gs = m_gm->settings();
        QString title = gs.opponentElo > 0
            ? tr("Opponent: %1 (about %2 Elo)").arg(gs.opponentName).arg(gs.opponentElo)
            : tr("Opponent: %1").arg(gs.opponentName);
        if (gs.builtinPlayer != GameSettings::NoBuiltin)
            title += QLatin1Char('\n') + tr("Built-in player, no engine");
        else
            title += QLatin1Char('\n') + tr("Engine: %1").arg(m_gm->engine()->name());
        m_engineTitle->setText(title);
        m_engineOutput->setText(gs.builtinPlayer != GameSettings::NoBuiltin ? QString() : m_gm->engineLine());
    } else if (m_gm->settings().hasEngine()) {
        QString title = m_gm->settings().engineVsEngine()
            ? tr("Engine: %1").arg(m_gm->engineDisplayName(m_gm->engineFor(m_game.nodePosition(m_gm->mainLineEnd()).sideToMove())))
            : tr("Engine: %1").arg(m_gm->engine()->name());
        title += QStringLiteral(" (%1, %2)")
                     .arg(NewGameDialog::levelName(m_gm->settings().strengthElo),
                          tr("%n core(s)", nullptr, m_gm->settings().threads));
        m_engineTitle->setText(title);
        m_engineOutput->setText(m_gm->engineLine());
    } else if (m_gm->isWaitingForGame()) {
        m_engineTitle->setText(tr("No game started yet"));
        m_engineOutput->clear();
    } else {
        m_engineTitle->setText(tr("No engine (human against human)"));
        m_engineOutput->clear();
    }

    m_status->setText(statusText());
    updateOpeningName();
    m_fen->setText(QStringLiteral("FEN: ") + m_game.position().toFen());
    m_input->setEnabled(mayMove && !tutorChecking);
    m_moveButton->setEnabled(mayMove && !tutorChecking);
    const bool atStart = m_game.currentNode() == Game::RootNode;
    const bool atEnd = m_game.isAtLineEnd();
    m_takeBackAction->setEnabled(!m_watching && !atStart && atEnd && !(m_gm->settings().engineVsEngine() && m_gm->isPlayingMode())
                                 && !ratedGameActive() && !m_gm->settings().online);
    m_moveNowAction->setEnabled(m_gm->anyEngineThinking());
    m_resignAction->setEnabled(m_online->inGame()
                               || (!m_watching && !m_gm->settings().engineVsEngine() && !m_gm->isGameOver()
                                   && m_game.plyCount() > 0 && m_game.currentNode() == m_gm->mainLineEnd()));
    m_startAction->setEnabled(!atStart);
    m_backAction->setEnabled(!atStart);
    m_forwardAction->setEnabled(!atEnd);
    m_endAction->setEnabled(!atEnd);
    updateAnalysis();
    updateTutor();
    updateDgtStatus();
    updateExplainer();
}
