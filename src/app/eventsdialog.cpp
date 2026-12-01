// SPDX-License-Identifier: GPL-3.0-or-later
#include "eventsdialog.h"
#include "fontutil.h"

#include "languagemanager.h"
#include "players.h"
#include "ratedgame.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDate>
#include <QDialogButtonBox>
#include <QFileInfo>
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

QString pointsText(double p)
{
    const int whole = int(p);
    const bool half = p - whole > 0.25;
    if (whole == 0 && half)
        return QStringLiteral("½");
    return half ? QStringLiteral("%1½").arg(whole) : QString::number(whole);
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
    m_players = new QListWidget(this);
    for (const players::Profile &p : players::all()) {
        auto *i = new QListWidgetItem(tr("%1 (%2 Elo)").arg(p.displayName()).arg(rated::elo(p.id)), m_players);
        i->setData(Qt::UserRole, p.id);
        i->setFlags(i->flags() | Qt::ItemIsUserCheckable);
        i->setCheckState(Qt::Checked);
    }
    m_time = new QComboBox(this);
    fillTimes(m_time, QStringLiteral("events/tournamentTime"));
    m_rated = new QCheckBox(tr("R&ated: the games change the mbChess ratings"), this);
    m_rated->setChecked(s.value(QStringLiteral("events/tournamentRated"), true).toBool());
    m_info = new QLabel(this);
    m_info->setWordWrap(true);

    auto *form = new QFormLayout;
    form->addRow(tr("&Name:"), m_name);
    form->addRow(tr("&System:"), m_system);
    form->addRow(m_roundsLabel, m_rounds);
    form->addRow(tr("&Time control:"), m_time);
    form->addRow(QString(), m_rated);

    auto *buttons = new QDialogButtonBox(this);
    QPushButton *start = buttons->addButton(tr("&Create tournament"), QDialogButtonBox::AcceptRole);
    start->setDefault(true);
    buttons->addButton(QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(new QLabel(tr("&Participants:"), this));
    layout->addWidget(m_players, 1);
    layout->addWidget(m_info);
    layout->addWidget(buttons);
    qobject_cast<QLabel *>(layout->itemAt(1)->widget())->setBuddy(m_players);

    connect(m_system, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &TournamentDialog::updateTexts);
    connect(m_rounds, QOverload<int>::of(&QSpinBox::valueChanged), this, &TournamentDialog::updateTexts);
    connect(m_players, &QListWidget::itemChanged, this, &TournamentDialog::updateTexts);
    resize(480, 520);
    updateTexts();
}

QStringList TournamentDialog::chosenPlayers() const
{
    QStringList ids;
    for (int i = 0; i < m_players->count(); ++i)
        if (m_players->item(i)->checkState() == Qt::Checked)
            ids << m_players->item(i)->data(Qt::UserRole).toString();
    return ids;
}

void TournamentDialog::updateTexts()
{
    const bool swiss = m_system->currentIndex() == 2;
    m_rounds->setVisible(swiss);
    m_roundsLabel->setVisible(swiss);
    const int n = int(chosenPlayers().size());
    if (n < 3) {
        m_info->setText(tr("A tournament needs at least three players (two play a match: Play > Challenge a player)."));
        return;
    }
    if (swiss) {
        const int maxRounds = n % 2 ? n : n - 1;
        const int suggested = qMin(maxRounds, int(qCeil(std::log2(double(n)))) + 1);
        m_info->setText(tr("%1 players: at most %2 rounds without repeated games, %3 rounds are usual. Each round is "
                           "paired when the one before is complete (by points, then rating); with an odd number one "
                           "player gets a bye (one point).")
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
    const QStringList ids = chosenPlayers();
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
    qint64 base, inc;
    timeOf(m_time, &base, &inc);
    const bool swiss = m_system->currentIndex() == 2;
    m_event = events::create(name, swiss ? events::Type::Swiss : events::Type::RoundRobin, ids, m_rated->isChecked(),
                             m_rounds->value(), m_system->currentIndex() == 1, base, inc);
    QDialog::accept();
}

// ---------------------------------------------------------------------------
// EventsDialog

EventsDialog::EventsDialog(QWidget *parent, const QString &selectId)
    : QDialog(parent)
{
    setWindowTitle(tr("Matches and tournaments"));
    m_list = new QListWidget(this);
    m_list->setMinimumWidth(240);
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
    m_table->verticalHeader()->hide();
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_games = new QTableWidget(this);
    m_games->verticalHeader()->hide();
    m_games->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_games->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_games->setSelectionMode(QAbstractItemView::SingleSelection);
    for (QTableWidget *t : { m_table, m_games })
        t->verticalHeader()->setDefaultSectionSize(fontMetrics().height() + 10);
    m_play = new QPushButton(tr("&Play this game"), this);
    m_play->setDefault(true);
    m_result = new QPushButton(tr("&Enter result..."), this);
    m_result->setToolTip(tr("For a game played on a wooden board"));
    m_pgn = new QPushButton(tr("&Open games"), this);
    m_pgn->setToolTip(tr("The finished games of this event as a game database"));
    auto *right = new QWidget(this);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->addWidget(m_title);
    rightLayout->addWidget(m_info);
    rightLayout->addWidget(m_table, 2);
    rightLayout->addWidget(new QLabel(tr("Games:"), this));
    rightLayout->addWidget(m_games, 3);
    auto *gameButtons = new QHBoxLayout;
    gameButtons->addWidget(m_play);
    gameButtons->addWidget(m_result);
    gameButtons->addStretch(1);
    gameButtons->addWidget(m_pgn);
    rightLayout->addLayout(gameButtons);

    auto *splitter = new QSplitter(this);
    splitter->addWidget(left);
    splitter->addWidget(right);
    splitter->setStretchFactor(1, 1);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    QPushButton *playersButton = buttons->addButton(tr("&Players..."), QDialogButtonBox::ResetRole);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(playersButton, &QPushButton::clicked, this, [this] {
        emit managePlayersRequested();
        showDetails(m_list->currentRow());
    });

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(splitter, 1);
    layout->addWidget(buttons);
    resize(900, 600);

    connect(m_list, &QListWidget::currentRowChanged, this, &EventsDialog::showDetails);
    connect(m_games, &QTableWidget::itemSelectionChanged, this, &EventsDialog::updateButtons);
    connect(m_games, &QTableWidget::cellDoubleClicked, this, [this] {
        if (m_play->isEnabled())
            play();
    });
    connect(m_play, &QPushButton::clicked, this, &EventsDialog::play);
    connect(m_result, &QPushButton::clicked, this, &EventsDialog::enterResult);
    connect(m_pgn, &QPushButton::clicked, this, [this] {
        if (m_current.isValid() && QFileInfo::exists(events::pgnFile(m_current.id))) {
            emit openPgnRequested(events::pgnFile(m_current.id));
            accept();
        }
    });
    connect(challenge, &QPushButton::clicked, this, &EventsDialog::newChallenge);
    connect(tournament, &QPushButton::clicked, this, &EventsDialog::newTournament);
    connect(m_remove, &QPushButton::clicked, this, &EventsDialog::removeEvent);
    fillList(selectId);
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
    m_table->clear();
    m_games->clear();
    m_table->setRowCount(0);
    m_games->setRowCount(0);
    if (row < 0 || row >= m_events.size()) {
        m_current = events::Event();
        m_title->setText(tr("No matches or tournaments yet"));
        m_info->setText(tr("\"Challenge...\" starts a game or a match between two players, \"New tournament...\" a "
                           "round robin or a Swiss tournament."));
        updateButtons();
        return;
    }
    m_current = events::load(m_events.at(row).id);
    const events::Event &e = m_current;
    m_title->setText(e.name);
    m_info->setText(tr("%1 · %2 · %3 · %4")
                        .arg(events::typeName(e.type), events::timeControlText(e),
                             e.rated ? tr("rated") : tr("not rated"), events::statusText(e)));

    const QVector<events::Standing> table = events::standings(e);
    if (e.type == events::Type::RoundRobin) {
        // crosstable: rank, name, one column per player, points, Sonneborn-Berger
        const int n = int(table.size());
        m_table->setColumnCount(n + 4);
        QStringList headers{ tr("Rank"), tr("Player") };
        for (int i = 0; i < n; ++i)
            headers << QString::number(i + 1);
        headers << tr("Points") << tr("SB");
        m_table->setHorizontalHeaderLabels(headers);
        m_table->setRowCount(n);
        for (int r = 0; r < n; ++r) {
            const events::Standing &s = table.at(r);
            m_table->setItem(r, 0, item(QString::number(s.rank), Qt::AlignCenter));
            m_table->setItem(r, 1, item(QStringLiteral("%1. %2").arg(r + 1).arg(s.name)));
            for (int c = 0; c < n; ++c)
                m_table->setItem(r, 2 + c, item(events::crossCell(e, s.id, table.at(c).id), Qt::AlignCenter));
            m_table->setItem(r, n + 2, item(pointsText(s.points), Qt::AlignCenter));
            m_table->setItem(r, n + 3, item(QString::number(s.sonneborn, 'f', 2), Qt::AlignCenter));
        }
    } else {
        const bool swiss = e.type == events::Type::Swiss;
        QStringList headers{ tr("Rank"), tr("Player"), tr("Points"), tr("Games") };
        if (swiss)
            headers << tr("Buchholz") << tr("SB");
        headers << tr("mbChess Elo");
        m_table->setColumnCount(int(headers.size()));
        m_table->setHorizontalHeaderLabels(headers);
        m_table->setRowCount(int(table.size()));
        for (int r = 0; r < table.size(); ++r) {
            const events::Standing &s = table.at(r);
            int c = 0;
            m_table->setItem(r, c++, item(QString::number(s.rank), Qt::AlignCenter));
            m_table->setItem(r, c++, item(s.name));
            m_table->setItem(r, c++, item(pointsText(s.points), Qt::AlignCenter));
            m_table->setItem(r, c++, item(QString::number(s.games), Qt::AlignCenter));
            if (swiss) {
                m_table->setItem(r, c++, item(pointsText(s.buchholz), Qt::AlignCenter));
                m_table->setItem(r, c++, item(QString::number(s.sonneborn, 'f', 2), Qt::AlignCenter));
            }
            m_table->setItem(r, c++, item(players::get(s.id).isValid() ? QString::number(rated::elo(s.id)) : QString(),
                                          Qt::AlignCenter));
        }
    }
    m_table->resizeColumnsToContents();
    m_table->horizontalHeader()->setStretchLastSection(false);

    m_games->setColumnCount(5);
    m_games->setHorizontalHeaderLabels({ e.type == events::Type::Match ? tr("Game") : tr("Round"), tr("Board"),
                                         tr("White"), tr("Black"), tr("Result") });
    m_games->setRowCount(int(e.pairings.size()));
    const int open = e.nextOpenPairing();
    for (int i = 0; i < e.pairings.size(); ++i) {
        const events::Pairing &p = e.pairings.at(i);
        m_games->setItem(i, 0, item(QString::number(p.round), Qt::AlignCenter));
        m_games->setItem(i, 1, item(QString::number(p.board), Qt::AlignCenter));
        m_games->setItem(i, 2, item(e.playerName(p.white)));
        m_games->setItem(i, 3, item(p.isBye() ? tr("(bye)") : e.playerName(p.black)));
        QString result = p.isBye() ? tr("1 point") : events::resultText(p.whiteScore);
        if (p.byHand)
            result += QLatin1Char(' ') + tr("(by hand)");
        m_games->setItem(i, 4, item(result, Qt::AlignCenter));
        m_games->item(i, 0)->setData(Qt::UserRole, i);
    }
    m_games->resizeColumnsToContents();
    m_games->horizontalHeader()->setStretchLastSection(true);
    if (open >= 0)
        m_games->selectRow(open);
    if (e.type == events::Type::Swiss && e.pairedRounds < e.rounds)
        m_info->setText(m_info->text() + QLatin1Char('\n')
                        + tr("Round %1 is paired when round %2 is complete.").arg(e.pairedRounds + 1).arg(e.pairedRounds));
    updateButtons();
}

int EventsDialog::selectedPairing() const
{
    const QList<QTableWidgetItem *> sel = m_games->selectedItems();
    if (sel.isEmpty() || !m_current.isValid())
        return -1;
    const int row = sel.constFirst()->row();
    return row >= 0 && row < m_current.pairings.size() ? row : -1;
}

void EventsDialog::updateButtons()
{
    const int i = selectedPairing();
    const bool open = i >= 0 && !m_current.pairings.at(i).played() && !m_current.pairings.at(i).isBye();
    bool known = open;
    if (open)
        known = players::get(m_current.pairings.at(i).white).isValid() && players::get(m_current.pairings.at(i).black).isValid();
    m_play->setEnabled(known);
    m_result->setEnabled(open);
    m_remove->setEnabled(m_current.isValid());
    m_pgn->setEnabled(m_current.isValid() && QFileInfo::exists(events::pgnFile(m_current.id)));
}

void EventsDialog::play()
{
    const int i = selectedPairing();
    if (i < 0)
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
    const QStringList choices{ tr("1-0 (%1 wins)").arg(w), tr("½-½ (draw)"), tr("0-1 (%1 wins)").arg(b) };
    bool ok = false;
    const QString choice = QInputDialog::getItem(this, tr("Enter result"), tr("%1 – %2:").arg(w, b), choices, 0, false, &ok);
    if (!ok)
        return;
    const double score = choice == choices.at(0) ? 1 : choice == choices.at(1) ? 0.5 : 0;
    events::setResult(m_current, i, score, true);
    events::save(m_current);
    fillList(m_current.id);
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
    if (players::count() < 3) {
        if (QMessageBox::question(this, tr("New tournament"),
                                  tr("A tournament needs at least three players. Add players now?"))
            == QMessageBox::Yes)
            emit managePlayersRequested();
        if (players::count() < 3)
            return;
    }
    TournamentDialog dialog(this);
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
