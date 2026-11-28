// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - dialogs for games between players (events.h):
// ChallengeDialog   menu Play > Challenge a player: a game, a rated game or a match
// TournamentDialog  a new tournament: round robin (single/double) or Swiss system
// EventsDialog      menu Play > Matches and tournaments: all events with crosstable or
//                   standings, the games of each round; play a game, enter a result by
//                   hand, open the games (PGN).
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

protected:
    void accept() override;

private:
    void updateTexts();
    QStringList chosenPlayers() const;

    QLineEdit *m_name;
    QComboBox *m_system;
    QSpinBox *m_rounds;
    QLabel *m_roundsLabel;
    QListWidget *m_players;
    QComboBox *m_time;
    QCheckBox *m_rated;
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
    void updateButtons();
    int selectedPairing() const;
    void play();
    void enterResult();
    void newChallenge();
    void newTournament();
    void removeEvent();

    QVector<events::Event> m_events;
    events::Event m_current;
    QListWidget *m_list;
    QLabel *m_title;
    QLabel *m_info;
    QTableWidget *m_table;     // crosstable or standings
    QTableWidget *m_games;     // all pairings
    QPushButton *m_play;
    QPushButton *m_result;
    QPushButton *m_pgn;
    QPushButton *m_remove;
    QString m_playEvent;
    int m_playPairing = -1;
};
