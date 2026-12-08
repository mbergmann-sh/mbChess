// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - dialogs for games between players (events.h):
// ChallengeDialog   menu Play > Challenge a player: a game, a rated game or a match
// TournamentDialog  a new tournament: round robin (single/double) or Swiss system with
//                   participants (players and guests), rating, tie-breaks
// EventsDialog      menu Play > Matches and tournaments: all events with standings,
//                   crosstable or progress table, chart and the games of each round;
//                   play a game (also on a DGT board), enter results on the round
//                   sheet, participants, settings, export (PDF, HTML, CSV, TRF, PGN, PNG).
#pragma once

#include "events.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QRadioButton;
class QSpinBox;
class QTableWidget;
class QTabWidget;
class RankingChart;

namespace tournament {
class ParticipantsEditor;
class TiebreakEditor;
}

class ChallengeDialog : public QDialog
{
    Q_OBJECT
public:
    explicit ChallengeDialog(QWidget *parent = nullptr);
    events::Event createdEvent() const { return m_event; }

protected:
    void accept() override;

private:
    void updateTexts();

    QComboBox *m_player1;
    QComboBox *m_player2;
    QRadioButton *m_game;
    QRadioButton *m_ratedGame;
    QRadioButton *m_match;
    QSpinBox *m_games;
    QCheckBox *m_matchRated;
    QComboBox *m_color;
    QComboBox *m_time;
    QLabel *m_info;
    events::Event m_event;
};

class TournamentDialog : public QDialog
{
    Q_OBJECT
public:
    explicit TournamentDialog(QWidget *parent = nullptr);
    events::Event createdEvent() const { return m_event; }

signals:
    void managePlayersRequested();

protected:
    void accept() override;

private:
    void updateTexts();

    QLineEdit *m_name;
    QLineEdit *m_site;
    QLineEdit *m_arbiter;
    QComboBox *m_system;
    QSpinBox *m_rounds;
    QLabel *m_roundsLabel;
    QComboBox *m_time;
    QComboBox *m_rating;
    QComboBox *m_bye;
    QLabel *m_byeLabel;
    QCheckBox *m_rated;
    tournament::ParticipantsEditor *m_participants;
    tournament::TiebreakEditor *m_tiebreaks;
    QLabel *m_info;
    events::Event m_event;
};

class EventsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit EventsDialog(QWidget *parent = nullptr, const QString &selectId = QString());
    // After exec() == Accepted: the game to play
    QString eventToPlay() const { return m_playEvent; }
    int pairingToPlay() const { return m_playPairing; }

signals:
    void openPgnRequested(const QString &file);
    void managePlayersRequested();

private:
    void fillList(const QString &selectId);
    void showDetails(int row);
    void fillStandings(const QVector<events::Standing> &table);
    void fillCross(const QVector<events::Standing> &table);
    void fillChart(const QVector<events::Standing> &table);
    void fillGames();
    void updateButtons();
    int selectedPairing() const;
    void play();
    void enterResult();
    void roundSheet();
    void editParticipants();
    void editSettings();
    void exportAs(int kind);
    void newChallenge();
    void newTournament();
    void removeEvent();
    void reload();

    QVector<events::Event> m_events;
    events::Event m_current;
    QListWidget *m_list;
    QLabel *m_title;
    QLabel *m_info;
    QTabWidget *m_tabs;
    QTableWidget *m_table;     // standings
    QTableWidget *m_cross;     // crosstable (round robin) or progress table (Swiss)
    RankingChart *m_chart;
    QTableWidget *m_games;     // all pairings
    QPushButton *m_play;
    QPushButton *m_result;
    QPushButton *m_sheet;
    QPushButton *m_participants;
    QPushButton *m_settings;
    QPushButton *m_export;
    QPushButton *m_pgn;
    QPushButton *m_remove;
    QString m_playEvent;
    int m_playPairing = -1;
};
