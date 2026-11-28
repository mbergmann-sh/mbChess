// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - "Players and business card" (menu File, and at the start of the program):
// the player's card with photo, name, town, club, e-mail, computer, rating and level,
// the list of all players of this computer (new, delete, make active) and the statistic.
// OK stores all players and makes the one shown the active player.
#pragma once

#include "players.h"

#include <QDialog>
#include <QVector>

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;

class PlayerDialog : public QDialog
{
    Q_OBJECT
public:
    explicit PlayerDialog(QWidget *parent = nullptr, bool atStart = false);

signals:
    void helpRequested();
    void aboutRequested();    // the "About" button (Fritz: "Impressum")

protected:
    void accept() override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct Entry
    {
        players::Profile profile;
        QString pictureFile;   // newly chosen photo (copied on OK)
        bool removePicture = false;
        bool levelChanged = false;
    };

    void fillList();
    void showEntry(int index);
    void storeEntry();         // the fields into m_entries[m_current]
    void updatePicture();
    void updateLevelText();
    void addPlayer();
    void removePlayer();
    void choosePicture();

    QVector<Entry> m_entries;
    QStringList m_removed;
    int m_current = -1;

    QComboBox *m_list;
    QPushButton *m_remove;
    QLabel *m_picture;
    QPushButton *m_pictureButton;
    QPushButton *m_pictureReset;
    QComboBox *m_salutation;
    QLineEdit *m_firstName;
    QLineEdit *m_lastName;
    QLineEdit *m_city;
    QLineEdit *m_club;
    QLineEdit *m_email;
    QLineEdit *m_computer;
    QSpinBox *m_officialElo;
    QButtonGroup *m_level;
    QLabel *m_levelText;
    QCheckBox *m_applyLevel;
    QLabel *m_rating;
    QLabel *m_stats;
    QCheckBox *m_dontShow;
};
