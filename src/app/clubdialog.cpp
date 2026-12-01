// SPDX-License-Identifier: GPL-3.0-or-later
#include "clubdialog.h"

#include "clubsync.h"
#include "mobile.h"

#include <QButtonGroup>
#include <QCoreApplication>
#include <QDate>
#include <QRegularExpression>
#include <QDialogButtonBox>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTimer>
#include <QVBoxLayout>

ClubDialog::ClubDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Club server and sync"));
    const club::Settings cs = club::settings();
    auto *sync = club::ClubSync::instance();

    auto *layout = new QVBoxLayout(this);
    layout->setSizeConstraint(QLayout::SetMinimumSize); // word-wrapped texts must not squeeze the fields
    auto *intro = new QLabel(tr("The computers of a club keep their players (with ratings and statistics) and "
                                "their matches and tournaments the same. One computer in the club network is "
                                "the club server, the others sync with it by themselves. Every computer keeps "
                                "all club data, works on without the network and can become the server if the "
                                "old one breaks down."),
                             this);
    intro->setWordWrap(true);
    layout->addWidget(intro);
    // two columns on a desktop (a dialog may only take 2/3 of the screen height), one on a phone
    auto *columns = new QBoxLayout(mobile::isPhone() ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    auto *left = new QVBoxLayout;
    auto *right = new QVBoxLayout;
    columns->addLayout(left, 1);
    columns->addLayout(right, 1);
    layout->addLayout(columns);

    auto *clubBox = new QGroupBox(tr("Club"), this);
    auto *form = new QFormLayout(clubBox);
    m_name = new QLineEdit(cs.clubName, clubBox);
    m_name->setPlaceholderText(tr("e.g. SC Springer 1920"));
    form->addRow(tr("Club &name:"), m_name);
    m_password = new QLineEdit(cs.password, clubBox);
    m_password->setEchoMode(QLineEdit::Password);
    m_password->setPlaceholderText(tr("optional, the same on all computers"));
    form->addRow(tr("&Password:"), m_password);
    left->addWidget(clubBox);

    auto *modeBox = new QGroupBox(tr("This computer"), this);
    auto *modeLayout = new QVBoxLayout(modeBox);
    m_mode = new QButtonGroup(this);
    auto *off = new QRadioButton(tr("&No sync"), modeBox);
    auto *client = new QRadioButton(tr("&Sync with the club server (client)"), modeBox);
    auto *server = new QRadioButton(tr("This computer is the club &server"), modeBox);
    m_mode->addButton(off, int(club::Mode::Off));
    m_mode->addButton(client, int(club::Mode::Client));
    m_mode->addButton(server, int(club::Mode::Server));
    modeLayout->addWidget(off);
    modeLayout->addWidget(client);
    modeLayout->addWidget(server);
    if (QAbstractButton *b = m_mode->button(int(cs.mode)))
        b->setChecked(true);
    auto *netForm = new QFormLayout;
    m_address = new QLineEdit(cs.serverAddress, modeBox);
    m_address->setPlaceholderText(tr("empty: search in the network"));
    m_address->setToolTip(tr("Only needed if the server is not found by itself (networks that block the "
                             "search): its address, e.g. 192.168.178.20 or 192.168.178.20:16018"));
    netForm->addRow(tr("Server &address:"), m_address);
    m_port = new QSpinBox(modeBox);
    m_port->setRange(1024, 65535);
    m_port->setValue(cs.port);
    netForm->addRow(tr("P&ort:"), m_port);
    modeLayout->addLayout(netForm);
    left->addWidget(modeBox);
    left->addStretch();

    auto *stateBox = new QGroupBox(tr("State"), this);
    auto *stateLayout = new QVBoxLayout(stateBox);
    m_status = new QLabel(stateBox);
    m_status->setWordWrap(true);
    m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    stateLayout->addWidget(m_status);
    auto *buttons1 = new QHBoxLayout;
    m_syncNow = new QPushButton(tr("Sync &now"), stateBox);
    connect(m_syncNow, &QPushButton::clicked, this, [sync] { sync->syncNow(); });
    buttons1->addWidget(m_syncNow);
    buttons1->addStretch();
    stateLayout->addLayout(buttons1);
    right->addWidget(stateBox);

    auto *fileBox = new QGroupBox(tr("Sync file and backups"), this);
    auto *fileLayout = new QVBoxLayout(fileBox);
    auto *fileText = new QLabel(tr("Without a network: export a sync file on one computer and import it on the "
                                   "other (USB stick, e-mail). Importing only adds what is new or newer. Every "
                                   "computer keeps a backup of the club data for each of the last 14 days."),
                                fileBox);
    fileText->setWordWrap(true);
    fileLayout->addWidget(fileText);
    auto *buttons2 = new QHBoxLayout;
    auto *exportButton = new QPushButton(tr("&Export..."), fileBox);
    auto *importButton = new QPushButton(tr("&Import..."), fileBox);
    auto *restoreButton = new QPushButton(tr("&Restore backup..."), fileBox);
    connect(exportButton, &QPushButton::clicked, this, &ClubDialog::exportFile);
    connect(importButton, &QPushButton::clicked, this, [this] { importFile(); });
    connect(restoreButton, &QPushButton::clicked, this, &ClubDialog::restoreBackup);
    buttons2->addWidget(exportButton);
    buttons2->addWidget(importButton);
    buttons2->addWidget(restoreButton);
    buttons2->addStretch();
    fileLayout->addLayout(buttons2);
    right->addWidget(fileBox);
    right->addStretch();

    auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Help, this);
    connect(box, &QDialogButtonBox::accepted, this, &ClubDialog::accept);
    connect(box, &QDialogButtonBox::rejected, this, &ClubDialog::reject);
    connect(box, &QDialogButtonBox::helpRequested, this, &ClubDialog::helpRequested);
    layout->addWidget(box);

#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    connect(m_mode, &QButtonGroup::idClicked, this, &ClubDialog::updateEnabled);
#else
    connect(m_mode, QOverload<int>::of(&QButtonGroup::buttonClicked), this, &ClubDialog::updateEnabled);
#endif
    connect(sync, &club::ClubSync::statusChanged, this, &ClubDialog::updateStatus);
    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &ClubDialog::updateStatus);
    timer->start(2000);
    updateEnabled();
    updateStatus();
    // the word-wrapped texts: height for the width the dialog really gets
    if (!mobile::isPhone())
        setMinimumWidth(860);
    adjustSize();
}

void ClubDialog::updateEnabled()
{
    const auto mode = club::Mode(m_mode->checkedId());
    m_address->setEnabled(mode == club::Mode::Client);
    m_port->setEnabled(mode != club::Mode::Off);
}

void ClubDialog::updateStatus()
{
    auto *sync = club::ClubSync::instance();
    m_status->setText(sync->statusDetail());
    m_syncNow->setEnabled(sync->mode() != club::Mode::Off);
}

bool ClubDialog::confirmServer(const QString &clubName, const QString &password)
{
    auto *sync = club::ClubSync::instance();
    sync->searchServers(clubName, password);
    {
        // a little wait window; gone before the question below (it would block it)
        QProgressDialog progress(tr("Looking for a club server in the network..."), QString(), 0, 30, this);
        progress.setWindowModality(Qt::WindowModal);
        progress.setMinimumDuration(0);
        progress.setAutoClose(false);
        progress.setWindowTitle(windowTitle());
        progress.show();
        QElapsedTimer t;
        t.start();
        QEventLoop loop;
        QTimer tick;
        connect(&tick, &QTimer::timeout, &loop, [&] {
            progress.setValue(qMin(30, int(t.elapsed() / 100)));
            if (t.elapsed() > 3000 || !sync->otherServers().isEmpty())
                loop.quit();
        });
        tick.start(100);
        loop.exec();
        progress.hide();
    }
    const QVector<mbc::net::ClubServerInfo> others = sync->otherServers();
    if (others.isEmpty())
        return true;
    const mbc::net::ClubServerInfo &o = others.constFirst();
    QMessageBox box(QMessageBox::Warning, tr("Club server"),
                    tr("The club server of \"%1\" already runs on the computer \"%2\" (%3). A club can only have "
                       "one server.")
                        .arg(clubName, o.name, o.address.toString()),
                    QMessageBox::NoButton, this);
    box.setInformativeText(tr("Shall this computer take over as the club server? The other computer then "
                              "becomes a client by itself and passes all its club data on. Only do this if "
                              "the other computer is to be replaced."));
    QPushButton *take = box.addButton(tr("&Take over"), QMessageBox::DestructiveRole);
    QPushButton *client = box.addButton(tr("Become a &client"), QMessageBox::AcceptRole);
    box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(client);
    box.exec();
    if (box.clickedButton() == take)
        return true;
    if (box.clickedButton() == client) {
        if (QAbstractButton *b = m_mode->button(int(club::Mode::Client)))
            b->setChecked(true);
        updateEnabled();
    }
    return false;
}

void ClubDialog::accept()
{
    club::Settings s = club::settings();
    const club::Settings old = s;
    s.clubName = m_name->text().trimmed();
    s.password = m_password->text();
    s.mode = club::Mode(m_mode->checkedId());
    s.serverAddress = m_address->text().trimmed();
    s.port = quint16(m_port->value());
    if (s.mode != club::Mode::Off && s.clubName.isEmpty()) {
        QMessageBox::warning(this, windowTitle(), tr("Please enter the name of the club: all computers of the "
                                                     "club use the same name."));
        m_name->setFocus();
        return;
    }
    auto *sync = club::ClubSync::instance();
    const bool wasServer = old.mode == club::Mode::Server && old.clubName == s.clubName && old.password == s.password;
    if (s.mode == club::Mode::Server && !wasServer && !confirmServer(s.clubName, s.password)) {
        // "become a client" was chosen: the dialog stays open to show it
        return;
    }
    if (old.mode == club::Mode::Server && s.mode != club::Mode::Server
        && QMessageBox::question(this, windowTitle(),
                                 tr("Switch off the club server? The other computers keep their data and sync "
                                    "again as soon as a computer of the club is the server."))
            != QMessageBox::Yes)
        return;
    QString error;
    if (!sync->apply(s, &error)) {
        QMessageBox::warning(this, windowTitle(), tr("The club server cannot start: %1").arg(error));
        return;
    }
    QDialog::accept();
}

void ClubDialog::exportFile()
{
    QSettings settings;
    const QString dir = settings.value(QStringLiteral("club/lastFolder"),
                                       QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
                            .toString();
    QString name = m_name->text().trimmed();
    if (name.isEmpty())
        name = QStringLiteral("mbChess");
    name.replace(QRegularExpression(QStringLiteral("[^\\w\\- ]")), QStringLiteral("_"));
    const QString file = QFileDialog::getSaveFileName(
        this, tr("Export sync file"),
        dir + QLatin1Char('/') + QStringLiteral("%1-%2.mbclub").arg(name, QDate::currentDate().toString(Qt::ISODate)),
        tr("mbChess club files (*.mbclub);;All files (*)"));
    if (file.isEmpty())
        return;
    settings.setValue(QStringLiteral("club/lastFolder"), QFileInfo(file).absolutePath());
    QString error;
    if (!club::ClubSync::instance()->exportFile(file, &error)) {
        QMessageBox::warning(this, windowTitle(), tr("The file could not be written: %1").arg(error));
        return;
    }
    auto *sync = club::ClubSync::instance();
    QMessageBox::information(this, windowTitle(),
                             tr("%1 members and %2 matches and tournaments were exported to \"%3\".")
                                 .arg(sync->memberCount())
                                 .arg(sync->eventCount())
                                 .arg(QDir::toNativeSeparators(file)));
    updateStatus();
}

void ClubDialog::importFile(const QString &startFolder)
{
    QSettings settings;
    const QString dir = !startFolder.isEmpty()
        ? startFolder
        : settings.value(QStringLiteral("club/lastFolder"), QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
              .toString();
    const QString file = QFileDialog::getOpenFileName(this, startFolder.isEmpty() ? tr("Import sync file") : tr("Restore backup"),
                                                      dir, tr("mbChess club files (*.mbclub *.json);;All files (*)"));
    if (file.isEmpty())
        return;
    if (startFolder.isEmpty())
        settings.setValue(QStringLiteral("club/lastFolder"), QFileInfo(file).absolutePath());
    int changed = 0;
    QString clubName, error;
    auto *sync = club::ClubSync::instance();
    if (!sync->importFile(file, &changed, &clubName, &error)) {
        QMessageBox::warning(this, windowTitle(), tr("The file could not be imported: %1").arg(error));
        return;
    }
    QString text = QCoreApplication::translate("ClubDialog", "%n entry(s) were new or newer and have been taken over.",
                                               nullptr, changed);
    if (!clubName.isEmpty() && !m_name->text().trimmed().isEmpty()
        && clubName.compare(m_name->text().trimmed(), Qt::CaseInsensitive) != 0)
        text += QLatin1Char('\n') + tr("Note: the file comes from the club \"%1\".").arg(clubName);
    QMessageBox::information(this, windowTitle(), text);
    updateStatus();
}

void ClubDialog::restoreBackup()
{
    QDir().mkpath(club::backupFolder());
    importFile(club::backupFolder());
}
