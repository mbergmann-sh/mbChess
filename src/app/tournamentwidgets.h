// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - the parts of the tournament management (events.h) for clubs:
// ParticipantDialog    one participant (guest or player of the player management):
//                      name, title, club, Elo, DWZ, country, FIDE ID, year of birth
// ParticipantsEditor   the participant list: guests, players of the player management,
//                      CSV import; in a running tournament also late entries,
//                      withdrawals and pauses
// TiebreakEditor       the tie-breaks of the standings, in order
// TournamentSettingsDialog  name, town, arbiter, rating, bye points, tie-breaks
// RoundSheetDialog     all games of one round: results (also forfeits) at once, swap
//                      colours or opponents, pair again, print the pairing list,
//                      play a game on this computer (also on a DGT board)
#pragma once

#include "events.h"

#include <QDialog>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;
class QTableWidget;

namespace tournament {

QStringList knownClubs();                    // clubs of the profiles and of all events
QString exportFolder();                      // last folder for exports
void setExportFolder(const QString &file);   // remembers the folder of this file
QString safeFileName(const QString &name);   // event name as a file name

class ParticipantDialog : public QDialog
{
    Q_OBJECT
public:
    // profile: the name comes from the player management and cannot be changed here
    ParticipantDialog(const events::Participant &p, bool profile, QWidget *parent = nullptr);
    events::Participant participant() const;

protected:
    void accept() override;

private:
    events::Participant m_p;
    QLineEdit *m_name;
    QComboBox *m_title;
    QComboBox *m_club;
    QSpinBox *m_elo;
    QSpinBox *m_dwz;
    QLineEdit *m_fed;
    QLineEdit *m_fideId;
    QLineEdit *m_born;
};

class ParticipantsEditor : public QWidget
{
    Q_OBJECT
public:
    explicit ParticipantsEditor(QWidget *parent = nullptr);

    // a new tournament: a list that is not paired yet
    void setDraft(const QStringList &ids, const QVector<events::Participant> &parts);
    QStringList draftIds() const { return m_ids; }
    QVector<events::Participant> draftParticipants() const { return m_parts; }

    // a tournament that exists: changes go through events.h
    void setEvent(const events::Event &e);
    events::Event event() const { return m_event; }
    bool isEventMode() const { return m_eventMode; }

signals:
    void changed();
    void managePlayersRequested();

private:
    void fill();
    void updateButtons();
    int selectedRow() const;
    void addGuest();
    void addProfiles();
    void importCsv();
    void editSelected();
    void removeSelected();
    void withdrawSelected();
    void pauseSelected();
    bool addOne(const QString &id, const events::Participant &p);
    QString idAt(int row) const;

    bool m_eventMode = false;
    events::Event m_event;
    QStringList m_ids;
    QVector<events::Participant> m_parts;
    QTableWidget *m_table;
    QLabel *m_info;
    QPushButton *m_guest;
    QPushButton *m_profiles;
    QPushButton *m_csv;
    QPushButton *m_edit;
    QPushButton *m_remove;
    QPushButton *m_withdraw;
    QPushButton *m_pause;
};

class TiebreakEditor : public QWidget
{
    Q_OBJECT
public:
    explicit TiebreakEditor(QWidget *parent = nullptr);
    void setTiebreaks(const QStringList &keys);
    QStringList tiebreaks() const;

private:
    void move(int delta);
    QListWidget *m_list;
    QLabel *m_help;
};

class TournamentSettingsDialog : public QDialog
{
    Q_OBJECT
public:
    TournamentSettingsDialog(const events::Event &e, QWidget *parent = nullptr);
    events::Event event() const { return m_event; }

protected:
    void accept() override;

private:
    events::Event m_event;
    QLineEdit *m_name;
    QLineEdit *m_site;
    QLineEdit *m_arbiter;
    QComboBox *m_rating;
    QComboBox *m_bye;
    QComboBox *m_pause;
    TiebreakEditor *m_tiebreaks;
};

class RoundSheetDialog : public QDialog
{
    Q_OBJECT
public:
    RoundSheetDialog(const events::Event &e, int round, QWidget *parent = nullptr);
    // After exec() == Accepted: the event with the new results (saved already) and,
    // if one was chosen, the game to play on this computer
    events::Event event() const { return m_event; }
    int pairingToPlay() const { return m_play; }

protected:
    void accept() override;

private:
    void fill();
    void updateButtons();
    QVector<int> selectedPairings() const;
    void swapColours();
    void swapOpponents();
    void pairAgain();
    void printList();
    bool apply();   // results of the combos into m_event; false if nothing changed
    int choiceOf(const events::Pairing &p) const;

    events::Event m_event;
    int m_round;
    int m_play = -1;
    QVector<int> m_rows;     // pairing index per table row
    QComboBox *m_roundBox;
    QTableWidget *m_table;
    QLabel *m_info;
    QPushButton *m_colours;
    QPushButton *m_opponents;
    QPushButton *m_again;
    QPushButton *m_playButton;
};

} // namespace tournament
