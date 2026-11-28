// SPDX-License-Identifier: GPL-3.0-or-later
#include "onlinepanel.h"

#include <net/lan.h>

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSettings>
#include <QSpinBox>
#include <QVBoxLayout>

using mbc::net::Session;

OnlinePanel::OnlinePanel(QWidget *parent) : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    m_status = new QLabel(this);
    QFont bold = m_status->font();
    bold.setBold(true);
    m_status->setFont(bold);
    m_status->setWordWrap(true);
    m_gameInfo = new QLabel(this);
    m_gameInfo->setWordWrap(true);

    m_drawRow = new QWidget(this);
    auto *drawLayout = new QHBoxLayout(m_drawRow);
    drawLayout->setContentsMargins(0, 0, 0, 0);
    m_drawLabel = new QLabel(m_drawRow);
    m_drawLabel->setFont(bold);
    m_drawAccept = new QPushButton(m_drawRow);
    m_drawDecline = new QPushButton(m_drawRow);
    drawLayout->addWidget(m_drawLabel, 1);
    drawLayout->addWidget(m_drawAccept);
    drawLayout->addWidget(m_drawDecline);
    m_drawRow->hide();
    connect(m_drawAccept, &QPushButton::clicked, this, [this] {
        setDrawOffered(false);
        emit drawRequested();
    });
    connect(m_drawDecline, &QPushButton::clicked, this, [this] {
        setDrawOffered(false);
        emit declineDrawRequested();
    });

    m_draw = new QPushButton(this);
    m_resign = new QPushButton(this);
    m_abort = new QPushButton(this);
    m_rematch = new QPushButton(this);
    m_invite = new QPushButton(this);
    m_disconnect = new QPushButton(this);
    connect(m_draw, &QPushButton::clicked, this, &OnlinePanel::drawRequested);
    connect(m_resign, &QPushButton::clicked, this, &OnlinePanel::resignRequested);
    connect(m_abort, &QPushButton::clicked, this, &OnlinePanel::abortRequested);
    connect(m_rematch, &QPushButton::clicked, this, &OnlinePanel::rematchRequested);
    connect(m_invite, &QPushButton::clicked, this, &OnlinePanel::inviteRequested);
    connect(m_disconnect, &QPushButton::clicked, this, &OnlinePanel::disconnectRequested);
    auto *buttons = new QGridLayout;
    buttons->addWidget(m_draw, 0, 0);
    buttons->addWidget(m_resign, 0, 1);
    buttons->addWidget(m_abort, 0, 2);
    buttons->addWidget(m_rematch, 1, 0);
    buttons->addWidget(m_invite, 1, 1);
    buttons->addWidget(m_disconnect, 1, 2);

    // looking for a game
    m_seekBox = new QGroupBox(this);
    auto *seekLayout = new QGridLayout(m_seekBox);
    m_minutesLabel = new QLabel(m_seekBox);
    m_minutes = new QSpinBox(m_seekBox);
    m_minutes->setRange(0, 180);
    m_incrementLabel = new QLabel(m_seekBox);
    m_increment = new QSpinBox(m_seekBox);
    m_increment->setRange(0, 180);
    m_rated = new QCheckBox(m_seekBox);
    m_colorLabel = new QLabel(m_seekBox);
    m_color = new QComboBox(m_seekBox);
    m_color->addItems({ QString(), QString(), QString() });
    m_opponentLabel = new QLabel(m_seekBox);
    m_opponent = new QLineEdit(m_seekBox);
    m_opponent->setClearButtonEnabled(true);
    m_seek = new QPushButton(m_seekBox);
    m_unseek = new QPushButton(m_seekBox);
    seekLayout->addWidget(m_minutesLabel, 0, 0);
    seekLayout->addWidget(m_minutes, 0, 1);
    seekLayout->addWidget(m_incrementLabel, 0, 2);
    seekLayout->addWidget(m_increment, 0, 3);
    seekLayout->addWidget(m_colorLabel, 1, 0);
    seekLayout->addWidget(m_color, 1, 1);
    seekLayout->addWidget(m_rated, 1, 2, 1, 2);
    seekLayout->addWidget(m_opponentLabel, 2, 0);
    seekLayout->addWidget(m_opponent, 2, 1, 1, 3);
    seekLayout->addWidget(m_seek, 3, 0, 1, 2);
    seekLayout->addWidget(m_unseek, 3, 2, 1, 2);
    QSettings st;
    m_minutes->setValue(st.value(QStringLiteral("online/seekMinutes"), 10).toInt());
    m_increment->setValue(st.value(QStringLiteral("online/seekIncrement"), 5).toInt());
    m_rated->setChecked(st.value(QStringLiteral("online/seekRated"), false).toBool());
    m_color->setCurrentIndex(qBound(0, st.value(QStringLiteral("online/seekColor"), 0).toInt(), 2));
    connect(m_seek, &QPushButton::clicked, this, [this] {
        saveSeekParams();
        emit seekRequested();
    });
    connect(m_unseek, &QPushButton::clicked, this, [this] {
        if (m_session)
            m_session->cancelSeek();
    });
    connect(m_opponent, &QLineEdit::returnPressed, m_seek, &QPushButton::click);

    m_offersLabel = new QLabel(this);
    m_offers = new QListWidget(this);
    m_offers->setMinimumHeight(60);
    m_accept = new QPushButton(this);
    m_decline = new QPushButton(this);
    connect(m_offers, &QListWidget::itemDoubleClicked, this, &OnlinePanel::acceptSelectedOffer);
    connect(m_offers, &QListWidget::currentRowChanged, this, &OnlinePanel::refresh);
    connect(m_accept, &QPushButton::clicked, this, &OnlinePanel::acceptSelectedOffer);
    connect(m_decline, &QPushButton::clicked, this, &OnlinePanel::declineSelectedOffer);
    auto *offerButtons = new QHBoxLayout;
    offerButtons->addWidget(m_accept);
    offerButtons->addWidget(m_decline);

    m_console = new QPlainTextEdit(this);
    m_console->setReadOnly(true);
    m_console->setMaximumBlockCount(3000);
    m_console->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    QFont mono(QStringLiteral("monospace"));
    mono.setStyleHint(QFont::TypeWriter);
    mono.setPointSizeF(font().pointSizeF() * 0.9);
    m_console->setFont(mono);
    m_input = new QLineEdit(this);
    m_send = new QPushButton(this);
    connect(m_input, &QLineEdit::returnPressed, this, &OnlinePanel::sendInput);
    connect(m_send, &QPushButton::clicked, this, &OnlinePanel::sendInput);
    auto *inputRow = new QHBoxLayout;
    inputRow->addWidget(m_input, 1);
    inputRow->addWidget(m_send);

    layout->addWidget(m_status);
    layout->addWidget(m_gameInfo);
    layout->addWidget(m_drawRow);
    layout->addLayout(buttons);
    layout->addWidget(m_seekBox);
    layout->addWidget(m_offersLabel);
    layout->addWidget(m_offers, 1);
    layout->addLayout(offerButtons);
    layout->addWidget(m_console, 2);
    layout->addLayout(inputRow);
    retranslate();
}

void OnlinePanel::setSession(Session *session)
{
    if (m_session)
        disconnect(m_session, nullptr, this, nullptr);
    m_session = session;
    m_seeking = false;
    m_drawRow->hide();
    if (session) {
        connect(session, &Session::stateChanged, this, &OnlinePanel::refresh);
        connect(session, &Session::offersChanged, this, &OnlinePanel::fillOffers);
        connect(session, &Session::seeking, this, &OnlinePanel::setSeeking);
        if (auto *lan = qobject_cast<mbc::net::LanSession *>(session))
            connect(lan, &mbc::net::LanSession::peerChanged, this, &OnlinePanel::refresh);
        connect(session, &QObject::destroyed, this, [this] {
            m_session = nullptr;
            refresh();
        });
    }
    fillOffers();
    refresh();
}

void OnlinePanel::retranslate()
{
    m_drawAccept->setText(tr("&Accept"));
    m_drawDecline->setText(tr("Decline"));
    m_draw->setText(tr("Offer &draw"));
    m_resign->setText(tr("Resign"));
    m_abort->setText(tr("Abort"));
    m_abort->setToolTip(tr("Ends the game without a result (only possible in the first moves)"));
    m_rematch->setText(tr("Re&match"));
    m_invite->setText(tr("Invite by &email..."));
    m_invite->setToolTip(tr("Opens your mail program with an invitation to a game, for one opponent"));
    m_disconnect->setText(tr("Dis&connect"));
    m_seekBox->setTitle(tr("Look for a game"));
    m_minutesLabel->setText(tr("Minutes:"));
    m_incrementLabel->setText(tr("+ seconds:"));
    m_rated->setText(tr("rated"));
    m_colorLabel->setText(tr("Colour:"));
    m_color->setItemText(0, tr("random"));
    m_color->setItemText(1, tr("White"));
    m_color->setItemText(2, tr("Black"));
    m_opponentLabel->setText(tr("Opponent:"));
    m_seek->setText(tr("&Look for a game"));
    m_unseek->setText(tr("Stop looking"));
    m_offersLabel->setText(tr("Open seeks and challenges (double-click to play):"));
    m_accept->setText(tr("&Play"));
    m_decline->setText(tr("Decline challenge"));
    m_send->setText(tr("Send"));
    refresh();
}

void OnlinePanel::refresh()
{
    const bool there = m_session != nullptr;
    const bool connected = there && m_session->isConnected();
    const bool playing = there && m_session->inGame();
    const QString service = there ? m_session->serviceName() : QString();
    const auto *lan = qobject_cast<const mbc::net::LanSession *>(m_session);
    QString status;
    if (!there) {
        status = tr("Not connected. Menu Online: FICS, Lichess or a game with another mbChess.");
    } else {
        switch (m_session->state()) {
        case Session::State::Disconnected: status = tr("%1: not connected").arg(service); break;
        case Session::State::Connecting: status = tr("%1: connecting ...").arg(service); break;
        case Session::State::LoggingIn: status = tr("%1: logging in ...").arg(service); break;
        case Session::State::Online:
            status = m_session->userName().isEmpty() ? tr("%1: connected").arg(service)
                                                     : tr("%1: connected as %2").arg(service, m_session->userName());
            if (m_seeking)
                status += QLatin1Char('\n') + tr("Looking for an opponent ...");
            if (lan && !lan->statusDetail().isEmpty())
                status += QLatin1Char('\n') + lan->statusDetail();
            break;
        case Session::State::Playing:
            status = tr("%1: game running").arg(service);
            break;
        }
    }
    m_status->setText(status);
    if (there && (playing || !m_session->game().white.isEmpty())) {
        const mbc::net::GameStart &g = m_session->game();
        auto withRating = [](const QString &name, int rating) {
            return rating > 0 ? QStringLiteral("%1 (%2)").arg(name).arg(rating) : name;
        };
        QString info = tr("%1 against %2").arg(withRating(g.white, g.whiteRating), withRating(g.black, g.blackRating));
        if (g.baseMs > 0 || g.incrementMs > 0)
            info += QStringLiteral(", %1+%2").arg(g.baseMs / 60000).arg(g.incrementMs / 1000);
        if (!lan)
            info += g.rated ? tr(", rated") : tr(", unrated");
        info += QLatin1Char('\n') + (g.localColor == mbc::White ? tr("You play White.") : tr("You play Black."));
        m_gameInfo->setText(info);
        m_gameInfo->show();
    } else {
        m_gameInfo->hide();
    }
    m_draw->setEnabled(playing);
    m_resign->setEnabled(playing);
    m_abort->setEnabled(playing && m_session->moves().size() < 2);
    m_rematch->setEnabled(there && m_session->canRematch());
    m_invite->setEnabled(lan ? lan->isHost() && connected : (service != QLatin1String("FICS") || connected));
    m_disconnect->setEnabled(there && m_session->state() != Session::State::Disconnected);

    const bool seekable = there && service != QLatin1String("mbChess");
    m_seekBox->setVisible(seekable);
    m_seekBox->setEnabled(connected && !playing);
    m_seek->setEnabled(!m_seeking);
    m_unseek->setEnabled(m_seeking);
    const bool hasOffers = there && service == QLatin1String("FICS");
    m_offersLabel->setVisible(hasOffers || (there && !m_session->offers().isEmpty()));
    m_offers->setVisible(m_offersLabel->isVisible());
    const int row = m_offers->currentRow();
    const bool challenge = there && row >= 0 && row < m_session->offers().size() && m_session->offers().at(row).challenge;
    m_accept->setVisible(m_offers->isVisible());
    m_decline->setVisible(m_offers->isVisible());
    m_accept->setEnabled(connected && !playing && row >= 0);
    m_decline->setEnabled(connected && challenge);
    m_input->setEnabled(connected);
    m_send->setEnabled(connected);
    m_input->setPlaceholderText(service == QLatin1String("FICS") ? tr("FICS command, e.g. \"say hello\" or \"finger\"")
                                                                 : tr("Message to the opponent"));
    m_opponent->setPlaceholderText(service == QLatin1String("Lichess")
                                       ? tr("empty: anyone (seek), else challenge this Lichess player")
                                       : tr("empty: anyone (seek), else challenge this player"));
}

void OnlinePanel::fillOffers()
{
    const QString current = m_offers->currentItem() ? m_offers->currentItem()->data(Qt::UserRole).toString() : QString();
    m_offers->clear();
    if (m_session) {
        for (const mbc::net::Offer &o : m_session->offers()) {
            auto *item = new QListWidgetItem((o.challenge ? tr("Challenge: ") : QString()) + o.text(), m_offers);
            item->setData(Qt::UserRole, o.id);
            if (o.challenge) {
                QFont f = item->font();
                f.setBold(true);
                item->setFont(f);
            }
            if (o.id == current)
                m_offers->setCurrentItem(item);
        }
    }
    refresh();
}

void OnlinePanel::acceptSelectedOffer()
{
    if (!m_session || !m_offers->currentItem() || m_session->inGame())
        return;
    m_session->acceptOffer(m_offers->currentItem()->data(Qt::UserRole).toString());
}

void OnlinePanel::declineSelectedOffer()
{
    if (!m_session || !m_offers->currentItem())
        return;
    m_session->declineOffer(m_offers->currentItem()->data(Qt::UserRole).toString());
}

void OnlinePanel::sendInput()
{
    const QString text = m_input->text().trimmed();
    if (!m_session || text.isEmpty())
        return;
    m_session->sendText(text);
    m_input->clear();
}

void OnlinePanel::addMessage(const QString &text, int kind)
{
    QString line = text.toHtmlEscaped();
    switch (kind) {
    case Session::Chat: line = QStringLiteral("<b>%1</b>").arg(line); break;
    case Session::Info: line = QStringLiteral("<i>%1</i>").arg(line); break;
    case Session::Error: line = QStringLiteral("<span style=\"color:#c03030\"><b>%1</b></span>").arg(line); break;
    case Session::Own: line = QStringLiteral("<span style=\"color:#3070c0\">%1</span>").arg(line); break;
    default: break;
    }
    QScrollBar *bar = m_console->verticalScrollBar();
    const bool atEnd = bar->value() >= bar->maximum() - 4;
    m_console->appendHtml(QStringLiteral("<span style=\"white-space:pre-wrap\">%1</span>").arg(line));
    if (atEnd)
        bar->setValue(bar->maximum());
}

void OnlinePanel::setDrawOffered(bool offered)
{
    m_drawLabel->setText(tr("Your opponent offers a draw."));
    m_drawRow->setVisible(offered);
}

void OnlinePanel::setSeeking(bool on)
{
    m_seeking = on;
    refresh();
}

mbc::net::SeekParams OnlinePanel::seekParams() const
{
    mbc::net::SeekParams p;
    p.minutes = m_minutes->value();
    p.incrementSec = m_increment->value();
    p.rated = m_rated->isChecked();
    p.color = m_color->currentIndex() == 1 ? QStringLiteral("white")
        : m_color->currentIndex() == 2     ? QStringLiteral("black")
                                           : QString();
    p.opponent = m_opponent->text().trimmed();
    return p;
}

void OnlinePanel::saveSeekParams() const
{
    QSettings st;
    st.setValue(QStringLiteral("online/seekMinutes"), m_minutes->value());
    st.setValue(QStringLiteral("online/seekIncrement"), m_increment->value());
    st.setValue(QStringLiteral("online/seekRated"), m_rated->isChecked());
    st.setValue(QStringLiteral("online/seekColor"), m_color->currentIndex());
}
