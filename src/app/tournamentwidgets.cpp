// SPDX-License-Identifier: GPL-3.0-or-later
#include "tournamentwidgets.h"

#include "eventexport.h"
#include "fontutil.h"
#include "players.h"
#include "ratedgame.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTextStream>
#include <QToolButton>
#include <QVBoxLayout>

namespace tournament {

namespace {

QTableWidgetItem *cell(const QString &text, Qt::Alignment align = Qt::AlignLeft | Qt::AlignVCenter)
{
    auto *i = new QTableWidgetItem(text);
    i->setTextAlignment(int(align));
    i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    return i;
}

QString ratingText(int r)
{
    return r > 0 ? QString::number(r) : QString();
}

} // namespace

QStringList knownClubs()
{
    QStringList clubs;
    for (const players::Profile &p : players::all())
        if (!p.club.trimmed().isEmpty())
            clubs << p.club.trimmed();
    for (const events::Event &e : events::all())
        for (const events::Participant &p : e.participants)
            if (!p.club.trimmed().isEmpty())
                clubs << p.club.trimmed();
    clubs.removeDuplicates();
    clubs.sort(Qt::CaseInsensitive);
    return clubs;
}

QString exportFolder()
{
    const QString dir = QSettings().value(QStringLiteral("events/exportFolder")).toString();
    if (!dir.isEmpty() && QFileInfo(dir).isDir())
        return dir;
    return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
}

void setExportFolder(const QString &file)
{
    QSettings().setValue(QStringLiteral("events/exportFolder"), QFileInfo(file).absolutePath());
}

QString safeFileName(const QString &name)
{
    QString n = name;
    n.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]")), QStringLiteral("_"));
    n = n.simplified();
    return n.isEmpty() ? QStringLiteral("mbChess") : n;
}

// ---------------------------------------------------------------------------
// ParticipantDialog

ParticipantDialog::ParticipantDialog(const events::Participant &p, bool profile, QWidget *parent)
    : QDialog(parent)
    , m_p(p)
{
    setWindowTitle(profile ? tr("Participant (player management)") : tr("Guest"));
    m_name = new QLineEdit(p.name, this);
    m_name->setReadOnly(profile);
    if (profile)
        m_name->setToolTip(tr("The name comes from the player management (File > Players and business card)."));
    m_title = new QComboBox(this);
    m_title->setEditable(true);
    m_title->addItems({ QString(), QStringLiteral("GM"), QStringLiteral("IM"), QStringLiteral("FM"), QStringLiteral("CM"),
                        QStringLiteral("WGM"), QStringLiteral("WIM"), QStringLiteral("WFM"), QStringLiteral("WCM") });
    m_title->setCurrentText(p.title);
    m_club = new QComboBox(this);
    m_club->setEditable(true);
    m_club->addItem(QString());
    m_club->addItems(knownClubs());
    m_club->setCurrentText(p.club);
    m_elo = new QSpinBox(this);
    m_elo->setRange(0, 3500);
    m_elo->setSpecialValueText(tr("none"));
    m_elo->setValue(p.elo);
    m_dwz = new QSpinBox(this);
    m_dwz->setRange(0, 3500);
    m_dwz->setSpecialValueText(tr("none"));
    m_dwz->setValue(p.dwz);
    m_fed = new QLineEdit(p.federation, this);
    m_fed->setMaxLength(3);
    m_fed->setPlaceholderText(tr("e.g. GER"));
    m_fideId = new QLineEdit(p.fideId, this);
    m_fideId->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("\\d{0,11}")), m_fideId));
    m_born = new QLineEdit(p.birthYear, this);
    m_born->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("\\d{0,4}")), m_born));
    m_born->setPlaceholderText(tr("e.g. 1968"));

    auto *form = new QFormLayout;
    form->addRow(tr("&Name:"), m_name);
    form->addRow(tr("&Title:"), m_title);
    form->addRow(tr("&Club:"), m_club);
    form->addRow(tr("&Elo:"), m_elo);
    form->addRow(tr("&DWZ:"), m_dwz);
    form->addRow(tr("C&ountry (FIDE code):"), m_fed);
    form->addRow(tr("&FIDE ID:"), m_fideId);
    form->addRow(tr("&Year of birth:"), m_born);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    if (profile) {
        auto *hint = new QLabel(tr("Club and Elo here only apply to this tournament."), this);
        hint->setWordWrap(true);
        layout->addWidget(hint);
    }
    layout->addWidget(buttons);
}

events::Participant ParticipantDialog::participant() const
{
    return m_p;
}

void ParticipantDialog::accept()
{
    const QString name = m_name->text().simplified();
    if (name.isEmpty()) {
        QMessageBox::warning(this, windowTitle(), tr("Please enter a name."));
        return;
    }
    m_p.name = name;
    m_p.title = m_title->currentText().trimmed().toUpper();
    m_p.club = m_club->currentText().trimmed();
    m_p.elo = m_elo->value();
    m_p.dwz = m_dwz->value();
    m_p.federation = m_fed->text().trimmed().toUpper();
    m_p.fideId = m_fideId->text().trimmed();
    m_p.birthYear = m_born->text().trimmed();
    QDialog::accept();
}

// ---------------------------------------------------------------------------
// ParticipantsEditor

ParticipantsEditor::ParticipantsEditor(QWidget *parent)
    : QWidget(parent)
{
    m_table = new QTableWidget(this);
    m_table->verticalHeader()->hide();
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->verticalHeader()->setDefaultSectionSize(fontMetrics().height() + 10);
    m_info = new QLabel(this);
    m_info->setWordWrap(true);
    m_guest = new QPushButton(tr("&Guest..."), this);
    m_guest->setToolTip(tr("A participant who is not in the player management, e.g. from another club"));
    m_profiles = new QPushButton(tr("&From player management..."), this);
    m_csv = new QPushButton(tr("&Import list..."), this);
    m_csv->setToolTip(tr("Participants from a CSV file (e.g. exported from a spreadsheet): "
                         "name, club, Elo, DWZ, title, FIDE ID, country"));
    m_edit = new QPushButton(tr("&Edit..."), this);
    m_remove = new QPushButton(tr("&Remove"), this);
    m_withdraw = new QPushButton(tr("&Withdraw..."), this);
    m_withdraw->setToolTip(tr("The player leaves the tournament: open games are lost by forfeit"));
    m_pause = new QPushButton(tr("&Pause..."), this);
    m_pause->setToolTip(tr("Swiss system: the player sits out a round"));

    auto *buttons = new QHBoxLayout;
    for (QPushButton *b : { m_guest, m_profiles, m_csv })
        buttons->addWidget(b);
    buttons->addStretch(1);
    for (QPushButton *b : { m_edit, m_remove, m_withdraw, m_pause })
        buttons->addWidget(b);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_table, 1);
    layout->addLayout(buttons);
    layout->addWidget(m_info);

    connect(m_guest, &QPushButton::clicked, this, &ParticipantsEditor::addGuest);
    connect(m_profiles, &QPushButton::clicked, this, &ParticipantsEditor::addProfiles);
    connect(m_csv, &QPushButton::clicked, this, &ParticipantsEditor::importCsv);
    connect(m_edit, &QPushButton::clicked, this, &ParticipantsEditor::editSelected);
    connect(m_remove, &QPushButton::clicked, this, &ParticipantsEditor::removeSelected);
    connect(m_withdraw, &QPushButton::clicked, this, &ParticipantsEditor::withdrawSelected);
    connect(m_pause, &QPushButton::clicked, this, &ParticipantsEditor::pauseSelected);
    connect(m_table, &QTableWidget::itemSelectionChanged, this, &ParticipantsEditor::updateButtons);
    connect(m_table, &QTableWidget::cellDoubleClicked, this, &ParticipantsEditor::editSelected);
    fill();
}

void ParticipantsEditor::setDraft(const QStringList &ids, const QVector<events::Participant> &parts)
{
    m_eventMode = false;
    m_ids = ids;
    m_parts = parts;
    m_parts.resize(m_ids.size());
    m_withdraw->hide();
    m_pause->hide();
    fill();
}

void ParticipantsEditor::setEvent(const events::Event &e)
{
    m_eventMode = true;
    m_event = e;
    m_withdraw->setVisible(e.isTournament());
    m_pause->setVisible(e.type == events::Type::Swiss);
    fill();
}

QString ParticipantsEditor::idAt(int row) const
{
    if (m_eventMode)
        return row >= 0 && row < m_event.players.size() ? m_event.players.at(row) : QString();
    return row >= 0 && row < m_ids.size() ? m_ids.at(row) : QString();
}

int ParticipantsEditor::selectedRow() const
{
    const QList<QTableWidgetItem *> sel = m_table->selectedItems();
    return sel.isEmpty() ? -1 : sel.constFirst()->row();
}

void ParticipantsEditor::fill()
{
    const int keep = selectedRow();
    const QStringList ids = m_eventMode ? m_event.players : m_ids;
    m_table->clear();
    QStringList headers{ tr("No."), tr("Title"), tr("Name"), tr("Club"), tr("Elo"), tr("DWZ"), tr("Country"), tr("Status") };
    m_table->setColumnCount(int(headers.size()));
    m_table->setHorizontalHeaderLabels(headers);
    m_table->setRowCount(int(ids.size()));
    int guests = 0;
    for (int i = 0; i < ids.size(); ++i) {
        const events::Participant p = m_eventMode ? m_event.participant(ids.at(i)) : m_parts.value(i);
        const bool guest = !players::get(ids.at(i)).isValid();
        if (guest)
            ++guests;
        QStringList status{ guest ? tr("guest") : tr("player management") };
        if (p.withdrawn())
            status << tr("withdrew after round %1").arg(p.withdrawnAfter);
        if (!p.pauses.isEmpty()) {
            QStringList rounds;
            for (int r : p.pauses)
                rounds << QString::number(r);
            status << tr("pause in round %1").arg(rounds.join(QStringLiteral(", ")));
        }
        int c = 0;
        m_table->setItem(i, c++, cell(QString::number(i + 1), Qt::AlignCenter));
        m_table->setItem(i, c++, cell(p.title, Qt::AlignCenter));
        m_table->setItem(i, c++, cell(p.name));
        m_table->setItem(i, c++, cell(p.club));
        m_table->setItem(i, c++, cell(ratingText(p.elo), Qt::AlignCenter));
        m_table->setItem(i, c++, cell(ratingText(p.dwz), Qt::AlignCenter));
        m_table->setItem(i, c++, cell(p.federation, Qt::AlignCenter));
        m_table->setItem(i, c++, cell(status.join(QStringLiteral(" · "))));
        if (p.withdrawn())
            for (int k = 0; k < m_table->columnCount(); ++k)
                m_table->item(i, k)->setForeground(palette().color(QPalette::Disabled, QPalette::Text));
    }
    m_table->resizeColumnsToContents();
    m_table->horizontalHeader()->setStretchLastSection(true);
    if (keep >= 0 && keep < m_table->rowCount())
        m_table->selectRow(keep);
    QString info = tr("%n participant(s)", nullptr, int(ids.size()));
    if (guests > 0)
        info += QLatin1String(", ") + tr("%n guest(s)", nullptr, guests);
    info += QLatin1String(". ");
    if (m_eventMode && m_event.type == events::Type::RoundRobin && m_event.started())
        info += tr("The round robin has started: nobody can join or leave the list any more, a player can only "
                   "withdraw.");
    else if (m_eventMode && m_event.type == events::Type::Swiss)
        info += tr("A late entry plays from the next round on (round %1 if it has no result yet).")
                    .arg(qMax(1, m_event.pairedRounds));
    else
        info += tr("Swiss system: the start list is sorted by rating when the tournament is created.");
    m_info->setText(info);
    updateButtons();
}

void ParticipantsEditor::updateButtons()
{
    const int row = selectedRow();
    const bool add = !m_eventMode || events::canAddParticipant(m_event);
    m_guest->setEnabled(add);
    m_profiles->setEnabled(add);
    m_csv->setEnabled(add);
    m_edit->setEnabled(row >= 0);
    m_remove->setEnabled(row >= 0 && (!m_eventMode || events::canRemoveParticipant(m_event)));
    if (m_eventMode) {
        const events::Participant p = m_event.participant(idAt(row));
        m_withdraw->setEnabled(row >= 0 && !p.withdrawn() && !m_event.finished());
        m_pause->setEnabled(row >= 0 && !p.withdrawn() && m_event.type == events::Type::Swiss && !m_event.finished());
    }
}

bool ParticipantsEditor::addOne(const QString &id, const events::Participant &p)
{
    if (m_eventMode) {
        if (!events::addParticipant(m_event, id, p))
            return false;
    } else {
        if (m_ids.contains(id))
            return false;
        m_ids << id;
        m_parts << p;
    }
    return true;
}

void ParticipantsEditor::addGuest()
{
    events::Participant p;
    ParticipantDialog dialog(p, false, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (addOne(events::newGuestId(), dialog.participant())) {
        fill();
        m_table->selectRow(m_table->rowCount() - 1);
        emit changed();
    }
}

void ParticipantsEditor::addProfiles()
{
    const QStringList present = m_eventMode ? m_event.players : m_ids;
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Players of the player management"));
    auto *list = new QListWidget(&dialog);
    for (const players::Profile &p : players::all()) {
        if (present.contains(p.id))
            continue;
        QString text = p.displayName();
        if (!p.club.isEmpty())
            text += QStringLiteral(" (%1)").arg(p.club);
        auto *it = new QListWidgetItem(text, list);
        it->setData(Qt::UserRole, p.id);
        it->setFlags(it->flags() | Qt::ItemIsUserCheckable);
        it->setCheckState(Qt::Unchecked);
    }
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    QPushButton *manage = buttons->addButton(tr("&Players..."), QDialogButtonBox::ResetRole);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(manage, &QPushButton::clicked, &dialog, [this, &dialog] {
        dialog.reject();
        emit managePlayersRequested();
    });
    auto *all = new QCheckBox(tr("&All"), &dialog);
    connect(all, &QCheckBox::toggled, list, [list](bool on) {
        for (int i = 0; i < list->count(); ++i)
            list->item(i)->setCheckState(on ? Qt::Checked : Qt::Unchecked);
    });
    auto *layout = new QVBoxLayout(&dialog);
    layout->addWidget(new QLabel(list->count() > 0 ? tr("Choose the players who take part:")
                                                   : tr("All players of the player management take part already."),
                                 &dialog));
    layout->addWidget(list, 1);
    layout->addWidget(all);
    layout->addWidget(buttons);
    dialog.resize(380, 420);
    if (dialog.exec() != QDialog::Accepted)
        return;
    int added = 0;
    for (int i = 0; i < list->count(); ++i)
        if (list->item(i)->checkState() == Qt::Checked) {
            const QString id = list->item(i)->data(Qt::UserRole).toString();
            if (addOne(id, events::participantOfProfile(id)))
                ++added;
        }
    if (added > 0) {
        fill();
        emit changed();
    }
}

void ParticipantsEditor::importCsv()
{
    const QString file = QFileDialog::getOpenFileName(this, tr("Import participants"), exportFolder(),
                                                      tr("Participant lists (*.csv *.txt);;All files (*)"));
    if (file.isEmpty())
        return;
    setExportFolder(file);
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("Import participants"), tr("Cannot read %1.").arg(QDir::toNativeSeparators(file)));
        return;
    }
    const QByteArray data = f.readAll();
    // UTF-8, else Windows-1252 (a list saved by a spreadsheet program on Windows)
    QString text = QString::fromUtf8(data);
    if (text.contains(QChar::ReplacementCharacter))
        text = QString::fromLatin1(data);
    const QVector<events::Participant> list = events::parseParticipantsCsv(text);
    if (list.isEmpty()) {
        QMessageBox::information(this, tr("Import participants"),
                                 tr("No participants found. Expected: one participant per line with name, club, Elo, "
                                    "DWZ (separated by semicolons, commas or tabs), or a header line that names the "
                                    "columns."));
        return;
    }
    const QStringList present = m_eventMode ? m_event.names : QStringList();
    QStringList names;
    for (const events::Participant &p : m_parts)
        names << p.name;
    names << present;
    int added = 0, skipped = 0;
    for (const events::Participant &p : list) {
        if (names.contains(p.name, Qt::CaseInsensitive)) {
            ++skipped;
            continue;
        }
        if (addOne(events::newGuestId(), p)) {
            names << p.name;
            ++added;
        }
    }
    fill();
    if (added > 0)
        emit changed();
    QString text2 = tr("%n participant(s) imported.", nullptr, added);
    if (skipped > 0)
        text2 += QLatin1Char(' ') + tr("%n name(s) were in the list already.", nullptr, skipped);
    QMessageBox::information(this, tr("Import participants"), text2);
}

void ParticipantsEditor::editSelected()
{
    const int row = selectedRow();
    const QString id = idAt(row);
    if (id.isEmpty())
        return;
    const bool profile = players::get(id).isValid();
    const events::Participant before = m_eventMode ? m_event.participant(id) : m_parts.value(row);
    ParticipantDialog dialog(before, profile, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    events::Participant p = dialog.participant();
    // withdrawal and pauses are not changed here
    p.withdrawnAfter = before.withdrawnAfter;
    p.pauses = before.pauses;
    p.mbchessElo = before.mbchessElo;
    if (m_eventMode) {
        const int i = m_event.indexOf(id);
        if (i < 0 || i >= m_event.participants.size())
            return;
        m_event.participants[i] = p;
        if (i < m_event.names.size())
            m_event.names[i] = p.name;
    } else {
        m_parts[row] = p;
    }
    fill();
    emit changed();
}

void ParticipantsEditor::removeSelected()
{
    const int row = selectedRow();
    const QString id = idAt(row);
    if (id.isEmpty())
        return;
    if (m_eventMode) {
        if (QMessageBox::question(this, tr("Remove participant"),
                                  tr("Remove %1 from the tournament? The games are paired again.")
                                      .arg(m_event.playerName(id)))
            != QMessageBox::Yes)
            return;
        if (!events::removeParticipant(m_event, id)) {
            QMessageBox::information(this, tr("Remove participant"),
                                     tr("Not possible any more (a tournament needs at least two players, and results "
                                        "are there already). The player can withdraw instead."));
            return;
        }
    } else {
        m_ids.removeAt(row);
        m_parts.removeAt(row);
    }
    fill();
    emit changed();
}

void ParticipantsEditor::withdrawSelected()
{
    const QString id = idAt(selectedRow());
    if (id.isEmpty() || !m_eventMode)
        return;
    const QString text = m_event.type == events::Type::Swiss
        ? tr("%1 withdraws from the tournament: an open game of round %2 is lost by forfeit, and %1 is not paired "
             "any more. The results so far stay.")
              .arg(m_event.playerName(id))
              .arg(m_event.pairedRounds)
        : tr("%1 withdraws from the tournament: all open games are lost by forfeit (+:-). The results so far stay.")
              .arg(m_event.playerName(id));
    if (QMessageBox::question(this, tr("Withdraw"), text) != QMessageBox::Yes)
        return;
    if (events::withdraw(m_event, id)) {
        fill();
        emit changed();
    }
}

void ParticipantsEditor::pauseSelected()
{
    const QString id = idAt(selectedRow());
    if (id.isEmpty() || !m_eventMode || m_event.type != events::Type::Swiss)
        return;
    const events::Participant p = m_event.participant(id);
    const int first = m_event.roundStarted(m_event.pairedRounds) ? m_event.pairedRounds + 1 : m_event.pairedRounds;
    QStringList items;
    QVector<int> rounds;
    for (int r = qMax(1, first); r <= m_event.rounds; ++r) {
        items << (p.pauses.contains(r) ? tr("Round %1: take back the pause").arg(r) : tr("Round %1").arg(r));
        rounds << r;
    }
    if (items.isEmpty()) {
        QMessageBox::information(this, tr("Pause"), tr("All rounds are paired and started."));
        return;
    }
    bool ok = false;
    const QString choice = QInputDialog::getItem(
        this, tr("Pause"),
        tr("%1 sits out (points for a pause: %2):").arg(p.name, events::pointsText(m_event.pausePoints)), items, 0,
        false, &ok);
    if (!ok)
        return;
    const int r = rounds.value(int(items.indexOf(choice)));
    if (events::setPause(m_event, id, r, !p.pauses.contains(r))) {
        fill();
        emit changed();
    }
}

// ---------------------------------------------------------------------------
// TiebreakEditor

TiebreakEditor::TiebreakEditor(QWidget *parent)
    : QWidget(parent)
{
    m_list = new QListWidget(this);
    m_help = new QLabel(this);
    m_help->setWordWrap(true);
    auto *up = new QToolButton(this);
    up->setArrowType(Qt::UpArrow);
    up->setToolTip(tr("Earlier"));
    auto *down = new QToolButton(this);
    down->setArrowType(Qt::DownArrow);
    down->setToolTip(tr("Later"));
    auto *side = new QVBoxLayout;
    side->addWidget(up);
    side->addWidget(down);
    side->addStretch(1);
    auto *row = new QHBoxLayout;
    row->addWidget(m_list, 1);
    row->addLayout(side);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(new QLabel(tr("Equal points are decided by these tie-breaks, from top to bottom:"), this));
    layout->addLayout(row, 1);
    layout->addWidget(m_help);
    connect(up, &QToolButton::clicked, this, [this] { move(-1); });
    connect(down, &QToolButton::clicked, this, [this] { move(1); });
    connect(m_list, &QListWidget::currentRowChanged, this, [this](int r) {
        m_help->setText(r >= 0 ? events::tiebreakHelp(m_list->item(r)->data(Qt::UserRole).toString()) : QString());
    });
}

void TiebreakEditor::setTiebreaks(const QStringList &keys)
{
    m_list->clear();
    QStringList order = keys;
    for (const QString &k : events::tiebreakKeys())
        if (!order.contains(k))
            order << k;
    for (const QString &k : order) {
        auto *it = new QListWidgetItem(QStringLiteral("%1 (%2)").arg(events::tiebreakName(k), events::tiebreakShort(k)), m_list);
        it->setData(Qt::UserRole, k);
        it->setFlags(it->flags() | Qt::ItemIsUserCheckable);
        it->setCheckState(keys.contains(k) ? Qt::Checked : Qt::Unchecked);
    }
    m_list->setCurrentRow(0);
}

QStringList TiebreakEditor::tiebreaks() const
{
    QStringList keys;
    for (int i = 0; i < m_list->count(); ++i)
        if (m_list->item(i)->checkState() == Qt::Checked)
            keys << m_list->item(i)->data(Qt::UserRole).toString();
    return keys;
}

void TiebreakEditor::move(int delta)
{
    const int r = m_list->currentRow();
    const int to = r + delta;
    if (r < 0 || to < 0 || to >= m_list->count())
        return;
    QListWidgetItem *it = m_list->takeItem(r);
    m_list->insertItem(to, it);
    m_list->setCurrentRow(to);
}

// ---------------------------------------------------------------------------
// TournamentSettingsDialog

namespace {

void fillPoints(QComboBox *box, double value, bool withHalf = true)
{
    box->addItem(QStringLiteral("1"), 1.0);
    if (withHalf)
        box->addItem(QStringLiteral("½"), 0.5);
    box->addItem(QStringLiteral("0"), 0.0);
    const int i = box->findData(value);
    box->setCurrentIndex(i >= 0 ? i : 0);
}

} // namespace

TournamentSettingsDialog::TournamentSettingsDialog(const events::Event &e, QWidget *parent)
    : QDialog(parent)
    , m_event(e)
{
    setWindowTitle(tr("Tournament settings"));
    m_name = new QLineEdit(e.name, this);
    m_site = new QLineEdit(e.site, this);
    m_arbiter = new QLineEdit(e.arbiter, this);
    m_rating = new QComboBox(this);
    for (events::RatingBase b : { events::RatingBase::Elo, events::RatingBase::Dwz, events::RatingBase::MbChess })
        m_rating->addItem(events::ratingBaseName(b), int(b));
    m_rating->setCurrentIndex(m_rating->findData(int(e.ratingBase)));
    m_rating->setToolTip(tr("For the start list of a new Swiss tournament and the rating columns, average rating of "
                            "the opponents and performance. A missing value is taken from the other ratings."));
    m_bye = new QComboBox(this);
    fillPoints(m_bye, e.byePoints);
    m_pause = new QComboBox(this);
    fillPoints(m_pause, e.pausePoints);
    m_tiebreaks = new TiebreakEditor(this);
    m_tiebreaks->setTiebreaks(e.tiebreaks);

    auto *form = new QFormLayout;
    form->addRow(tr("&Name:"), m_name);
    form->addRow(tr("&Town:"), m_site);
    form->addRow(tr("&Arbiter:"), m_arbiter);
    form->addRow(tr("&Rating:"), m_rating);
    if (e.type == events::Type::Swiss) {
        form->addRow(tr("Points for a &bye:"), m_bye);
        form->addRow(tr("Points for an announced &pause:"), m_pause);
    } else {
        m_bye->hide();
        m_pause->hide();
    }
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    if (e.isTournament())
        layout->addWidget(m_tiebreaks, 1);
    else
        m_tiebreaks->hide();
    layout->addWidget(buttons);
    resize(460, e.isTournament() ? 560 : 260);
}

void TournamentSettingsDialog::accept()
{
    if (!m_name->text().trimmed().isEmpty())
        m_event.name = m_name->text().trimmed();
    m_event.site = m_site->text().trimmed();
    m_event.arbiter = m_arbiter->text().trimmed();
    m_event.ratingBase = events::RatingBase(m_rating->currentData().toInt());
    m_event.byePoints = m_bye->currentData().toDouble();
    m_event.pausePoints = m_pause->currentData().toDouble();
    if (m_event.isTournament())
        m_event.tiebreaks = m_tiebreaks->tiebreaks();
    QDialog::accept();
}

// ---------------------------------------------------------------------------
// RoundSheetDialog

namespace {

enum Choice { Open = 0, WhiteWins, Draw, BlackWins, ForfeitWhite, ForfeitBlack, ForfeitBoth };

QStringList choiceTexts()
{
    return { QStringLiteral("–"),   QStringLiteral("1-0"), QStringLiteral("½-½"), QStringLiteral("0-1"),
             QStringLiteral("+:-"), QStringLiteral("-:+"), QStringLiteral("-:-") };
}

} // namespace

RoundSheetDialog::RoundSheetDialog(const events::Event &e, int round, QWidget *parent)
    : QDialog(parent)
    , m_event(e)
    , m_round(qBound(1, round, qMax(1, e.pairedRounds)))
{
    setWindowTitle(tr("Round sheet – %1").arg(e.name));
    m_roundBox = new QComboBox(this);
    m_table = new QTableWidget(this);
    m_table->verticalHeader()->hide();
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->setDefaultSectionSize(fontMetrics().height() + 14);
    m_info = new QLabel(this);
    m_info->setWordWrap(true);
    m_colours = new QPushButton(tr("Swap &colours"), this);
    m_opponents = new QPushButton(tr("Swap &opponents"), this);
    m_opponents->setToolTip(tr("Select two games of this round: their Black players change places"));
    m_again = new QPushButton(tr("Pair &again"), this);
    m_again->setToolTip(tr("Swiss system: pairs this round again (no result in it yet)"));
    auto *print = new QPushButton(tr("Pairing &list..."), this);
    print->setToolTip(tr("The pairings of this round as PDF or HTML, to hang up"));
    m_playButton = new QPushButton(tr("&Play here"), this);
    m_playButton->setToolTip(tr("Plays the selected game on this computer (also on a DGT board)"));

    auto *top = new QHBoxLayout;
    top->addWidget(new QLabel(tr("&Round:"), this));
    qobject_cast<QLabel *>(top->itemAt(0)->widget())->setBuddy(m_roundBox);
    top->addWidget(m_roundBox);
    top->addStretch(1);
    top->addWidget(print);
    auto *edit = new QHBoxLayout;
    edit->addWidget(m_colours);
    edit->addWidget(m_opponents);
    edit->addWidget(m_again);
    edit->addStretch(1);
    edit->addWidget(m_playButton);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto *layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(m_table, 1);
    layout->addLayout(edit);
    layout->addWidget(m_info);
    layout->addWidget(buttons);
    resize(760, 520);

    for (int r = 1; r <= qMax(1, m_event.pairedRounds); ++r)
        m_roundBox->addItem(tr("%1 of %2").arg(r).arg(m_event.rounds), r);
    m_roundBox->setCurrentIndex(m_round - 1);
    connect(m_roundBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int i) {
        if (apply())
            events::save(m_event);
        m_round = i + 1;
        fill();
    });
    connect(m_table, &QTableWidget::itemSelectionChanged, this, &RoundSheetDialog::updateButtons);
    connect(m_colours, &QPushButton::clicked, this, &RoundSheetDialog::swapColours);
    connect(m_opponents, &QPushButton::clicked, this, &RoundSheetDialog::swapOpponents);
    connect(m_again, &QPushButton::clicked, this, &RoundSheetDialog::pairAgain);
    connect(print, &QPushButton::clicked, this, &RoundSheetDialog::printList);
    connect(m_playButton, &QPushButton::clicked, this, [this] {
        const QVector<int> sel = selectedPairings();
        if (sel.size() != 1)
            return;
        apply();
        events::save(m_event);
        m_play = sel.first();
        QDialog::accept();
    });
    fill();
}

int RoundSheetDialog::choiceOf(const events::Pairing &p) const
{
    if (!p.played())
        return Open;
    switch (p.forfeit) {
    case events::Forfeit::WhiteWins: return ForfeitWhite;
    case events::Forfeit::BlackWins: return ForfeitBlack;
    case events::Forfeit::Both: return ForfeitBoth;
    case events::Forfeit::None: break;
    }
    return p.whiteScore > 0.75 ? WhiteWins : p.whiteScore > 0.25 ? Draw : BlackWins;
}

void RoundSheetDialog::fill()
{
    const QVector<events::Standing> table = events::standings(m_event);
    QHash<QString, double> before;
    for (const events::Standing &s : table)
        before.insert(s.id, m_round >= 2 && m_round - 2 < s.afterRound.size() ? s.afterRound.at(m_round - 2) : 0.0);
    m_rows.clear();
    for (int i = 0; i < m_event.pairings.size(); ++i)
        if (m_event.pairings.at(i).round == m_round)
            m_rows << i;
    m_table->clear();
    const QStringList headers{ tr("Board"), tr("White"), tr("Pts."), tr("Black"), tr("Pts."), tr("Result"), tr("Note") };
    m_table->setColumnCount(int(headers.size()));
    m_table->setHorizontalHeaderLabels(headers);
    m_table->setRowCount(int(m_rows.size()));
    int open = 0;
    for (int r = 0; r < m_rows.size(); ++r) {
        const events::Pairing &p = m_event.pairings.at(m_rows.at(r));
        auto name = [this](const QString &id) {
            const events::Participant part = m_event.participant(id);
            const int rating = events::ratingOf(m_event, id);
            QString n = part.title.isEmpty() ? part.name : part.title + QLatin1Char(' ') + part.name;
            if (rating > 0)
                n += QStringLiteral(" (%1)").arg(rating);
            return n;
        };
        m_table->setItem(r, 0, cell(QString::number(p.board), Qt::AlignCenter));
        m_table->setItem(r, 1, cell(name(p.white)));
        m_table->setItem(r, 2, cell(events::pointsText(before.value(p.white)), Qt::AlignCenter));
        if (p.isBye()) {
            m_table->setItem(r, 3, cell(p.absent ? tr("(pause)") : tr("(bye)")));
            m_table->setItem(r, 4, cell(QString()));
            m_table->setItem(r, 5, cell(events::resultText(p), Qt::AlignCenter));
            m_table->setItem(r, 6, cell(QString()));
            continue;
        }
        m_table->setItem(r, 3, cell(name(p.black)));
        m_table->setItem(r, 4, cell(events::pointsText(before.value(p.black)), Qt::AlignCenter));
        auto *box = new QComboBox(m_table);
        box->addItems(choiceTexts());
        box->setCurrentIndex(choiceOf(p));
        box->setProperty("initial", choiceOf(p));
        box->setEnabled(!p.played() || events::canCorrect(m_event, m_rows.at(r)));
        box->setToolTip(tr("+:- and -:+ = won by forfeit (no game), -:- = both lost by forfeit"));
        m_table->setCellWidget(r, 5, box);
        QString note;
        if (!p.playingOn.isEmpty() && !p.played())
            note = tr("being played on %1").arg(p.playingOn);
        else if (p.played() && p.isForfeit())
            note = tr("forfeit");
        else if (p.played() && p.byHand)
            note = tr("entered by hand");
        else if (p.played())
            note = tr("game in the database");
        m_table->setItem(r, 6, cell(note));
        if (!p.played())
            ++open;
    }
    m_table->resizeColumnsToContents();
    m_table->setColumnWidth(5, qMax(m_table->columnWidth(5), fontMetrics().horizontalAdvance(QStringLiteral("½-½")) + 60));
    m_table->horizontalHeader()->setStretchLastSection(true);
    QString info = open > 0 ? tr("%n game(s) of this round still open.", nullptr, open) : tr("This round is complete.");
    if (m_event.type == events::Type::Swiss && m_round == m_event.pairedRounds && m_event.pairedRounds < m_event.rounds)
        info += QLatin1Char(' ') + tr("When all results are in, round %1 is paired.").arg(m_round + 1);
    if (m_event.type == events::Type::Swiss && m_round < m_event.pairedRounds)
        info += QLatin1Char(' ') + tr("Results of this round cannot be changed any more: the next round is paired.");
    m_info->setText(info);
    updateButtons();
}

QVector<int> RoundSheetDialog::selectedPairings() const
{
    QVector<int> list;
    QSet<int> rows;
    for (QTableWidgetItem *it : m_table->selectedItems())
        rows << it->row();
    for (int r : rows)
        if (r >= 0 && r < m_rows.size())
            list << m_rows.at(r);
    std::sort(list.begin(), list.end());
    return list;
}

void RoundSheetDialog::updateButtons()
{
    const QVector<int> sel = selectedPairings();
    m_colours->setEnabled(sel.size() == 1 && events::canEditPairing(m_event, sel.first()));
    m_opponents->setEnabled(sel.size() == 2 && events::canEditPairing(m_event, sel.at(0))
                            && events::canEditPairing(m_event, sel.at(1)));
    m_again->setVisible(m_event.type == events::Type::Swiss);
    m_again->setEnabled(m_round == m_event.pairedRounds && events::canRepairRound(m_event));
    bool playable = sel.size() == 1;
    if (playable) {
        const events::Pairing &p = m_event.pairings.at(sel.first());
        playable = !p.played() && !p.isBye();
    }
    m_playButton->setEnabled(playable);
}

bool RoundSheetDialog::apply()
{
    bool changed = false;
    QVector<QPair<int, int>> fresh; // new results after the corrections
    for (int r = 0; r < m_rows.size(); ++r) {
        auto *box = qobject_cast<QComboBox *>(m_table->cellWidget(r, 5));
        if (!box)
            continue;
        const int choice = box->currentIndex();
        if (choice == box->property("initial").toInt())
            continue;
        const int index = m_rows.at(r);
        const events::Pairing &p = m_event.pairings.at(index);
        if (p.played()) {
            double score = -1;
            events::Forfeit f = events::Forfeit::None;
            switch (choice) {
            case WhiteWins: score = 1; break;
            case Draw: score = 0.5; break;
            case BlackWins: score = 0; break;
            case ForfeitWhite: score = 1; f = events::Forfeit::WhiteWins; break;
            case ForfeitBlack: score = 0; f = events::Forfeit::BlackWins; break;
            case ForfeitBoth: score = 0; f = events::Forfeit::Both; break;
            default: break;
            }
            if (events::correctResult(m_event, index, score, f))
                changed = true;
        } else if (choice != Open) {
            fresh << qMakePair(index, choice);
        }
    }
    for (const auto &pr : std::as_const(fresh)) {
        double score = 0;
        events::Forfeit f = events::Forfeit::None;
        switch (pr.second) {
        case WhiteWins: score = 1; break;
        case Draw: score = 0.5; break;
        case BlackWins: score = 0; break;
        case ForfeitWhite: f = events::Forfeit::WhiteWins; break;
        case ForfeitBlack: f = events::Forfeit::BlackWins; break;
        case ForfeitBoth: f = events::Forfeit::Both; break;
        default: break;
        }
        if (events::setResult(m_event, pr.first, score, true, f))
            changed = true;
    }
    return changed;
}

void RoundSheetDialog::accept()
{
    const int roundsBefore = m_event.pairedRounds;
    apply();
    events::save(m_event);
    if (m_event.pairedRounds > roundsBefore) {
        // the next round was paired: show it
        QMessageBox::information(this, windowTitle(),
                                 tr("Round %1 is complete. Round %2 is paired.").arg(roundsBefore).arg(m_event.pairedRounds));
        const QSignalBlocker block(m_roundBox);
        m_roundBox->clear();
        for (int r = 1; r <= m_event.pairedRounds; ++r)
            m_roundBox->addItem(tr("%1 of %2").arg(r).arg(m_event.rounds), r);
        m_round = m_event.pairedRounds;
        m_roundBox->setCurrentIndex(m_round - 1);
        fill();
        return;
    }
    QDialog::accept();
}

void RoundSheetDialog::swapColours()
{
    const QVector<int> sel = selectedPairings();
    if (sel.size() == 1 && events::swapColours(m_event, sel.first())) {
        events::save(m_event);
        fill();
    }
}

void RoundSheetDialog::swapOpponents()
{
    const QVector<int> sel = selectedPairings();
    if (sel.size() == 2 && events::swapOpponents(m_event, sel.at(0), sel.at(1))) {
        events::save(m_event);
        fill();
    }
}

void RoundSheetDialog::pairAgain()
{
    if (QMessageBox::question(this, windowTitle(), tr("Pair round %1 again?").arg(m_round)) != QMessageBox::Yes)
        return;
    if (events::repairRound(m_event)) {
        events::save(m_event);
        fill();
    }
}

void RoundSheetDialog::printList()
{
    QString selected;
    const QString base = exportFolder() + QLatin1Char('/') + safeFileName(m_event.name)
        + QStringLiteral(" - ") + tr("Round %1").arg(m_round);
    const QString file = QFileDialog::getSaveFileName(this, tr("Pairing list"), base + QStringLiteral(".pdf"),
                                                      tr("PDF (*.pdf);;HTML (*.html)"), &selected);
    if (file.isEmpty())
        return;
    setExportFolder(file);
    const QString html = events::roundHtml(m_event, m_round);
    const bool ok = file.endsWith(QLatin1String(".html"), Qt::CaseInsensitive) ? events::writeText(html, file)
                                                                               : events::writePdf(html, file);
    if (!ok)
        QMessageBox::warning(this, tr("Pairing list"), tr("Cannot write %1.").arg(QDir::toNativeSeparators(file)));
}

} // namespace tournament
