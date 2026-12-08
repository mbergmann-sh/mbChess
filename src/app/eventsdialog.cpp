// SPDX-License-Identifier: GPL-3.0-or-later
#include "eventsdialog.h"
#include "fontutil.h"

#include "languagemanager.h"
#include "players.h"
#include "ratedgame.h"
#include "clubsync.h"
#include "eventexport.h"
#include "rankingdialog.h"
#include "tournamentwidgets.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDate>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QImage>
#include <QMenu>
#include <QSysInfo>
#include <QTabWidget>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QRandomGenerator>
#include <QSettings>
#include <QSpinBox>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace {

void fillTimes(QComboBox *box, const QString &settingsKey)
{
    for (const events::TimeChoice &t : events::timeChoices()) {
        events::Event e;
        e.baseMs = qint64(t.minutes) * 60000;
        e.incrementMs = qint64(t.increment) * 1000;
        box->addItem(events::timeControlText(e));
    }
    box->setCurrentIndex(qBound(0, QSettings().value(settingsKey, 1).toInt(), box->count() - 1));
}

void timeOf(const QComboBox *box, qint64 *base, qint64 *inc)
{
    const events::TimeChoice t = events::timeChoices().value(box->currentIndex());
    *base = qint64(t.minutes) * 60000;
    *inc = qint64(t.increment) * 1000;
}

QString expectedText(int a, int b)
{
    const double e = 1.0 / (1.0 + qPow(10.0, (b - a) / 400.0));
    return QString::number(qRound(e * 100));
}

QTableWidgetItem *item(const QString &text, Qt::Alignment align = Qt::AlignLeft | Qt::AlignVCenter)
{
    auto *i = new QTableWidgetItem(text);
    i->setTextAlignment(int(align));
    i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    return i;
}

bool askAddPlayers(QWidget *parent)
{
    return QMessageBox::question(parent, QCoreApplication::translate("EventsDialog", "Players"),
                                 QCoreApplication::translate("EventsDialog",
                                                             "Games between players need at least two players. "
                                                             "Add players now (File > Players and business card)?"))
        == QMessageBox::Yes;
}

} // namespace

// ---------------------------------------------------------------------------
// ChallengeDialog

ChallengeDialog::ChallengeDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Challenge a player"));
    QSettings s;
    m_player1 = new QComboBox(this);
    m_player2 = new QComboBox(this);
    const QVector<players::Profile> list = players::all();
    for (const players::Profile &p : list) {
        const QString text = tr("%1 (%2 Elo)").arg(p.displayName()).arg(rated::elo(p.id));
        m_player1->addItem(text, p.id);
        m_player2->addItem(text, p.id);
    }
    m_player1->setCurrentIndex(qMax(0, m_player1->findData(players::activeId())));
    const int other = m_player2->findData(s.value(QStringLiteral("events/lastOpponent")).toString());
    m_player2->setCurrentIndex(other >= 0 && other != m_player1->currentIndex() ? other
                               : m_player1->currentIndex() == 0 && list.size() > 1 ? 1 : 0);

    m_game = new QRadioButton(tr("A &game (not rated)"), this);
    m_ratedGame = new QRadioButton(tr("A &rated game: the mbChess ratings of both players change"), this);
    m_match = new QRadioButton(tr("A &match over"), this);
    m_games = new QSpinBox(this);
    m_games->setRange(2, 40);
    m_games->setValue(s.value(QStringLiteral("events/matchGames"), 4).toInt());
    m_games->setSuffix(tr(" games"));
    m_matchRated = new QCheckBox(tr("ra&ted"), this);
    m_matchRated->setChecked(s.value(QStringLiteral("events/matchRated"), false).toBool());
    const int kind = s.value(QStringLiteral("events/challengeKind"), 0).toInt();
    (kind == 1 ? m_ratedGame : kind == 2 ? m_match : m_game)->setChecked(true);
    auto *matchRow = new QHBoxLayout;
    matchRow->addWidget(m_match);
    matchRow->addWidget(m_games);
    matchRow->addWidget(m_matchRated);
    matchRow->addStretch(1);
    auto *kindBox = new QGroupBox(tr("What is played"), this);
    auto *kindLayout = new QVBoxLayout(kindBox);
    kindLayout->addWidget(m_game);
    kindLayout->addWidget(m_ratedGame);
    kindLayout->addLayout(matchRow);

    m_color = new QComboBox(this);
    m_color->addItem(tr("White"));
    m_color->addItem(tr("Black"));
    m_color->addItem(tr("Random"));
    m_color->setCurrentIndex(qBound(0, s.value(QStringLiteral("events/color"), 2).toInt(), 2));
    m_time = new QComboBox(this);
    fillTimes(m_time, QStringLiteral("events/challengeTime"));
    m_info = new QLabel(this);
    m_info->setWordWrap(true);

    auto *form = new QFormLayout;
    form->addRow(tr("&Challenger:"), m_player1);
    form->addRow(tr("&Opponent:"), m_player2);
    form->addRow(tr("Colour of the &challenger (first game):"), m_color);
    form->addRow(tr("&Time control:"), m_time);

    auto *buttons = new QDialogButtonBox(this);
    QPushButton *start = buttons->addButton(tr("&Start"), QDialogButtonBox::AcceptRole);
    start->setDefault(true);
    buttons->addButton(QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(kindBox);
    layout->addWidget(m_info);
    layout->addWidget(buttons);

    for (QComboBox *b : { m_player1, m_player2 })
        connect(b, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ChallengeDialog::updateTexts);
    for (QRadioButton *r : { m_game, m_ratedGame, m_match })
        connect(r, &QRadioButton::toggled, this, &ChallengeDialog::updateTexts);
    connect(m_matchRated, &QCheckBox::toggled, this, &ChallengeDialog::updateTexts);
    updateTexts();
}

void ChallengeDialog::updateTexts()
{
    m_games->setEnabled(m_match->isChecked());
    m_matchRated->setEnabled(m_match->isChecked());
    const QString a = m_player1->currentData().toString(), b = m_player2->currentData().toString();
    if (a == b) {
        m_info->setText(tr("Choose two different players."));
        return;
    }
    const bool rated = m_ratedGame->isChecked() || (m_match->isChecked() && m_matchRated->isChecked());
    const int ea = rated::elo(a), eb = rated::elo(b);
    QString text = tr("%1 has %2 Elo, %3 has %4 Elo.")
                       .arg(players::get(a).displayName())
                       .arg(ea)
                       .arg(players::get(b).displayName())
                       .arg(eb);
    if (rated)
        text += QLatin1Char(' ')
            + tr("Expected score of the challenger: %1 %. Both ratings change after each game.").arg(expectedText(ea, eb));
    text += QLatin1Char(' ') + tr("Both play on this board (or a DGT board); the result can also be entered by hand "
                                  "under Play > Matches and tournaments.");
    m_info->setText(text);
}

void ChallengeDialog::accept()
{
    const QString a = m_player1->currentData().toString(), b = m_player2->currentData().toString();
    if (a == b) {
        QMessageBox::warning(this, windowTitle(), tr("Choose two different players."));
        return;
    }
    QSettings s;
    const int kind = m_ratedGame->isChecked() ? 1 : m_match->isChecked() ? 2 : 0;
    s.setValue(QStringLiteral("events/challengeKind"), kind);
    s.setValue(QStringLiteral("events/matchGames"), m_games->value());
    s.setValue(QStringLiteral("events/matchRated"), m_matchRated->isChecked());
    s.setValue(QStringLiteral("events/color"), m_color->currentIndex());
    s.setValue(QStringLiteral("events/challengeTime"), m_time->currentIndex());
    s.setValue(QStringLiteral("events/lastOpponent"), b);
    qint64 base, inc;
    timeOf(m_time, &base, &inc);
    bool first = m_color->currentIndex() == 0;
    if (m_color->currentIndex() == 2)
        first = QRandomGenerator::global()->bounded(2) == 0;
    const QString na = players::get(a).displayName(), nb = players::get(b).displayName();
    const events::Type type = kind == 2 ? events::Type::Match : events::Type::Game;
    const bool rated = kind == 1 || (kind == 2 && m_matchRated->isChecked());
    const QString name = kind == 2 ? tr("Match %1 – %2").arg(na, nb)
        : kind == 1               ? tr("Rated game %1 – %2").arg(na, nb)
                                  : tr("Game %1 – %2").arg(na, nb);
    m_event = events::create(name, type, { a, b }, rated, kind == 2 ? m_games->value() : 1, false, base, inc, first);
    QDialog::accept();
}

// ---------------------------------------------------------------------------
// TournamentDialog

TournamentDialog::TournamentDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("New tournament"));
    QSettings s;
    m_name = new QLineEdit(this);
    const QLocale locale(LanguageManager::activeLanguage() == QLatin1String("de") ? QLocale::German : QLocale::English);
    m_name->setText(tr("Tournament of %1").arg(locale.toString(QDate::currentDate(), QLocale::ShortFormat)));
    m_site = new QLineEdit(s.value(QStringLiteral("events/site")).toString(), this);
    m_arbiter = new QLineEdit(s.value(QStringLiteral("events/arbiter")).toString(), this);
    m_system = new QComboBox(this);
    m_system->addItem(tr("Round robin (everyone plays everyone once)"));
    m_system->addItem(tr("Double round robin (twice, with colours swapped)"));
    m_system->addItem(tr("Swiss system"));
    m_system->setCurrentIndex(qBound(0, s.value(QStringLiteral("events/system"), 0).toInt(), 2));
    m_rounds = new QSpinBox(this);
    m_rounds->setRange(1, 15);
    m_rounds->setValue(s.value(QStringLiteral("events/swissRounds"), 5).toInt());
    m_roundsLabel = new QLabel(tr("&Rounds:"), this);
    m_roundsLabel->setBuddy(m_rounds);
    m_time = new QComboBox(this);
    fillTimes(m_time, QStringLiteral("events/tournamentTime"));
    m_rating = new QComboBox(this);
    for (events::RatingBase b : { events::RatingBase::Elo, events::RatingBase::Dwz, events::RatingBase::MbChess })
        m_rating->addItem(events::ratingBaseName(b), int(b));
    m_rating->setCurrentIndex(qMax(0, m_rating->findData(s.value(QStringLiteral("events/ratingBase"), 0).toInt())));
    m_rating->setToolTip(tr("Sorts the start list of a Swiss tournament; a missing value is taken from the other "
                            "ratings."));
    m_bye = new QComboBox(this);
    m_bye->addItem(QStringLiteral("1"), 1.0);
    m_bye->addItem(QStringLiteral("½"), 0.5);
    m_bye->setCurrentIndex(qMax(0, m_bye->findData(s.value(QStringLiteral("events/byePoints"), 1.0).toDouble())));
    m_byeLabel = new QLabel(tr("Points for a &bye:"), this);
    m_byeLabel->setBuddy(m_bye);
    m_rated = new QCheckBox(tr("R&ated: games between players of the player management change their mbChess ratings"),
                            this);
    m_rated->setChecked(s.value(QStringLiteral("events/tournamentRated"), true).toBool());
    m_info = new QLabel(this);
    m_info->setWordWrap(true);

    m_participants = new tournament::ParticipantsEditor(this);
    QStringList ids;
    QVector<events::Participant> parts;
    for (const players::Profile &p : players::all()) {
        ids << p.id;
        parts << events::participantOfProfile(p.id);
    }
    m_participants->setDraft(ids, parts);
    connect(m_participants, &tournament::ParticipantsEditor::managePlayersRequested, this,
            &TournamentDialog::managePlayersRequested);
    m_tiebreaks = new tournament::TiebreakEditor(this);

    auto *general = new QWidget(this);
    auto *form = new QFormLayout(general);
    form->addRow(tr("&Name:"), m_name);
    form->addRow(tr("&Town:"), m_site);
    form->addRow(tr("&Arbiter:"), m_arbiter);
    form->addRow(tr("&System:"), m_system);
    form->addRow(m_roundsLabel, m_rounds);
    form->addRow(tr("&Time control:"), m_time);
    form->addRow(tr("Ratin&g:"), m_rating);
    form->addRow(m_byeLabel, m_bye);
    form->addRow(QString(), m_rated);

    auto *tabs = new QTabWidget(this);
    tabs->addTab(general, tr("Tournament"));
    tabs->addTab(m_participants, tr("Participants"));
    tabs->addTab(m_tiebreaks, tr("Tie-breaks"));

    auto *buttons = new QDialogButtonBox(this);
    QPushButton *start = buttons->addButton(tr("&Create tournament"), QDialogButtonBox::AcceptRole);
    start->setDefault(true);
    buttons->addButton(QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(tabs, 1);
    layout->addWidget(m_info);
    layout->addWidget(buttons);

    auto systemChanged = [this] {
        const bool swiss = m_system->currentIndex() == 2;
        m_tiebreaks->setTiebreaks(events::defaultTiebreaks(swiss ? events::Type::Swiss : events::Type::RoundRobin));
        updateTexts();
    };
    connect(m_system, QOverload<int>::of(&QComboBox::currentIndexChanged), this, systemChanged);
    connect(m_rounds, QOverload<int>::of(&QSpinBox::valueChanged), this, &TournamentDialog::updateTexts);
    connect(m_participants, &tournament::ParticipantsEditor::changed, this, &TournamentDialog::updateTexts);
    resize(720, 560);
    systemChanged();
}

void TournamentDialog::updateTexts()
{
    const bool swiss = m_system->currentIndex() == 2;
    m_rounds->setVisible(swiss);
    m_roundsLabel->setVisible(swiss);
    m_bye->setVisible(swiss);
    m_byeLabel->setVisible(swiss);
    const int n = int(m_participants->draftIds().size());
    if (n < 3) {
        m_info->setText(tr("A tournament needs at least three players (two play a match: Play > Challenge a player). "
                           "Add guests or players on the page \"Participants\"."));
        return;
    }
    if (swiss) {
        const int maxRounds = n % 2 ? n : n - 1;
        const int suggested = qMin(maxRounds, int(qCeil(std::log2(double(n)))) + 1);
        m_info->setText(tr("%1 players: at most %2 rounds without repeated games, %3 rounds are usual. Each round is "
                           "paired when the one before is complete (by points, then rating); with an odd number one "
                           "player gets a bye.")
                            .arg(n)
                            .arg(maxRounds)
                            .arg(suggested));
    } else {
        const int rounds = (n % 2 ? n : n - 1) * (m_system->currentIndex() == 1 ? 2 : 1);
        const int games = n * (n - 1) / 2 * (m_system->currentIndex() == 1 ? 2 : 1);
        m_info->setText(tr("%1 players: %2 rounds, %3 games.").arg(n).arg(rounds).arg(games)
                        + (n % 2 ? QLatin1Char(' ') + tr("With an odd number one player is free in each round.")
                                 : QString()));
    }
}

void TournamentDialog::accept()
{
    const QStringList ids = m_participants->draftIds();
    if (ids.size() < 3) {
        QMessageBox::warning(this, windowTitle(), tr("A tournament needs at least three players."));
        return;
    }
    const QString name = m_name->text().trimmed().isEmpty() ? windowTitle() : m_name->text().trimmed();
    QSettings s;
    s.setValue(QStringLiteral("events/system"), m_system->currentIndex());
    s.setValue(QStringLiteral("events/swissRounds"), m_rounds->value());
    s.setValue(QStringLiteral("events/tournamentTime"), m_time->currentIndex());
    s.setValue(QStringLiteral("events/tournamentRated"), m_rated->isChecked());
    s.setValue(QStringLiteral("events/ratingBase"), m_rating->currentData().toInt());
    s.setValue(QStringLiteral("events/byePoints"), m_bye->currentData().toDouble());
    s.setValue(QStringLiteral("events/site"), m_site->text().trimmed());
    s.setValue(QStringLiteral("events/arbiter"), m_arbiter->text().trimmed());
    qint64 base, inc;
    timeOf(m_time, &base, &inc);
    const bool swiss = m_system->currentIndex() == 2;
    // the rating base and the bye points are needed for the first pairing
    events::Event e = events::createWith(name, swiss ? events::Type::Swiss : events::Type::RoundRobin, ids,
                                         m_participants->draftParticipants(), m_rated->isChecked(), m_rounds->value(),
                                         m_system->currentIndex() == 1, base, inc);
    e.ratingBase = events::RatingBase(m_rating->currentData().toInt());
    e.byePoints = m_bye->currentData().toDouble();
    e.site = m_site->text().trimmed();
    e.arbiter = m_arbiter->text().trimmed();
    e.tiebreaks = m_tiebreaks->tiebreaks();
    if (swiss) {
        // sort again by the chosen rating
        QVector<int> order(int(e.players.size()));
        for (int i = 0; i < order.size(); ++i)
            order[i] = i;
        std::stable_sort(order.begin(), order.end(), [&e](int a, int b) {
            const int ra = events::ratingOf(e, e.players.at(a)), rb = events::ratingOf(e, e.players.at(b));
            if (ra != rb)
                return ra > rb;
            return e.names.at(a).compare(e.names.at(b), Qt::CaseInsensitive) < 0;
        });
        QStringList p, n;
        QVector<events::Participant> part;
        for (int i : order) {
            p << e.players.at(i);
            n << e.names.at(i);
            part << e.participants.at(i);
        }
        e.players = p;
        e.names = n;
        e.participants = part;
        events::repairRound(e); // round 1 again, with this start list and these bye points
    }
    m_event = e;
    QDialog::accept();
}

// ---------------------------------------------------------------------------
// EventsDialog

namespace {

enum ExportKind { ExportPdf = 0, ExportRoundPdf, ExportHtml, ExportCsv, ExportTrf, ExportPgn, ExportPng };

} // namespace

EventsDialog::EventsDialog(QWidget *parent, const QString &selectId)
    : QDialog(parent)
{
    setWindowTitle(tr("Matches and tournaments"));
    m_list = new QListWidget(this);
    m_list->setMinimumWidth(220);
    m_list->setWordWrap(true);
    m_list->setTextElideMode(Qt::ElideRight);
    auto *challenge = new QPushButton(tr("&Challenge..."), this);
    auto *tournament = new QPushButton(tr("New &tournament..."), this);
    m_remove = new QPushButton(tr("&Delete"), this);
    auto *left = new QWidget(this);
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->addWidget(m_list, 1);
    auto *leftButtons = new QHBoxLayout;
    leftButtons->addWidget(challenge);
    leftButtons->addWidget(tournament);
    leftLayout->addLayout(leftButtons);
    leftLayout->addWidget(m_remove);

    m_title = new QLabel(this);
    QFont f = m_title->font();
    fontutil::scale(f, 1.3);
    f.setBold(true);
    m_title->setFont(f);
    m_info = new QLabel(this);
    m_info->setWordWrap(true);
    m_table = new QTableWidget(this);
    m_cross = new QTableWidget(this);
    m_games = new QTableWidget(this);
    for (QTableWidget *t : { m_table, m_cross, m_games }) {
        t->verticalHeader()->hide();
        t->setEditTriggers(QAbstractItemView::NoEditTriggers);
        t->verticalHeader()->setDefaultSectionSize(fontMetrics().height() + 10);
    }
    m_games->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_games->setSelectionMode(QAbstractItemView::SingleSelection);
    m_chart = new RankingChart(this);
    m_tabs = new QTabWidget(this);
    m_tabs->addTab(m_table, tr("Standings"));
    m_tabs->addTab(m_cross, tr("Crosstable"));
    m_tabs->addTab(m_chart, tr("Chart"));
    m_tabs->addTab(m_games, tr("Games"));
    m_tabs->setCurrentIndex(qBound(0, QSettings().value(QStringLiteral("events/tab"), 0).toInt(), 3));
    connect(m_tabs, &QTabWidget::currentChanged, this, [](int i) { QSettings().setValue(QStringLiteral("events/tab"), i); });

    m_play = new QPushButton(tr("&Play"), this);
    m_play->setToolTip(tr("Plays the next open game (or the one selected under \"Games\") on this computer, also on a "
                          "DGT board"));
    m_play->setDefault(true);
    m_result = new QPushButton(tr("&Enter result..."), this);
    m_result->setToolTip(tr("For a game played on a wooden board"));
    m_sheet = new QPushButton(tr("&Round sheet..."), this);
    m_sheet->setToolTip(tr("All games of a round: enter results (also forfeits), swap pairings, print the pairing list"));
    m_participants = new QPushButton(tr("P&articipants..."), this);
    m_settings = new QPushButton(tr("&Settings..."), this);
    m_settings->setToolTip(tr("Name, town, arbiter, rating, bye points and tie-breaks"));
    m_export = new QPushButton(tr("E&xport"), this);
    auto *exportMenu = new QMenu(m_export);
    exportMenu->addAction(tr("Report as PDF (standings, table, all rounds)..."), this, [this] { exportAs(ExportPdf); });
    exportMenu->addAction(tr("Pairing list of the current round as PDF..."), this, [this] { exportAs(ExportRoundPdf); });
    exportMenu->addAction(tr("Report as HTML (for a website)..."), this, [this] { exportAs(ExportHtml); });
    exportMenu->addAction(tr("Standings as CSV (spreadsheet)..."), this, [this] { exportAs(ExportCsv); });
    exportMenu->addAction(tr("FIDE tournament report (TRF)..."), this, [this] { exportAs(ExportTrf); });
    exportMenu->addAction(tr("Games as PGN..."), this, [this] { exportAs(ExportPgn); });
    exportMenu->addAction(tr("Chart as PNG..."), this, [this] { exportAs(ExportPng); });
    m_export->setMenu(exportMenu);
    m_pgn = new QPushButton(tr("&Open games"), this);
    m_pgn->setToolTip(tr("The finished games of this event as a game database"));

    auto *right = new QWidget(this);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->addWidget(m_title);
    rightLayout->addWidget(m_info);
    rightLayout->addWidget(m_tabs, 1);
    auto *gameButtons = new QHBoxLayout;
    gameButtons->addWidget(m_play);
    gameButtons->addWidget(m_result);
    gameButtons->addWidget(m_sheet);
    gameButtons->addStretch(1);
    gameButtons->addWidget(m_participants);
    gameButtons->addWidget(m_settings);
    gameButtons->addWidget(m_export);
    gameButtons->addWidget(m_pgn);
    rightLayout->addLayout(gameButtons);

    auto *splitter = new QSplitter(this);
    splitter->addWidget(left);
    splitter->addWidget(right);
    splitter->setStretchFactor(1, 1);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    QPushButton *playersButton = buttons->addButton(tr("Player &management..."), QDialogButtonBox::ResetRole);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(playersButton, &QPushButton::clicked, this, [this] {
        emit managePlayersRequested();
        reload();
    });

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(splitter, 1);
    layout->addWidget(buttons);
    resize(1040, 660);

    connect(m_list, &QListWidget::currentRowChanged, this, &EventsDialog::showDetails);
    connect(m_games, &QTableWidget::itemSelectionChanged, this, &EventsDialog::updateButtons);
    connect(m_games, &QTableWidget::cellDoubleClicked, this, [this] {
        if (m_play->isEnabled())
            play();
    });
    connect(m_play, &QPushButton::clicked, this, &EventsDialog::play);
    connect(m_result, &QPushButton::clicked, this, &EventsDialog::enterResult);
    connect(m_sheet, &QPushButton::clicked, this, &EventsDialog::roundSheet);
    connect(m_participants, &QPushButton::clicked, this, &EventsDialog::editParticipants);
    connect(m_settings, &QPushButton::clicked, this, &EventsDialog::editSettings);
    connect(m_pgn, &QPushButton::clicked, this, [this] {
        if (m_current.isValid() && QFileInfo::exists(events::pgnFile(m_current.id))) {
            emit openPgnRequested(events::pgnFile(m_current.id));
            accept();
        }
    });
    connect(challenge, &QPushButton::clicked, this, &EventsDialog::newChallenge);
    connect(tournament, &QPushButton::clicked, this, &EventsDialog::newTournament);
    connect(m_remove, &QPushButton::clicked, this, &EventsDialog::removeEvent);
    // results from other club computers (club server)
    connect(club::ClubSync::instance(), &club::ClubSync::dataChanged, this, &EventsDialog::reload);
    fillList(selectId);
}

void EventsDialog::reload()
{
    fillList(m_current.id);
}

void EventsDialog::fillList(const QString &selectId)
{
    m_events = events::all();
    const QSignalBlocker block(m_list);
    m_list->clear();
    int select = 0;
    for (int i = 0; i < m_events.size(); ++i) {
        const events::Event &e = m_events.at(i);
        auto *it = new QListWidgetItem(QStringLiteral("%1\n%2 · %3").arg(e.name, events::typeName(e.type), events::statusText(e)),
                                       m_list);
        if (e.finished())
            it->setForeground(m_list->palette().color(QPalette::Disabled, QPalette::Text));
        if (e.id == selectId)
            select = i;
    }
    if (m_events.isEmpty()) {
        m_current = events::Event();
        showDetails(-1);
    } else {
        m_list->setCurrentRow(select);
        showDetails(select);
    }
}

void EventsDialog::showDetails(int row)
{
    for (QTableWidget *t : { m_table, m_cross, m_games }) {
        t->clear();
        t->setRowCount(0);
        t->setColumnCount(0);
    }
    if (row < 0 || row >= m_events.size()) {
        m_current = events::Event();
        m_title->setText(tr("No matches or tournaments yet"));
        m_info->setText(tr("\"Challenge...\" starts a game or a match between two players, \"New tournament...\" a "
                           "round robin or a Swiss tournament, also with guests from other clubs."));
        m_chart->setRows({}, ranking::Criterion::Points, 0);
        updateButtons();
        return;
    }
    m_current = events::load(m_events.at(row).id);
    const events::Event &e = m_current;
    m_title->setText(e.name);
    QStringList facts{ events::typeName(e.type) };
    if (!e.site.isEmpty())
        facts << e.site;
    facts << events::timeControlText(e) << (e.rated ? tr("rated") : tr("not rated")) << events::statusText(e);
    QString info = facts.join(QStringLiteral(" · "));
    if (e.type == events::Type::Swiss && e.pairedRounds < e.rounds)
        info += QLatin1Char('\n') + tr("Round %1 is paired when round %2 is complete.").arg(e.pairedRounds + 1).arg(e.pairedRounds);
    m_info->setText(info);

    const QVector<events::Standing> table = events::standings(e);
    fillStandings(table);
    fillCross(table);
    fillChart(table);
    fillGames();
    updateButtons();
}

void EventsDialog::fillStandings(const QVector<events::Standing> &table)
{
    const events::Event &e = m_current;
    QStringList headers{ tr("Rank"), tr("No."), tr("Player"), tr("Club"), events::ratingBaseName(e.ratingBase), tr("Points"),
                         tr("Games") };
    for (const QString &k : e.tiebreaks)
        headers << events::tiebreakShort(k);
    m_table->setColumnCount(int(headers.size()));
    m_table->setHorizontalHeaderLabels(headers);
    for (int k = 0; k < e.tiebreaks.size(); ++k)
        m_table->horizontalHeaderItem(7 + k)->setToolTip(events::tiebreakName(e.tiebreaks.at(k)) + QStringLiteral(": ")
                                                         + events::tiebreakHelp(e.tiebreaks.at(k)));
    m_table->setRowCount(int(table.size()));
    for (int r = 0; r < table.size(); ++r) {
        const events::Standing &s = table.at(r);
        const events::Participant p = e.participant(s.id);
        int c = 0;
        const int rating = events::ratingOf(e, s.id);
        QString name = p.title.isEmpty() ? s.name : p.title + QLatin1Char(' ') + s.name;
        if (p.withdrawn())
            name += QLatin1Char(' ') + tr("(withdrew)");
        m_table->setItem(r, c++, item(QString::number(s.rank), Qt::AlignCenter));
        m_table->setItem(r, c++, item(QString::number(s.startRank), Qt::AlignCenter));
        m_table->setItem(r, c++, item(name));
        m_table->setItem(r, c++, item(p.club));
        m_table->setItem(r, c++, item(rating > 0 ? QString::number(rating) : QString(), Qt::AlignCenter));
        m_table->setItem(r, c++, item(events::pointsText(s.points), Qt::AlignCenter));
        m_table->setItem(r, c++, item(QString::number(s.games), Qt::AlignCenter));
        for (int k = 0; k < e.tiebreaks.size(); ++k) {
            const QString &key = e.tiebreaks.at(k);
            const double v = s.tiebreaks.value(k);
            const QString text = events::tiebreakIsRating(key) ? (v > 0 || key == QLatin1String("win") || key == QLatin1String("blk")
                                                                      ? QString::number(qRound(v))
                                                                      : QString())
                : key == QLatin1String("sb") ? QString::number(v, 'f', 2)
                                             : events::pointsText(v);
            m_table->setItem(r, c++, item(text, Qt::AlignCenter));
        }
        if (s.rank <= 3 && e.started()) {
            QFont bold = m_table->font();
            bold.setBold(true);
            m_table->item(r, 2)->setFont(bold);
        }
    }
    m_table->resizeColumnsToContents();
    m_table->horizontalHeader()->setStretchLastSection(false);
}

void EventsDialog::fillCross(const QVector<events::Standing> &table)
{
    const events::Event &e = m_current;
    const int n = int(table.size());
    if (e.type == events::Type::Swiss) {
        m_tabs->setTabText(1, tr("Progress table"));
        QStringList headers{ tr("No."), tr("Player") };
        for (int r = 1; r <= e.pairedRounds; ++r)
            headers << tr("Rd %1").arg(r);
        headers << tr("Points") << tr("Rank");
        m_cross->setColumnCount(int(headers.size()));
        m_cross->setHorizontalHeaderLabels(headers);
        m_cross->setRowCount(int(e.players.size()));
        QHash<QString, int> at;
        for (int i = 0; i < n; ++i)
            at.insert(table.at(i).id, i);
        for (int i = 0; i < e.players.size(); ++i) {
            const QString &id = e.players.at(i);
            const events::Standing &s = table.at(at.value(id));
            int c = 0;
            m_cross->setItem(i, c++, item(QString::number(i + 1), Qt::AlignCenter));
            m_cross->setItem(i, c++, item(e.playerName(id)));
            for (int r = 1; r <= e.pairedRounds; ++r) {
                QString text = events::swissCell(e, id, r);
                if (!text.isEmpty() && r - 1 < s.afterRound.size())
                    text += QStringLiteral("  (%1)").arg(events::pointsText(s.afterRound.at(r - 1)));
                m_cross->setItem(i, c++, item(text, Qt::AlignCenter));
            }
            m_cross->setItem(i, c++, item(events::pointsText(s.points), Qt::AlignCenter));
            m_cross->setItem(i, c++, item(QString::number(s.rank), Qt::AlignCenter));
        }
        m_cross->setToolTip(tr("Start number of the opponent, w = White, b = Black, result; F = bye, P = pause; "
                               "points after the round in brackets"));
    } else {
        m_tabs->setTabText(1, tr("Crosstable"));
        m_cross->setToolTip(QString());
        m_cross->setColumnCount(n + 3);
        QStringList headers{ tr("Rank"), tr("Player") };
        for (int i = 0; i < n; ++i)
            headers << QString::number(i + 1);
        headers << tr("Points");
        m_cross->setHorizontalHeaderLabels(headers);
        m_cross->setRowCount(n);
        for (int r = 0; r < n; ++r) {
            const events::Standing &s = table.at(r);
            m_cross->setItem(r, 0, item(QString::number(s.rank), Qt::AlignCenter));
            m_cross->setItem(r, 1, item(QStringLiteral("%1. %2").arg(r + 1).arg(s.name)));
            for (int c = 0; c < n; ++c)
                m_cross->setItem(r, 2 + c, item(events::crossCell(e, s.id, table.at(c).id), Qt::AlignCenter));
            m_cross->setItem(r, n + 2, item(events::pointsText(s.points), Qt::AlignCenter));
        }
    }
    m_cross->resizeColumnsToContents();
}

void EventsDialog::fillChart(const QVector<events::Standing> &table)
{
    // the bar chart of the ranking list (rankingdialog.h): points as won and drawn games;
    // points without a game (bye, forfeit) count as wins and draws there
    QVector<ranking::Row> rows;
    for (const events::Standing &s : table) {
        ranking::Row row;
        row.entry.id = s.id;
        row.entry.name = s.name;
        const events::Participant p = m_current.participant(s.id);
        row.entry.club = p.club;
        row.entry.officialElo = p.elo > 0 ? p.elo : p.dwz;
        row.entry.rating = p.mbchessElo;
        row.entry.active = players::get(s.id).isValid() && s.id == players::activeId();
        const double extra = s.points - (s.wins + 0.5 * s.draws);
        const int extraWins = int(extra + 1e-9);
        const int extraDraws = extra - extraWins > 0.25 ? 1 : 0;
        row.entry.vsPlayers.wins = s.wins + extraWins;
        row.entry.vsPlayers.draws = s.draws + extraDraws;
        row.entry.vsPlayers.losses = s.losses;
        row.value = s.points;
        row.ranked = true;
        row.rank = s.rank;
        rows << row;
    }
    m_chart->setRows(rows, ranking::Criterion::Points, 0);
}

void EventsDialog::fillGames()
{
    const events::Event &e = m_current;
    m_games->setColumnCount(6);
    m_games->setHorizontalHeaderLabels({ e.type == events::Type::Match ? tr("Game") : tr("Round"), tr("Board"), tr("White"),
                                         tr("Black"), tr("Result"), tr("Note") });
    m_games->setRowCount(int(e.pairings.size()));
    const int open = e.nextOpenPairing();
    for (int i = 0; i < e.pairings.size(); ++i) {
        const events::Pairing &p = e.pairings.at(i);
        m_games->setItem(i, 0, item(QString::number(p.round), Qt::AlignCenter));
        m_games->setItem(i, 1, item(QString::number(p.board), Qt::AlignCenter));
        m_games->setItem(i, 2, item(e.playerName(p.white)));
        m_games->setItem(i, 3, item(p.isBye() ? (p.absent ? tr("(pause)") : tr("(bye)")) : e.playerName(p.black)));
        m_games->setItem(i, 4, item(events::resultText(p), Qt::AlignCenter));
        QString note;
        if (!p.played() && !p.playingOn.isEmpty())
            note = tr("being played on %1").arg(p.playingOn);
        else if (p.played() && p.isForfeit())
            note = tr("forfeit");
        else if (p.played() && p.byHand && !p.isBye())
            note = tr("by hand");
        m_games->setItem(i, 5, item(note));
    }
    m_games->resizeColumnsToContents();
    m_games->horizontalHeader()->setStretchLastSection(true);
    if (open >= 0)
        m_games->selectRow(open);
}

int EventsDialog::selectedPairing() const
{
    if (!m_current.isValid())
        return -1;
    const QList<QTableWidgetItem *> sel = m_games->selectedItems();
    if (sel.isEmpty())
        return m_current.nextOpenPairing();
    const int row = sel.constFirst()->row();
    return row >= 0 && row < m_current.pairings.size() ? row : -1;
}

void EventsDialog::updateButtons()
{
    const int i = selectedPairing();
    const bool open = i >= 0 && !m_current.pairings.at(i).played() && !m_current.pairings.at(i).isBye();
    const bool tournament = m_current.isTournament();
    m_play->setEnabled(open);
    m_result->setEnabled(open);
    m_sheet->setEnabled(tournament);
    m_participants->setEnabled(tournament);
    m_settings->setEnabled(m_current.isValid());
    m_export->setEnabled(m_current.isValid());
    m_remove->setEnabled(m_current.isValid());
    m_pgn->setEnabled(m_current.isValid() && QFileInfo::exists(events::pgnFile(m_current.id)));
    for (int t = 1; t <= 2; ++t)
        m_tabs->setTabEnabled(t, tournament || m_current.type == events::Type::Match);
}

void EventsDialog::play()
{
    const int i = selectedPairing();
    if (i < 0)
        return;
    const events::Pairing &p = m_current.pairings.at(i);
    if (p.played() || p.isBye())
        return;
    if (!p.playingOn.isEmpty() && p.playingOn != QSysInfo::machineHostName()
        && QMessageBox::question(this, windowTitle(),
                                 tr("This game is being played on %1 already. Play it here anyway?").arg(p.playingOn))
            != QMessageBox::Yes)
        return;
    m_playEvent = m_current.id;
    m_playPairing = i;
    accept();
}

void EventsDialog::enterResult()
{
    const int i = selectedPairing();
    if (i < 0)
        return;
    const events::Pairing p = m_current.pairings.at(i);
    const QString w = m_current.playerName(p.white), b = m_current.playerName(p.black);
    const QStringList choices{ tr("1-0 (%1 wins)").arg(w), tr("½-½ (draw)"), tr("0-1 (%1 wins)").arg(b),
                               tr("+:- (%1 wins by forfeit)").arg(w), tr("-:+ (%1 wins by forfeit)").arg(b),
                               tr("-:- (both lose by forfeit)") };
    bool ok = false;
    const QString choice = QInputDialog::getItem(this, tr("Enter result"), tr("%1 – %2:").arg(w, b), choices, 0, false, &ok);
    if (!ok)
        return;
    const int k = int(choices.indexOf(choice));
    const double score = k == 0 ? 1 : k == 1 ? 0.5 : 0;
    const events::Forfeit f = k == 3 ? events::Forfeit::WhiteWins
        : k == 4                     ? events::Forfeit::BlackWins
        : k == 5                     ? events::Forfeit::Both
                                     : events::Forfeit::None;
    events::setResult(m_current, i, score, true, f);
    events::save(m_current);
    fillList(m_current.id);
}

void EventsDialog::roundSheet()
{
    if (!m_current.isTournament())
        return;
    tournament::RoundSheetDialog dialog(m_current, m_current.currentRound(), this);
    const int result = dialog.exec();
    fillList(m_current.id);
    if (result == QDialog::Accepted && dialog.pairingToPlay() >= 0) {
        m_playEvent = m_current.id;
        m_playPairing = dialog.pairingToPlay();
        accept();
    }
}

void EventsDialog::editParticipants()
{
    if (!m_current.isTournament())
        return;
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Participants – %1").arg(m_current.name));
    auto *editor = new tournament::ParticipantsEditor(&dialog);
    editor->setEvent(m_current);
    connect(editor, &tournament::ParticipantsEditor::managePlayersRequested, this, &EventsDialog::managePlayersRequested);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    auto *layout = new QVBoxLayout(&dialog);
    layout->addWidget(editor, 1);
    layout->addWidget(buttons);
    dialog.resize(760, 480);
    if (dialog.exec() != QDialog::Accepted)
        return;
    events::save(editor->event());
    fillList(m_current.id);
}

void EventsDialog::editSettings()
{
    if (!m_current.isValid())
        return;
    tournament::TournamentSettingsDialog dialog(m_current, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    events::save(dialog.event());
    fillList(m_current.id);
}

void EventsDialog::exportAs(int kind)
{
    if (!m_current.isValid())
        return;
    const events::Event &e = m_current;
    const QString base = tournament::exportFolder() + QLatin1Char('/') + tournament::safeFileName(e.name);
    QString file, filter;
    switch (kind) {
    case ExportPdf: file = base + QStringLiteral(".pdf"); filter = tr("PDF (*.pdf)"); break;
    case ExportRoundPdf:
        file = base + QStringLiteral(" - ") + tr("Round %1").arg(e.currentRound()) + QStringLiteral(".pdf");
        filter = tr("PDF (*.pdf)");
        break;
    case ExportHtml: file = base + QStringLiteral(".html"); filter = tr("HTML (*.html)"); break;
    case ExportCsv: file = base + QStringLiteral(".csv"); filter = tr("CSV (*.csv)"); break;
    case ExportTrf: file = base + QStringLiteral(".trf"); filter = tr("TRF (*.trf *.txt)"); break;
    case ExportPgn: file = base + QStringLiteral(".pgn"); filter = tr("PGN (*.pgn)"); break;
    case ExportPng: file = base + QStringLiteral(".png"); filter = tr("PNG (*.png)"); break;
    default: return;
    }
    if (kind == ExportPgn && !QFileInfo::exists(events::pgnFile(e.id))) {
        QMessageBox::information(this, tr("Export"), tr("No game of this event has been played on the board yet."));
        return;
    }
    file = QFileDialog::getSaveFileName(this, tr("Export"), file, filter);
    if (file.isEmpty())
        return;
    tournament::setExportFolder(file);
    bool ok = false;
    switch (kind) {
    case ExportPdf:
        ok = events::writePdf(events::htmlReport(e), file, e.type == events::Type::Swiss && e.pairedRounds > 7);
        break;
    case ExportRoundPdf: ok = events::writePdf(events::roundHtml(e, e.currentRound()), file); break;
    case ExportHtml: ok = events::writeText(events::htmlReport(e), file); break;
    case ExportCsv: ok = events::writeText(events::standingsCsv(e), file, true); break;
    case ExportTrf: ok = events::writeText(events::trf(e), file); break;
    case ExportPgn:
        QFile::remove(file);
        ok = QFile::copy(events::pgnFile(e.id), file);
        break;
    case ExportPng: {
        const QImage image = m_chart->renderImage(e.name, events::statusText(e), 1200);
        ok = image.save(file, "PNG");
        break;
    }
    default: break;
    }
    if (!ok)
        QMessageBox::warning(this, tr("Export"), tr("Cannot write %1.").arg(QDir::toNativeSeparators(file)));
}

void EventsDialog::newChallenge()
{
    if (players::count() < 2) {
        if (askAddPlayers(this))
            emit managePlayersRequested();
        if (players::count() < 2)
            return;
    }
    ChallengeDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const events::Event e = dialog.createdEvent();
    events::save(e);
    fillList(e.id);
}

void EventsDialog::newTournament()
{
    TournamentDialog dialog(this);
    connect(&dialog, &TournamentDialog::managePlayersRequested, this, &EventsDialog::managePlayersRequested);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const events::Event e = dialog.createdEvent();
    events::save(e);
    fillList(e.id);
}

void EventsDialog::removeEvent()
{
    if (!m_current.isValid())
        return;
    if (QMessageBox::question(this, windowTitle(),
                              tr("Delete \"%1\" with its games? Ratings and statistics stay as they are.")
                                  .arg(m_current.name))
        != QMessageBox::Yes)
        return;
    events::remove(m_current.id);
    fillList(QString());
}
