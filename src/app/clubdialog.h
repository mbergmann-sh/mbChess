// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - "Club server and sync" (menu File): club name and password, the role of this
// computer (off, client, club server), the state of the sync, sync file export/import and
// the backups. Switching on the server where another server of the club runs asks first.
#pragma once

#include <QDialog>

class QButtonGroup;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;

class ClubDialog : public QDialog
{
    Q_OBJECT
public:
    explicit ClubDialog(QWidget *parent = nullptr);

signals:
    void helpRequested();

protected:
    void accept() override;

private:
    void updateStatus();
    void updateEnabled();
    void exportFile();
    void importFile(const QString &startFolder = QString());
    void restoreBackup();
    // Server: searches the network for a server of the club; true if it may start here
    bool confirmServer(const QString &clubName, const QString &password);

    QLineEdit *m_name;
    QLineEdit *m_password;
    QButtonGroup *m_mode;
    QLineEdit *m_address;
    QSpinBox *m_port;
    QLabel *m_status;
    QPushButton *m_syncNow;
};
