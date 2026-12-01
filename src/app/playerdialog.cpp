// SPDX-License-Identifier: GPL-3.0-or-later
#include "playerdialog.h"
#include "fontutil.h"
#include "mobile.h"

#include "ratedgame.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFileDialog>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTime>
#include <QVBoxLayout>

namespace {
const int kPictureSize = 180;
}

PlayerDialog::PlayerDialog(QWidget *parent, bool atStart)
    : QDialog(parent)
{
    setWindowTitle(tr("Players and business card"));

    // --- top: greeting and the list of players ---
    auto *greeting = new QLabel(this);
    QFont gf = greeting->font();
    fontutil::scale(gf, 1.35);
    gf.setBold(true);
    greeting->setFont(gf);
    const int hour = QTime::currentTime().hour();
    const QString hello = hour < 5 ? tr("Good evening") : hour < 11 ? tr("Good morning")
        : hour < 18                ? tr("Hello")
                                   : tr("Good evening");
    const players::Profile activePlayer = players::active();
    const bool unnamed = activePlayer.firstName.isEmpty() && activePlayer.lastName.isEmpty();
    greeting->setText(!atStart ? tr("Who is playing?")
                      : unnamed ? tr("Welcome to mbChess! Who is playing?")
                                : tr("%1, %2!").arg(hello, activePlayer.greetingName()));

    m_list = new QComboBox(this);
    m_list->setMinimumContentsLength(mobile::isPhone() ? 8 : 22);
    auto *add = new QPushButton(tr("&New player"), this);
    m_remove = new QPushButton(tr("&Delete"), this);
    auto *listRow = new QHBoxLayout;
    auto *listLabel = new QLabel(tr("&Player:"), this);
    listLabel->setBuddy(m_list);
    listRow->addWidget(listLabel);
    listRow->addWidget(m_list, 1);
    auto *listButtons = listRow;
    if (mobile::isPhone()) { // narrow screen: the buttons get their own row
        listButtons = new QHBoxLayout;
        listButtons->addStretch(1);
    }
    listButtons->addWidget(add);
    listButtons->addWidget(m_remove);

    // --- the card: photo on the left, the fields on the right ---
    m_picture = new QLabel(this);
    m_picture->setFixedSize(kPictureSize + 8, kPictureSize + 8);
    m_picture->setAlignment(Qt::AlignCenter);
    m_picture->setFrameShape(QFrame::StyledPanel);
    m_picture->setCursor(Qt::PointingHandCursor);
    m_picture->setToolTip(tr("Click to choose a photo"));
    m_picture->installEventFilter(this);
    m_pictureButton = new QPushButton(tr("P&hoto..."), this);
    m_pictureReset = new QPushButton(tr("mbChess picture"), this);
    m_pictureReset->setToolTip(tr("No own photo: mbChess' picture with the initials"));
    auto *pictureColumn = new QVBoxLayout;
    pictureColumn->addWidget(m_picture);
    auto *pictureButtons = new QHBoxLayout;
    pictureButtons->addWidget(m_pictureButton);
    pictureButtons->addWidget(m_pictureReset);
    pictureColumn->addLayout(pictureButtons);
    pictureColumn->addStretch(1);

    m_salutation = new QComboBox(this);
    for (int s = players::NoSalutation; s <= players::Mrs; ++s)
        m_salutation->addItem(players::salutationName(players::Salutation(s)));
    m_firstName = new QLineEdit(this);
    m_lastName = new QLineEdit(this);
    m_city = new QLineEdit(this);
    m_city->setToolTip(tr("Goes into the PGN tag \"Site\" of your games"));
    m_club = new QLineEdit(this);
    m_email = new QLineEdit(this);
    m_email->setPlaceholderText(tr("for invitations to online games"));
    m_computer = new QLineEdit(this);
    m_officialElo = new QSpinBox(this);
    m_officialElo->setRange(0, 3000);
    m_officialElo->setSingleStep(10);
    m_officialElo->setSpecialValueText(tr("none"));
    m_officialElo->setToolTip(tr("Your rating in a federation (Elo or DWZ), as PGN tag WhiteElo/BlackElo. "
                                 "The mbChess rating of the rated games is shown below."));

    auto *form = new QFormLayout;
    form->addRow(tr("&Salutation:"), m_salutation);
    form->addRow(tr("&First name:"), m_firstName);
    form->addRow(tr("&Last name:"), m_lastName);
    form->addRow(tr("&Town:"), m_city);
    form->addRow(tr("Clu&b:"), m_club);
    form->addRow(tr("&E-mail:"), m_email);
    form->addRow(tr("Co&mputer:"), m_computer);
    form->addRow(tr("Elo/&DWZ:"), m_officialElo);

    auto *card = new QGroupBox(tr("Business card"), this);
    // phone: photo above the fields
    auto *cardLayout = new QBoxLayout(mobile::isPhone() ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight, card);
    cardLayout->addLayout(pictureColumn);
    cardLayout->addSpacing(8);
    cardLayout->addLayout(form, 1);

    // --- level ---
    auto *levelBox = new QGroupBox(tr("Playing strength"), this);
    m_level = new QButtonGroup(this);
    auto *levelRow = new QHBoxLayout;
    for (int l = players::Beginner; l <= players::Club; ++l) {
        auto *r = new QRadioButton(players::levelName(players::Level(l)), levelBox);
        m_level->addButton(r, l);
        levelRow->addWidget(r);
    }
    levelRow->addStretch(1);
    m_levelText = new QLabel(levelBox);
    m_levelText->setWordWrap(true);
    m_levelText->setMinimumHeight(m_levelText->fontMetrics().lineSpacing() * 2);
    m_applyLevel = new QCheckBox(tr("&Apply these presets"), levelBox);
    m_applyLevel->setToolTip(tr("Sets tutor and strength of the opponent for this player now. "
                                "They can be changed later as usual."));
    auto *levelLayout = new QVBoxLayout(levelBox);
    levelLayout->addLayout(levelRow);
    levelLayout->addWidget(m_levelText);
    levelLayout->addWidget(m_applyLevel);

    // --- statistic ---
    auto *statsBox = new QGroupBox(tr("Statistic"), this);
    m_rating = new QLabel(statsBox);
    m_stats = new QLabel(statsBox);
    m_stats->setWordWrap(true);
    auto *statsLayout = new QVBoxLayout(statsBox);
    statsLayout->addWidget(m_rating);
    statsLayout->addWidget(m_stats);

    // --- bottom ---
    m_dontShow = new QCheckBox(tr("Don't show at s&tart"), this);
    m_dontShow->setChecked(!players::showAtStart());
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Help, this);
    QPushButton *about = buttons->addButton(tr("Ab&out mbChess"), QDialogButtonBox::ResetRole);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::helpRequested, this, &PlayerDialog::helpRequested);
    connect(about, &QPushButton::clicked, this, &PlayerDialog::aboutRequested);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(greeting);
    layout->addLayout(listRow);
    if (listButtons != listRow)
        layout->addLayout(listButtons);
    layout->addWidget(card);
    layout->addWidget(levelBox);
    layout->addWidget(statsBox);
    layout->addWidget(m_dontShow);
    layout->addWidget(buttons);

    // --- data ---
    for (const players::Profile &p : players::all()) {
        Entry e;
        e.profile = p;
        m_entries << e;
    }
    fillList();
    const QString active = players::activeId();
    for (int i = 0; i < m_entries.size(); ++i)
        if (m_entries.at(i).profile.id == active)
            m_current = i;
    if (m_current < 0)
        m_current = 0;
    m_list->setCurrentIndex(m_current);
    showEntry(m_current);

    connect(m_list, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (index < 0 || index == m_current)
            return;
        storeEntry();
        showEntry(index);
    });
    connect(add, &QPushButton::clicked, this, &PlayerDialog::addPlayer);
    connect(m_remove, &QPushButton::clicked, this, &PlayerDialog::removePlayer);
    connect(m_pictureButton, &QPushButton::clicked, this, &PlayerDialog::choosePicture);
    connect(m_pictureReset, &QPushButton::clicked, this, [this] {
        Entry &e = m_entries[m_current];
        e.pictureFile.clear();
        e.removePicture = true;
        updatePicture();
    });
    for (QLineEdit *edit : { m_firstName, m_lastName })
        connect(edit, &QLineEdit::textEdited, this, [this] {
            storeEntry();
            m_list->setItemText(m_current, m_entries.at(m_current).profile.displayName());
            updatePicture();
        });
    connect(m_level, QOverload<int>::of(&QButtonGroup::idClicked), this, [this](int) {
        m_applyLevel->setChecked(true);
        updateLevelText();
    });
    if (atStart)
        m_firstName->setFocus();
}

void PlayerDialog::fillList()
{
    const QSignalBlocker block(m_list);
    m_list->clear();
    for (const Entry &e : std::as_const(m_entries))
        m_list->addItem(e.profile.displayName());
}

void PlayerDialog::showEntry(int index)
{
    m_current = index;
    const Entry &e = m_entries.at(index);
    const players::Profile &p = e.profile;
    m_salutation->setCurrentIndex(int(p.salutation));
    m_firstName->setText(p.firstName);
    m_lastName->setText(p.lastName);
    m_city->setText(p.city);
    m_club->setText(p.club);
    m_email->setText(p.email);
    m_computer->setText(p.computer);
    m_officialElo->setValue(p.officialElo);
    if (QAbstractButton *b = m_level->button(int(p.level)))
        b->setChecked(true);
    m_applyLevel->setChecked(e.levelChanged || !p.isValid());
    m_remove->setEnabled(m_entries.size() > 1);
    updateLevelText();
    updatePicture();

    if (p.isValid()) {
        const int games = rated::games(p.id);
        m_rating->setText(tr("mbChess rating: <b>%1</b> Elo (%n rated game(s))", nullptr, games).arg(rated::elo(p.id)));
        m_stats->setText(tr("Against the computer: %1<br>Against other players: %2")
                             .arg(players::statsText(players::stats(p.id, players::Against::Computer)),
                                  players::statsText(players::stats(p.id, players::Against::Player))));
    } else {
        m_rating->setText(tr("mbChess rating: <b>%1</b> Elo (no rated games yet)")
                              .arg(p.level == players::Beginner ? 800 : p.level == players::Club ? 1600 : 1200));
        m_stats->setText(tr("A new player: the statistic starts with the first game."));
    }
}

void PlayerDialog::storeEntry()
{
    if (m_current < 0 || m_current >= m_entries.size())
        return;
    Entry &e = m_entries[m_current];
    players::Profile &p = e.profile;
    p.salutation = players::Salutation(m_salutation->currentIndex());
    p.firstName = m_firstName->text().trimmed();
    p.lastName = m_lastName->text().trimmed();
    p.city = m_city->text().trimmed();
    p.club = m_club->text().trimmed();
    p.email = m_email->text().trimmed();
    p.computer = m_computer->text().trimmed();
    p.officialElo = m_officialElo->value();
    const players::Level level = players::Level(qMax(0, m_level->checkedId()));
    p.level = level;
    e.levelChanged = m_applyLevel->isChecked();
}

void PlayerDialog::updatePicture()
{
    const Entry &e = m_entries.at(m_current);
    players::Profile p = e.profile;
    p.firstName = m_firstName->text();
    p.lastName = m_lastName->text();
    const qreal dpr = devicePixelRatioF();
    QPixmap pm;
    if (!e.pictureFile.isEmpty()) {
        QImageReader reader(e.pictureFile);
        reader.setAutoTransform(true);
        QImage img = reader.read();
        const int side = qMin(img.width(), img.height());
        img = img.copy((img.width() - side) / 2, (img.height() - side) / 2, side, side);
        pm = QPixmap::fromImage(img.scaled(qRound(kPictureSize * dpr), qRound(kPictureSize * dpr), Qt::IgnoreAspectRatio,
                                           Qt::SmoothTransformation));
        pm.setDevicePixelRatio(dpr);
    } else {
        p.hasPicture = p.hasPicture && !e.removePicture;
        pm = players::picture(p, kPictureSize, dpr);
    }
    m_picture->setPixmap(pm);
    m_pictureReset->setEnabled(!e.pictureFile.isEmpty() || (e.profile.hasPicture && !e.removePicture));
}

void PlayerDialog::updateLevelText()
{
    const players::Level l = players::Level(qMax(0, m_level->checkedId()));
    m_levelText->setText(players::levelDescription(l));
}

void PlayerDialog::addPlayer()
{
    storeEntry();
    Entry e;
    e.profile.computer = m_entries.isEmpty() ? QString() : m_entries.constFirst().profile.computer;
    e.levelChanged = true;
    m_entries << e;
    fillList();
    m_list->setCurrentIndex(m_entries.size() - 1);
    showEntry(m_entries.size() - 1);
    m_firstName->setFocus();
}

void PlayerDialog::removePlayer()
{
    if (m_entries.size() <= 1)
        return;
    storeEntry();
    const Entry &e = m_entries.at(m_current);
    if (e.profile.isValid()
        && QMessageBox::question(this, windowTitle(),
                                 tr("Delete \"%1\" with the rating and the statistic?").arg(e.profile.displayName()))
            != QMessageBox::Yes)
        return;
    if (e.profile.isValid())
        m_removed << e.profile.id;
    m_entries.removeAt(m_current);
    fillList();
    const int index = qMin(m_current, int(m_entries.size()) - 1);
    m_current = -1;
    m_list->setCurrentIndex(index);
    showEntry(index);
}

void PlayerDialog::choosePicture()
{
    QStringList patterns;
    for (const QByteArray &f : QImageReader::supportedImageFormats())
        patterns << QStringLiteral("*.") + QString::fromLatin1(f);
    const QString file = QFileDialog::getOpenFileName(
        this, tr("Photo of the player"), QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
        tr("Pictures (%1)").arg(patterns.join(QLatin1Char(' '))));
    if (file.isEmpty())
        return;
    QImageReader reader(file);
    if (!reader.canRead()) {
        QMessageBox::warning(this, windowTitle(), tr("\"%1\" is not a picture mbChess can read.").arg(file));
        return;
    }
    Entry &e = m_entries[m_current];
    e.pictureFile = file;
    e.removePicture = false;
    updatePicture();
}

bool PlayerDialog::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_picture && event->type() == QEvent::MouseButtonRelease) {
        choosePicture();
        return true;
    }
    return QDialog::eventFilter(watched, event);
}

void PlayerDialog::accept()
{
    storeEntry();
    const QRegularExpression mail(QStringLiteral("^[^@\\s]+@[^@\\s]+\\.[^@\\s]+$"));
    for (int i = 0; i < m_entries.size(); ++i) {
        const QString email = m_entries.at(i).profile.email;
        if (!email.isEmpty() && !mail.match(email).hasMatch()) {
            m_list->setCurrentIndex(i);
            showEntry(i);
            QMessageBox::warning(this, windowTitle(), tr("\"%1\" is not an e-mail address.").arg(email));
            m_email->setFocus();
            return;
        }
    }
    for (const QString &id : std::as_const(m_removed))
        players::remove(id);
    QString activeId;
    for (int i = 0; i < m_entries.size(); ++i) {
        Entry &e = m_entries[i];
        const bool isNew = !e.profile.isValid();
        e.profile.id = players::save(e.profile);
        if (e.removePicture)
            players::removePicture(e.profile.id);
        if (!e.pictureFile.isEmpty()) {
            QString error;
            if (!players::setPictureFromFile(e.profile.id, e.pictureFile, &error))
                QMessageBox::warning(this, windowTitle(), error);
        }
        if (e.levelChanged || isNew)
            players::applyLevelDefaults(e.profile.id, e.profile.level);
        if (i == m_current)
            activeId = e.profile.id;
    }
    players::setShowAtStart(!m_dontShow->isChecked());
    players::setActive(activeId);
    QDialog::accept();
}
