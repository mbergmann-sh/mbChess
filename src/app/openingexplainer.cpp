// SPDX-License-Identifier: GPL-3.0-or-later
#include "openingexplainer.h"
#include "fontutil.h"

#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QTextBrowser>
#include <QVBoxLayout>

OpeningExplainer::OpeningExplainer(QWidget *parent) : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    m_title = new QLabel(this);
    QFont bold = m_title->font();
    bold.setBold(true);
    m_title->setFont(bold);
    m_title->setWordWrap(true);
    m_moves = new QLabel(this);
    m_moves->setWordWrap(true);
    m_text = new QTextBrowser(this);
    m_text->setOpenExternalLinks(false);
    QFont big = m_text->font();
    fontutil::scale(big, 1.15);
    m_text->setFont(big);
    m_back = new QPushButton(this);
    m_forward = new QPushButton(this);
    m_practise = new QPushButton(this);
    connect(m_back, &QPushButton::clicked, this, &OpeningExplainer::backRequested);
    connect(m_forward, &QPushButton::clicked, this, &OpeningExplainer::forwardRequested);
    connect(m_practise, &QPushButton::clicked, this, &OpeningExplainer::practiseRequested);
    auto *buttons = new QGridLayout;
    buttons->addWidget(m_back, 0, 0);
    buttons->addWidget(m_forward, 0, 1);
    buttons->addWidget(m_practise, 1, 0, 1, 2);
    layout->addWidget(m_title);
    layout->addWidget(m_moves);
    layout->addWidget(m_text, 1);
    layout->addLayout(buttons);
    retranslate();
}

void OpeningExplainer::retranslate()
{
    m_back->setText(tr("◀ &Back"));
    m_forward->setText(tr("&Forward ▶"));
    m_practise->setText(tr("&Practise this opening now"));
    m_back->setToolTip(tr("One move back (left arrow key)"));
    m_forward->setToolTip(tr("One move forward along the main line (right arrow key); click a move in the "
                             "notation to follow a variation"));
    m_title->setText(m_name);
}

void OpeningExplainer::setOpening(const QString &name)
{
    m_name = name;
    m_title->setText(name);
    m_practise->setEnabled(true);
}

void OpeningExplainer::setPosition(const QString &moves, const QString &text, bool atStart, bool atEnd)
{
    m_moves->setText(moves);
    m_moves->setVisible(!moves.isEmpty());
    m_text->setPlainText(text.isEmpty() ? tr("(No explanation for this move. Go on with \"Forward\".)") : text);
    m_back->setEnabled(!atStart);
    m_forward->setEnabled(!atEnd);
}

void OpeningExplainer::setEnded()
{
    m_moves->hide();
    m_text->setPlainText(tr("Another game is on the board now. Choose \"Explain and play through\" under "
                            "Training > Openings to see an opening again."));
    m_back->setEnabled(false);
    m_forward->setEnabled(false);
    m_practise->setEnabled(false);
}
