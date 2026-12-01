// SPDX-License-Identifier: GPL-3.0-or-later
#include "chessschooldialog.h"
#include "fontutil.h"

#include "boardwidget.h"
#include "engineanalysis.h"
#include "schoolengine.h"

#include <chesscore/kpk.h>
#include <chesscore/matesolver.h>
#include <chesscore/notation.h>

#include <QApplication>
#include <QButtonGroup>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QResizeEvent>
#include <QScreen>
#include <QScrollArea>
#include <QSettings>
#include <QSplitter>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <functional>
#include <memory>

using namespace mbc;

namespace {

constexpr int kOpponentDelayMs = 450;
constexpr int kFrameMs = 2200;      // automatic play: time per frame
constexpr int kMoveMs = 380;

const char *const kSolvedKey = "school/solved/";   // + chapter id: list of item indexes
const char *const kSeenKey = "school/seen/";       // + chapter id: tutorial pages seen
const char *const kLastKey = "school/last";        // "<chapter id>/<item>"

QString cardStyle()
{
    return QStringLiteral(
        "QFrame#schoolCard { background: #dce9ef; border-radius: 12px; }"
        "QLabel#schoolCardTitle { background: #4a8db4; color: white; font-weight: bold;"
        " border-top-left-radius: 12px; border-top-right-radius: 12px; padding: 8px; }"
        "QLabel#schoolCardText { color: #1e2a36; padding: 8px; }"
        "QFrame#schoolMascot { background: #e6f0f3; border: 1px solid #6b9bb3; border-radius: 8px; }"
        "QLabel#schoolMascotText { color: #1e2a36; padding: 6px; }");
}

int countPieces(const Position &pos, Color c, bool withKing = false)
{
    int n = 0;
    for (int sq = 0; sq < 64; ++sq) {
        const Piece pc = pos.pieceAt(sq);
        if (pc != NoPiece && colorOf(pc) == c && (withKing || typeOf(pc) != King))
            ++n;
    }
    return n;
}

int countType(const Position &pos, Color c, PieceType t)
{
    return popCount(pos.pieces(c, t));
}

} // namespace

QString ChessSchoolDialog::progressText()
{
    QSettings s;
    if (!s.contains(QLatin1String(kLastKey)))
        return QString();
    const QVector<SchoolChapter> course = school::loadCourse();
    int done = 0;
    for (const SchoolChapter &c : course) {
        const QStringList solved = s.value(QLatin1String(kSolvedKey) + c.id).toStringList();
        if (c.exerciseCount() > 0 && solved.size() >= c.exerciseCount())
            ++done;
    }
    return tr("%1 of %2 chapters done").arg(done).arg(course.size());
}

ChessSchoolDialog::ChessSchoolDialog(const EngineEntry &engine, const QString &boardTheme, const QString &pieceSet,
                                     const QString &pieceLetters, QWidget *parent)
    : QDialog(parent, Qt::Window)
    , m_engine(engine)
    , m_pieceLetters(pieceLetters)
    , m_playTimer(new QTimer(this))
{
    setWindowTitle(tr("Chess school"));
    setStyleSheet(cardStyle());
    QStringList errors;
    m_course = school::loadCourse(&errors);
    if (!errors.isEmpty())
        qWarning("chess school: %s", qPrintable(errors.join(QLatin1String("; "))));

    m_splitter = new QSplitter(this);
    m_tree = new QTreeWidget;
    m_tree->setHeaderHidden(true);
    m_tree->setColumnCount(2);
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_splitter->addWidget(m_tree);

    QWidget *page = new QWidget;
    QVBoxLayout *pageLayout = new QVBoxLayout(page);
    pageLayout->setContentsMargins(8, 4, 8, 4);

    QHBoxLayout *head = new QHBoxLayout;
    m_treeToggle = new QToolButton;
    m_treeToggle->setText(tr("Chapters"));
    m_treeToggle->setCheckable(true);
    m_treeToggle->setChecked(true);
    connect(m_treeToggle, &QToolButton::toggled, m_tree, &QWidget::setVisible);
    head->addWidget(m_treeToggle);
    m_heading = new QLabel;
    QFont hf = m_heading->font();
    fontutil::scale(hf, 1.45);
    hf.setBold(true);
    m_heading->setFont(hf);
    m_heading->setWordWrap(true);
    head->addWidget(m_heading, 1);
    m_progress = new QLabel;
    head->addWidget(m_progress);
    pageLayout->addLayout(head);

    m_text = new QLabel;
    m_text->setWordWrap(true);
    m_text->setTextFormat(Qt::RichText);
    pageLayout->addWidget(m_text);

    // start / end page of a chapter
    m_startPage = new QWidget;
    QVBoxLayout *sl = new QVBoxLayout(m_startPage);
    m_startText = new QLabel;
    m_startText->setWordWrap(true);
    m_startText->setTextFormat(Qt::RichText);
    m_startText->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    sl->addWidget(m_startText, 1);
    pageLayout->addWidget(m_startPage, 1);

    // board and card
    m_boardArea = new QWidget;
    m_boardRow = new QBoxLayout(QBoxLayout::LeftToRight, m_boardArea);
    m_boardRow->setContentsMargins(0, 0, 0, 0);
    m_board = new BoardWidget;
    m_board->setBoardTheme(boardTheme);
    m_board->setPieceSet(pieceSet);
    m_board->setAutoQueen(false);
    m_boardRow->addWidget(m_board, 3);
    m_card = new QFrame;
    m_card->setObjectName(QStringLiteral("schoolCard"));
    QVBoxLayout *cl = new QVBoxLayout(m_card);
    cl->setContentsMargins(0, 0, 0, 0);
    cl->setSpacing(0);
    m_cardTitle = new QLabel;
    m_cardTitle->setObjectName(QStringLiteral("schoolCardTitle"));
    m_cardTitle->setAlignment(Qt::AlignCenter);
    m_cardTitle->setWordWrap(true);
    m_cardText = new QLabel;
    m_cardText->setObjectName(QStringLiteral("schoolCardText"));
    m_cardText->setWordWrap(true);
    m_cardText->setTextFormat(Qt::RichText);
    m_cardText->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    cl->addWidget(m_cardTitle);
    cl->addWidget(m_cardText, 1);
    m_card->setMinimumWidth(200);
    m_card->setMaximumWidth(340);
    m_boardRow->addWidget(m_card, 1, Qt::AlignTop);
    pageLayout->addWidget(m_boardArea, 4);

    // animation player
    m_player = new QWidget;
    QHBoxLayout *pl = new QHBoxLayout(m_player);
    pl->setContentsMargins(0, 0, 0, 0);
    pl->addStretch();
    auto tool = [&](QStyle::StandardPixmap icon, const QString &tip) {
        QToolButton *b = new QToolButton;
        b->setIcon(style()->standardIcon(icon));
        b->setToolTip(tip);
        b->setIconSize(QSize(28, 28));
        b->setAutoRaise(true);
        pl->addWidget(b);
        return b;
    };
    m_first = tool(QStyle::SP_MediaSkipBackward, tr("To the beginning"));
    m_back = tool(QStyle::SP_MediaSeekBackward, tr("One step back"));
    m_play = tool(QStyle::SP_MediaPlay, tr("Play"));
    m_step = tool(QStyle::SP_MediaSeekForward, tr("One step forward"));
    m_pause = tool(QStyle::SP_MediaPause, tr("Pause"));
    pl->addStretch();
    connect(m_first, &QToolButton::clicked, this, [this] { m_playTimer->stop(); setFrame(0, false); });
    connect(m_back, &QToolButton::clicked, this, [this] { m_playTimer->stop(); setFrame(qMax(0, m_frame - 1), false); });
    connect(m_step, &QToolButton::clicked, this, [this] { m_playTimer->stop(); playStep(); });
    connect(m_play, &QToolButton::clicked, this, [this] {
        const SchoolLesson &l = m_course.at(m_chapter).items.at(m_item).lesson;
        if (m_frame >= l.frames.size() - 1)
            setFrame(0, false);
        m_playTimer->start(kFrameMs);
        playStep();
    });
    connect(m_pause, &QToolButton::clicked, m_playTimer, &QTimer::stop);
    connect(m_playTimer, &QTimer::timeout, this, &ChessSchoolDialog::playStep);
    pageLayout->addWidget(m_player);

    // exercise buttons
    m_exerciseButtons = new QWidget;
    QHBoxLayout *el = new QHBoxLayout(m_exerciseButtons);
    el->setContentsMargins(0, 0, 0, 0);
    el->addStretch();
    m_restart = new QPushButton(style()->standardIcon(QStyle::SP_BrowserReload), tr("Start again"));
    m_takeBack = new QPushButton(style()->standardIcon(QStyle::SP_ArrowBack), tr("Take back"));
    m_hint = new QPushButton(tr("Help"));
    m_solution = new QPushButton(tr("Show solution"));
    for (QPushButton *b : { m_restart, m_takeBack, m_hint, m_solution })
        el->addWidget(b);
    el->addStretch();
    connect(m_restart, &QPushButton::clicked, this, &ChessSchoolDialog::restartExercise);
    connect(m_takeBack, &QPushButton::clicked, this, &ChessSchoolDialog::takeBack);
    connect(m_hint, &QPushButton::clicked, this, &ChessSchoolDialog::showHint);
    connect(m_solution, &QPushButton::clicked, this, &ChessSchoolDialog::showSolution);
    pageLayout->addWidget(m_exerciseButtons);

    m_caption = new QLabel;
    m_caption->setWordWrap(true);
    m_caption->setTextFormat(Qt::RichText);
    m_caption->setAlignment(Qt::AlignCenter);
    m_caption->setMinimumHeight(m_caption->fontMetrics().height() * 2 + 6);
    QFont cf = m_caption->font();
    cf.setItalic(true);
    m_caption->setFont(cf);
    pageLayout->addWidget(m_caption);

    // quiz
    m_quiz = new QWidget;
    m_quizLayout = new QVBoxLayout(m_quiz);
    m_quizLayout->setContentsMargins(40, 0, 40, 0);
    m_quizGroup = new QButtonGroup(this);
    m_quizAnswer = new QPushButton(tr("Answer"));
    connect(m_quizAnswer, &QPushButton::clicked, this, &ChessSchoolDialog::answerQuiz);
    pageLayout->addWidget(m_quiz);

    // the instructor
    m_mascot = new QFrame;
    m_mascot->setObjectName(QStringLiteral("schoolMascot"));
    QHBoxLayout *ml = new QHBoxLayout(m_mascot);
    m_mascotImage = new QLabel;
    m_mascotImage->setFixedSize(96, 113);
    m_mascotImage->setScaledContents(true);
    m_mascotImage->setPixmap(QPixmap(QStringLiteral(":/images/tutor.png")));
    m_mascotText = new QLabel;
    m_mascotText->setObjectName(QStringLiteral("schoolMascotText"));
    m_mascotText->setWordWrap(true);
    m_mascotText->setTextFormat(Qt::RichText);
    ml->addWidget(m_mascotImage, 0, Qt::AlignTop);
    ml->addWidget(m_mascotText, 1);
    pageLayout->addWidget(m_mascot);

    // navigation
    QHBoxLayout *nav = new QHBoxLayout;
    m_resetChapter = new QPushButton(tr("Start the chapter again"));
    m_resetCourse = new QPushButton(tr("Reset the course..."));
    m_prev = new QPushButton(style()->standardIcon(QStyle::SP_ArrowLeft), tr("Back"));
    m_next = new QPushButton(style()->standardIcon(QStyle::SP_ArrowRight), tr("Next"));
    m_next->setDefault(true);
    QPushButton *close = new QPushButton(tr("Close"));
    nav->addWidget(m_resetChapter);
    nav->addWidget(m_resetCourse);
    nav->addStretch();
    nav->addWidget(m_prev);
    nav->addWidget(m_next);
    nav->addWidget(close);
    pageLayout->addLayout(nav);
    connect(m_prev, &QPushButton::clicked, this, &ChessSchoolDialog::previous);
    connect(m_next, &QPushButton::clicked, this, &ChessSchoolDialog::next);
    connect(close, &QPushButton::clicked, this, &ChessSchoolDialog::reject);
    connect(m_resetChapter, &QPushButton::clicked, this, [this] {
        if (m_course.isEmpty())
            return;
        QSettings s;
        s.remove(QLatin1String(kSolvedKey) + m_course.at(m_chapter).id);
        s.remove(QLatin1String(kSeenKey) + m_course.at(m_chapter).id);
        updateTreeItem(m_chapter);
        showPage(m_chapter, -1);
    });
    connect(m_resetCourse, &QPushButton::clicked, this, [this] {
        if (QMessageBox::question(this, tr("Chess school"),
                                  tr("Forget all solved exercises and start the course from the beginning?"))
            != QMessageBox::Yes)
            return;
        QSettings s;
        s.remove(QStringLiteral("school"));
        for (int i = 0; i < m_course.size(); ++i)
            updateTreeItem(i);
        showPage(0, -1);
    });

    m_splitter->addWidget(page);
    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 1);
    QVBoxLayout *top = new QVBoxLayout(this);
    top->setContentsMargins(4, 4, 4, 4);
    top->addWidget(m_splitter);

    connect(m_board, &BoardWidget::moveMade, this, &ChessSchoolDialog::onUserMove);
    connect(m_board, &BoardWidget::squareClicked, this, &ChessSchoolDialog::onSquareClicked);
    connect(m_board, &BoardWidget::animationFinished, this, [this] {
        if (!m_pendingMoves.isEmpty()) {
            const Move m = m_pendingMoves.takeFirst();
            const Position before = m_board->position();
            m_board->animateMove(before, m, kMoveMs);
        }
    });

    if (m_engine.isValid())
        m_analysis = new EngineAnalysis(this);

    fillTree();
    connect(m_tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item) {
        const QVariant c = item->data(0, Qt::UserRole);
        if (c.isValid())
            showPage(c.toInt(), item->data(0, Qt::UserRole + 1).toInt());
    });

    const QRect screen = QGuiApplication::primaryScreen()->availableGeometry();
    resize(qMin(1180, screen.width()), qMin(860, screen.height()));
    m_splitter->setSizes({ 260, 900 });

    // where the user stopped last time
    int chapter = 0, item = -1;
    const QString last = QSettings().value(QLatin1String(kLastKey)).toString();
    const int slash = last.lastIndexOf(QLatin1Char('/'));
    if (slash > 0) {
        for (int i = 0; i < m_course.size(); ++i)
            if (m_course.at(i).id == last.left(slash)) {
                chapter = i;
                item = last.mid(slash + 1).toInt();
            }
    }
    if (m_course.isEmpty()) {
        m_heading->setText(tr("No chapters found"));
        m_boardArea->hide();
        return;
    }
    showPage(chapter, item);
}

ChessSchoolDialog::~ChessSchoolDialog()
{
    if (m_analysis)
        m_analysis->stop();
}

void ChessSchoolDialog::reject()
{
    saveLast();
    if (m_analysis)
        m_analysis->stop();
    QDialog::reject();
}

void ChessSchoolDialog::resizeEvent(QResizeEvent *event)
{
    QDialog::resizeEvent(event);
    updateLayout();
}

void ChessSchoolDialog::updateLayout()
{
    // portrait (phones, tablets on end): the card under the board, the chapters hidden
    const bool narrow = width() < 820 || width() < height() * 0.9;
    m_boardRow->setDirection(narrow ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    m_card->setMaximumWidth(narrow ? QWIDGETSIZE_MAX : 340);
    static bool wasNarrow = false;
    if (narrow != wasNarrow) {
        m_treeToggle->setChecked(!narrow);
        wasNarrow = narrow;
    }
}

void ChessSchoolDialog::fillTree()
{
    m_tree->clear();
    m_treeItems.clear();
    QTreeWidgetItem *partItem = nullptr;
    int part = -1;
    for (int i = 0; i < m_course.size(); ++i) {
        const SchoolChapter &c = m_course.at(i);
        if (c.part != part) {
            part = c.part;
            partItem = new QTreeWidgetItem(m_tree, { school::partName(part) });
            QFont f = partItem->font(0);
            f.setBold(true);
            partItem->setFont(0, f);
            partItem->setFirstColumnSpanned(true);
            partItem->setExpanded(true);
        }
        QTreeWidgetItem *it = new QTreeWidgetItem(partItem);
        it->setData(0, Qt::UserRole, i);
        it->setData(0, Qt::UserRole + 1, -1);
        for (int k = 0; k < c.items.size(); ++k) {
            QTreeWidgetItem *sub = new QTreeWidgetItem(it, { c.items.at(k).title().text() });
            sub->setData(0, Qt::UserRole, i);
            sub->setData(0, Qt::UserRole + 1, k);
        }
        m_treeItems.append(it);
        updateTreeItem(i);
    }
}

void ChessSchoolDialog::updateTreeItem(int chapter)
{
    if (chapter < 0 || chapter >= m_treeItems.size())
        return;
    const SchoolChapter &c = m_course.at(chapter);
    QTreeWidgetItem *it = m_treeItems.at(chapter);
    int solved = 0;
    for (int k = 0; k < c.items.size(); ++k) {
        const bool ok = isSolved(chapter, k);
        if (!c.items.at(k).isLesson && ok)
            ++solved;
        QTreeWidgetItem *sub = it->child(k);
        if (sub)
            sub->setIcon(0, ok ? style()->standardIcon(QStyle::SP_DialogApplyButton) : QIcon());
    }
    const int n = c.exerciseCount();
    it->setText(0, QStringLiteral("%1. %2").arg(c.order).arg(c.title.text()));
    it->setText(1, n > 0 ? QStringLiteral("%1/%2").arg(solved).arg(n) : QString());
    it->setIcon(0, n > 0 && solved >= n ? style()->standardIcon(QStyle::SP_DialogApplyButton) : QIcon());
}

bool ChessSchoolDialog::isSolved(int chapter, int item) const
{
    const SchoolChapter &c = m_course.at(chapter);
    QSettings s;
    const bool lesson = c.items.at(item).isLesson;
    const QStringList list = s.value(QLatin1String(lesson ? kSeenKey : kSolvedKey) + c.id).toStringList();
    return list.contains(QString::number(item));
}

void ChessSchoolDialog::setSolved(int chapter, int item)
{
    const SchoolChapter &c = m_course.at(chapter);
    QSettings s;
    const QString key = QLatin1String(c.items.at(item).isLesson ? kSeenKey : kSolvedKey) + c.id;
    QStringList list = s.value(key).toStringList();
    if (!list.contains(QString::number(item))) {
        list << QString::number(item);
        s.setValue(key, list);
    }
    updateTreeItem(chapter);
}

void ChessSchoolDialog::saveLast()
{
    if (m_course.isEmpty())
        return;
    QSettings().setValue(QLatin1String(kLastKey), m_course.at(m_chapter).id + QLatin1Char('/') + QString::number(m_item));
}

const SchoolExercise &ChessSchoolDialog::exercise() const
{
    return m_course.at(m_chapter).items.at(m_item).exercise;
}

QString ChessSchoolDialog::san(const Position &pos, Move m) const
{
    return localizeSan(toSan(pos, m), m_pieceLetters);
}

// ---------------------------------------------------------------- navigation

void ChessSchoolDialog::showPage(int chapter, int item)
{
    if (m_course.isEmpty())
        return;
    m_playTimer->stop();
    m_pendingMoves.clear();
    m_busy = false;
    if (m_analysis && m_analysis->isRunning())
        m_analysis->pause();
    chapter = qBound(0, chapter, int(m_course.size()) - 1);
    const SchoolChapter &c = m_course.at(chapter);
    item = qBound(-1, item, int(c.items.size()));
    m_chapter = chapter;
    m_item = item;
    saveLast();

    m_board->clearMarks();
    m_board->clearOverlays();
    m_board->setSquareMode(false);
    m_quiz->hide();
    m_player->hide();
    m_exerciseButtons->hide();
    m_caption->clear();
    m_text->clear();
    m_mascot->hide();
    m_mascotImage->setPixmap(QPixmap(QStringLiteral(":/images/tutor.png")));

    if (QTreeWidgetItem *ti = m_treeItems.value(chapter)) {
        QTreeWidgetItem *sel = item >= 0 && item < ti->childCount() ? ti->child(item) : ti;
        m_tree->setCurrentItem(sel);
        ti->setExpanded(true);
    }

    if (item < 0 || item >= c.items.size()) {
        // start or end page of the chapter
        m_boardArea->hide();
        m_text->hide();
        m_startPage->show();
        m_heading->setText(QStringLiteral("%1. %2").arg(c.order).arg(c.title.text()));
        m_progress->setText(school::partName(c.part));
        QString html;
        if (item < 0) {
            html = QStringLiteral("<p>%1</p>").arg(school::toHtml(c.intro.text()));
            html += QStringLiteral("<p><b>%1</b></p><ol>").arg(tr("In this chapter:"));
            for (int k = 0; k < c.items.size(); ++k) {
                const SchoolItem &i = c.items.at(k);
                html += QStringLiteral("<li>%1%2 %3</li>")
                            .arg(i.isLesson ? tr("Tutorial: ") : tr("Exercise: "), i.title().text().toHtmlEscaped(),
                                 isSolved(chapter, k) ? QStringLiteral("&#10004;") : QString());
            }
            html += QStringLiteral("</ol><p>%1</p>").arg(tr("Click <b>Next</b> to begin."));
        } else {
            int solved = 0;
            for (int k = 0; k < c.items.size(); ++k)
                if (!c.items.at(k).isLesson && isSolved(chapter, k))
                    ++solved;
            html = QStringLiteral("<h3>%1</h3>").arg(tr("End of the chapter"));
            if (c.exerciseCount() > 0)
                html += QStringLiteral("<p>%1</p>").arg(tr("You solved %1 of %2 exercises.").arg(solved).arg(c.exerciseCount()));
            if (chapter + 1 < m_course.size())
                html += QStringLiteral("<p>%1</p>").arg(tr("Next chapter: <b>%1</b>").arg(m_course.at(chapter + 1).title.text().toHtmlEscaped()));
            else
                html += QStringLiteral("<p>%1</p>").arg(tr("That was the last chapter. Congratulations, you have finished the chess school!"));
        }
        m_startText->setText(html);
        if (item >= c.items.size() && !c.summary.isEmpty()) {
            m_mascotText->setText(school::toHtml(c.summary.text()));
            m_mascot->show();
        }
        updateNavigation();
        return;
    }

    m_startPage->hide();
    m_boardArea->show();
    const SchoolItem &it = c.items.at(item);
    m_heading->setText(QStringLiteral("%1. %2").arg(c.order).arg(c.title.text()));
    int exNo = 0, exCount = 0, lessonNo = 0, lessonCount = 0;
    for (int k = 0; k < c.items.size(); ++k) {
        if (c.items.at(k).isLesson) {
            ++lessonCount;
            if (k <= item)
                ++lessonNo;
        } else {
            ++exCount;
            if (k <= item)
                ++exNo;
        }
    }
    m_progress->setText(it.isLesson ? tr("Tutorial %1/%2").arg(lessonNo).arg(lessonCount)
                                    : tr("Exercise %1/%2").arg(exNo).arg(exCount));
    if (it.isLesson)
        showLesson(it.lesson);
    else
        showExercise(it.exercise);
    // the summary also on the last page of the chapter
    if (item == c.items.size() - 1 && !c.summary.isEmpty() && it.isLesson) {
        m_mascotText->setText(school::toHtml(c.summary.text()));
        m_mascot->show();
    }
    updateNavigation();
}

void ChessSchoolDialog::updateNavigation()
{
    const bool atStart = m_chapter == 0 && m_item < 0;
    const bool atEnd = m_chapter == m_course.size() - 1 && m_item >= m_course.at(m_chapter).items.size();
    m_prev->setEnabled(!atStart);
    m_next->setEnabled(!atEnd);
    if (m_item >= m_course.at(m_chapter).items.size())
        m_next->setText(tr("Next chapter"));
    else
        m_next->setText(tr("Next"));
}

void ChessSchoolDialog::next()
{
    if (m_item >= m_course.at(m_chapter).items.size())
        showPage(m_chapter + 1, -1);
    else
        showPage(m_chapter, m_item + 1);
}

void ChessSchoolDialog::previous()
{
    if (m_item < 0 && m_chapter > 0)
        showPage(m_chapter - 1, m_course.at(m_chapter - 1).items.size());
    else
        showPage(m_chapter, m_item - 1);
}

// ---------------------------------------------------------------- tutorial pages

void ChessSchoolDialog::showLesson(const SchoolLesson &l)
{
    m_text->setVisible(!l.text.isEmpty());
    m_text->setText(school::toHtml(l.text.text()));
    m_card->setVisible(!l.card.isEmpty());
    m_cardTitle->setText(l.cardTitle.text());
    m_cardTitle->setVisible(!l.cardTitle.isEmpty());
    m_cardText->setText(school::toHtml(l.card.text()));
    m_board->setFlipped(l.flip);
    m_board->setMovableColors(false, false);
    m_board->setLastMove(Move());
    m_player->setVisible(l.frames.size() > 1);
    setFrame(0, false);
    setSolved(m_chapter, m_item);   // a tutorial page counts as seen
    if (l.frames.size() > 1 && l.frames.at(0).caption.isEmpty())
        m_caption->setText(tr("Click <b>Play</b> to start the animation, or go <b>step</b> by step."));
}

void ChessSchoolDialog::setFrame(int frame, bool animate)
{
    const SchoolLesson &l = m_course.at(m_chapter).items.at(m_item).lesson;
    m_pendingMoves.clear();
    Position pos;
    school::positionFromFen(l.fen, &pos);
    frame = qBound(0, frame, qMax(0, int(l.frames.size()) - 1));
    m_frame = frame;
    QVector<Move> animated;
    for (int f = 0; f <= frame && f < l.frames.size(); ++f) {
        for (const SchoolCommand &c : l.frames.at(f).commands) {
            if (c.kind == SchoolCommand::Fen) {
                school::positionFromFen(c.fen, &pos);
            } else if (c.kind == SchoolCommand::Move) {
                Move m = c.move;
                // the real move (castling, en passant, promotion) if it is legal
                for (const Move &lm : pos.legalMoves())
                    if (lm.from() == m.from() && lm.to() == m.to()
                        && (lm.promotion() == m.promotion() || (!m.isPromotion() && lm.promotion() == Queen)))
                        m = lm;
                if (f == frame && animate)
                    animated.append(m);
                else
                    pos = BoardWidget::positionAfter(pos, m);
            }
        }
    }
    m_board->clearMarks();
    m_board->clearOverlays();
    m_board->setPosition(pos);
    if (!animated.isEmpty()) {
        m_pendingMoves = animated;
        const Move first = m_pendingMoves.takeFirst();
        m_board->animateMove(pos, first, kMoveMs);
        m_board->setLastMove(Move());
    }
    if (!l.frames.isEmpty()) {
        applyOverlays(l.frames.at(frame));
        m_caption->setText(school::toHtml(l.frames.at(frame).caption.text()));
    }
    m_back->setEnabled(frame > 0);
    m_first->setEnabled(frame > 0);
    m_step->setEnabled(frame < l.frames.size() - 1);
}

void ChessSchoolDialog::applyOverlays(const SchoolFrame &frame)
{
    for (const SchoolCommand &c : frame.commands) {
        switch (c.kind) {
        case SchoolCommand::Mark:
        case SchoolCommand::Frame:
            for (int sq : c.squares)
                m_board->setMark(sq, c.color, c.kind == SchoolCommand::Frame);
            break;
        case SchoolCommand::Arrow:
        case SchoolCommand::DashedArrow:
            m_board->addArrow(c.move.from(), c.move.to(), c.color, c.kind == SchoolCommand::DashedArrow);
            break;
        case SchoolCommand::Rect:
            m_board->addRect(c.squares.at(0), c.squares.at(1), c.color);
            break;
        case SchoolCommand::Bubble:
            m_board->setBubble(c.squares.at(0), frame.bubble.text());
            break;
        default:
            break;
        }
    }
}

void ChessSchoolDialog::playStep()
{
    const SchoolLesson &l = m_course.at(m_chapter).items.at(m_item).lesson;
    if (m_frame >= l.frames.size() - 1) {
        m_playTimer->stop();
        return;
    }
    setFrame(m_frame + 1, true);
    if (m_frame >= l.frames.size() - 1)
        m_playTimer->stop();
}

// ---------------------------------------------------------------- exercises

void ChessSchoolDialog::showExercise(const SchoolExercise &e)
{
    m_text->setVisible(!e.task.isEmpty());
    m_text->setText(QStringLiteral("<b>%1</b>").arg(school::toHtml(e.task.text())));
    m_card->setVisible(!e.card.isEmpty());
    m_cardTitle->setText(e.cardTitle.text());
    m_cardTitle->setVisible(!e.cardTitle.isEmpty());
    m_cardText->setText(school::toHtml(e.card.text()));
    m_board->setFlipped(e.flip);
    m_exerciseButtons->show();
    const bool moves = e.type != SchoolExercise::Quiz && e.type != SchoolExercise::Squares;
    m_takeBack->setVisible(moves);
    m_solution->setVisible(e.type == SchoolExercise::Line);
    m_hint->setVisible(e.type != SchoolExercise::Quiz && e.type != SchoolExercise::Squares
                       && e.type != SchoolExercise::FreeMoves);
    m_restart->setVisible(e.type != SchoolExercise::Quiz);

    // quiz options
    while (QLayoutItem *li = m_quizLayout->takeAt(0)) {
        if (li->widget() && li->widget() != m_quizAnswer)
            li->widget()->deleteLater();
        delete li;
    }
    for (QAbstractButton *b : m_quizGroup->buttons())
        m_quizGroup->removeButton(b);
    if (e.type == SchoolExercise::Quiz) {
        QLabel *q = new QLabel(QStringLiteral("<b>%1</b>").arg(school::toHtml(e.question.text())));
        q->setWordWrap(true);
        m_quizLayout->addWidget(q);
        for (int i = 0; i < e.options.size(); ++i) {
            QRadioButton *r = new QRadioButton(e.options.at(i).text());
            m_quizGroup->addButton(r, i);
            m_quizLayout->addWidget(r);
        }
        m_quizLayout->addWidget(m_quizAnswer, 0, Qt::AlignLeft);
        m_quizAnswer->setEnabled(true);
        m_quiz->show();
    }
    restartExercise();
}

void ChessSchoolDialog::restartExercise()
{
    const SchoolExercise &e = exercise();
    m_busy = false;
    m_done = false;
    m_hintLevel = 0;
    m_wrong = 0;
    m_solutionIndex = 0;
    m_visited.clear();
    m_visitedHistory.clear();
    m_mascot->hide();
    m_pos = Position();
    school::positionFromFen(e.fen, &m_pos);
    m_user = e.side < 0 ? m_pos.sideToMove() : Color(e.side);
    if (m_pos.sideToMove() != m_user)
        m_pos.setSideToMove(m_user);
    m_positions = { m_pos };
    int racer = e.piece;
    if (e.type == SchoolExercise::Reach && racer == NoSquare) {
        // the user's only piece (not the king if there is another one)
        for (int sq = 0; sq < 64; ++sq) {
            const Piece pc = m_pos.pieceAt(sq);
            if (pc != NoPiece && colorOf(pc) == m_user && (typeOf(pc) != King || racer == NoSquare))
                racer = sq;
        }
    }
    if (e.type == SchoolExercise::Survive && racer == NoSquare)
        racer = m_pos.kingSquare(~m_user);
    m_racers = { racer };
    m_visitedHistory = { m_visited };
    m_board->setLastMove(Move());
    m_board->setPosition(m_pos);
    m_board->setSquareMode(e.type == SchoolExercise::Squares);
    const bool moves = e.type != SchoolExercise::Quiz && e.type != SchoolExercise::Squares;
    m_board->setMovableColors(moves && m_user == White, moves && m_user == Black);
    updateExerciseMarks();
    if (m_quizGroup->checkedButton()) {
        m_quizGroup->setExclusive(false);
        m_quizGroup->checkedButton()->setChecked(false);
        m_quizGroup->setExclusive(true);
    }
    m_quizAnswer->setEnabled(true);
    QString status;
    switch (e.type) {
    case SchoolExercise::FreeMoves: status = tr("Moves: 0 of %1").arg(e.count); break;
    case SchoolExercise::Mate:
        status = e.count > 0 ? tr("Mate in %n move(s).", nullptr, e.count) : tr("Deliver mate.");
        break;
    case SchoolExercise::Survive: status = tr("Hold out for %n move(s).", nullptr, e.count); break;
    default: break;
    }
    if (isSolved(m_chapter, m_item))
        status += (status.isEmpty() ? QString() : QStringLiteral(" ")) + tr("(already solved)");
    setStatus(status);
    m_takeBack->setEnabled(false);
}

void ChessSchoolDialog::updateExerciseMarks()
{
    const SchoolExercise &e = exercise();
    m_board->clearMarks();
    m_board->clearOverlays();
    if (!e.frames.isEmpty())
        applyOverlays(e.frames.first());
    if (e.type == SchoolExercise::Reach || e.type == SchoolExercise::Squares) {
        int nextTarget = -1;
        for (int i = 0; i < e.targets.size(); ++i)
            if (!m_visited.contains(e.targets.at(i)) && nextTarget < 0)
                nextTarget = i;
        for (int i = 0; i < e.targets.size(); ++i) {
            const int sq = e.targets.at(i);
            if (m_visited.contains(sq))
                m_board->setMark(sq, QColor(70, 170, 60, 130));
            else if (e.type == SchoolExercise::Reach)
                m_board->setMark(sq, school::colorByName(QStringLiteral("blue")), true);
            if (e.inOrder && i == nextTarget)
                m_board->setMark(sq, school::colorByName(QStringLiteral("orange")), true);
        }
    }
    if (e.type == SchoolExercise::Survive)
        for (int sq : e.targets)
            m_board->setMark(sq, school::colorByName(QStringLiteral("orange")), true);
}

void ChessSchoolDialog::setStatus(const QString &text, const QString &color)
{
    if (color.isEmpty())
        m_caption->setText(text);
    else
        m_caption->setText(QStringLiteral("<span style=\"color:%1\">%2</span>").arg(color, text));
}

int ChessSchoolDialog::userMoveCount() const
{
    // positions after the user's moves
    int n = 0;
    for (int i = 1; i < m_positions.size(); ++i)
        if (m_positions.at(i - 1).sideToMove() == m_user)
            ++n;
    return n;
}

void ChessSchoolDialog::refuseMove(Move move, const QString &text)
{
    ++m_wrong;
    m_busy = true;
    m_board->animateMove(m_pos, move, kMoveMs / 2);
    setStatus(text, QStringLiteral("#c0392b"));
    QTimer::singleShot(900, this, [this, chapter = m_chapter, item = m_item] {
        if (chapter != m_chapter || item != m_item)
            return;
        m_board->setPosition(m_pos);
        m_busy = false;
    });
}

void ChessSchoolDialog::onUserMove(Move move)
{
    if (m_item < 0 || m_course.at(m_chapter).items.at(m_item).isLesson || m_done || m_busy) {
        m_board->setPosition(m_pos);
        return;
    }
    const SchoolExercise &e = exercise();
    const Position before = m_pos;
    const Position after = before.after(move);

    if (e.type == SchoolExercise::Line) {
        const QString expected = m_solutionIndex < e.solution.size() ? e.solution.at(m_solutionIndex) : QString();
        Move want = parseSan(before, expected);
        bool ok = !want.isNull() && want == move;
        if (!ok && m_solutionIndex == 0)
            for (const QString &alt : e.alternatives)
                ok = ok || parseSan(before, alt) == move;
        // another mate counts as well
        if (!ok && !want.isNull() && before.after(want).isCheckmate() && after.isCheckmate())
            ok = true;
        if (!ok) {
            refuseMove(move, m_wrong >= 1 && !e.hint.isEmpty() ? tr("Not quite. Tip: %1").arg(e.hint.text())
                                                               : tr("Not quite. Try again!"));
            return;
        }
        ++m_solutionIndex;
    }

    if (e.type == SchoolExercise::Mate && e.count > 0 && !after.isCheckmate()) {
        const int left = e.count - userMoveCount() - 1;
        MateSolver solver;
        if (left <= 0 || !solver.isMatedWithin(after, left)) {
            refuseMove(move, left <= 0 ? tr("That is not mate. Look for a move that leaves the king no way out.")
                                       : tr("With this move there is no mate in %n move(s) any more.", nullptr, e.count));
            return;
        }
    }

    if (e.type == SchoolExercise::Checks && !after.inCheck()) {
        refuseMove(move, tr("That is not a check. Every move has to give check!"));
        return;
    }

    // accepted: play it
    m_pos = after;
    int racer = m_racers.last();
    if (racer == move.from())
        racer = move.to();
    const int arrived = racer == SchoolExercise::AnyPiece ? move.to() : racer;
    m_board->setPosition(m_pos);
    m_board->setLastMove(move);
    if (e.opponent == SchoolExercise::NoOpponent && !m_pos.legalMoves().empty() && m_pos.sideToMove() != m_user) {
        // nobody answers: the user moves again
        m_pos.setSideToMove(m_user);
        m_pos.setEnPassantSquare(NoSquare);
    } else if (e.opponent == SchoolExercise::NoOpponent || countPieces(m_pos, ~m_user, true) == 0) {
        if (m_pos.sideToMove() != m_user) {
            m_pos.setSideToMove(m_user);
            m_pos.setEnPassantSquare(NoSquare);
        }
    }
    m_board->setPosition(m_pos);
    if (e.type == SchoolExercise::Reach && e.targets.contains(arrived)) {
        const int idx = e.targets.indexOf(arrived);
        bool counts = true;
        if (e.inOrder)
            for (int i = 0; i < idx; ++i)
                counts = counts && m_visited.contains(e.targets.at(i));
        if (counts)
            m_visited.insert(arrived);
    }
    m_positions.append(m_pos);
    m_racers.append(racer);
    m_visitedHistory.append(m_visited);
    m_takeBack->setEnabled(true);
    afterMove(true);
}

void ChessSchoolDialog::afterMove(bool byUser)
{
    const SchoolExercise &e = exercise();
    updateExerciseMarks();
    const Color mover = ~m_pos.sideToMove();
    const bool userMoved = byUser;
    const int moves = userMoveCount();

    // positions repeated three times
    int repeats = 0;
    for (const Position &p : m_positions)
        if (p.hash() == m_pos.hash())
            ++repeats;
    const bool mate = m_pos.isCheckmate();
    const bool stalemate = !mate && m_pos.legalMoves().empty() && countPieces(m_pos, m_pos.sideToMove(), true) > 0;
    const bool draw = stalemate || repeats >= 3 || m_pos.isInsufficientMaterial() || m_pos.isFiftyMoveDraw();

    // the opponent queened a pawn
    if (!userMoved && m_positions.size() >= 2
        && countType(m_pos, mover, Queen) > countType(m_positions.at(m_positions.size() - 2), mover, Queen)
        && (e.type == SchoolExercise::Capture || e.type == SchoolExercise::Draw || e.type == SchoolExercise::Reach)) {
        failed(tr("The pawn has become a queen. Try again!"));
        return;
    }
    // king and pawn against king: the table tells at once if the move spoiled it
    if (userMoved && e.opponent == SchoolExercise::Kpk && !mate) {
        const kpk::Result r = kpk::probe(m_pos);
        const bool userStrong = r != kpk::Result::Unknown && kpk::strongSide(m_pos) == m_user;
        if (r == kpk::Result::Draw && userStrong) {
            failed(tr("Now it is only a draw: the black king can no longer be driven away."));
            return;
        }
        if (r == kpk::Result::Win && !userStrong) {
            failed(tr("Now White wins: the pawn can no longer be stopped."));
            return;
        }
    }
    // a new queen that is taken at once
    if (userMoved && e.type == SchoolExercise::Reach && m_racers.last() >= 0 && m_racers.at(m_racers.size() - 2) >= 0
        && typeOf(m_pos.pieceAt(m_racers.last())) == Queen && m_positions.size() >= 2
        && typeOf(m_positions.at(m_positions.size() - 2).pieceAt(m_positions.size() >= 2 ? m_racers.at(m_racers.size() - 2) : 0)) == Pawn
        && m_pos.isSquareAttacked(m_racers.last(), ~m_user) && !m_pos.isSquareAttacked(m_racers.last(), m_user)) {
        Position q = m_pos;
        q.setPiece(m_racers.last(), NoPiece);
        if (!q.isSquareAttacked(m_racers.last(), m_user)) {
            failed(tr("The new queen is taken at once. Bring your king closer first!"));
            return;
        }
    }
    if (mate) {
        if (mover == m_user) {
            if (e.type == SchoolExercise::Mate || e.type == SchoolExercise::Line || e.type == SchoolExercise::Game
                || e.type == SchoolExercise::Capture || e.type == SchoolExercise::Reach)
                solved();
            else
                failed(tr("Mate! But that was not the task."));
        } else {
            failed(tr("You have been mated. Try again!"));
        }
        return;
    }

    switch (e.type) {
    case SchoolExercise::FreeMoves:
        setStatus(tr("Moves: %1 of %2").arg(moves).arg(e.count));
        if (moves >= e.count)
            solved();
        return;
    case SchoolExercise::Line:
        if (m_solutionIndex >= e.solution.size()) {
            solved();
            return;
        }
        break;
    case SchoolExercise::Reach: {
        const int need = e.need > 0 ? e.need : int(e.targets.size());
        if (m_racers.last() != SchoolExercise::AnyPiece
            && (m_racers.last() == NoSquare || m_pos.pieceAt(m_racers.last()) == NoPiece)) {
            failed(tr("Your piece has been taken. Try again!"));
            return;
        }
        if (m_visited.size() >= need) {
            solved();
            return;
        }
        if (e.targets.size() > 1)
            setStatus(tr("Squares reached: %1 of %2").arg(m_visited.size()).arg(need));
        break;
    }
    case SchoolExercise::Checks:
        setStatus(tr("Checks: %1 of %2").arg(moves).arg(e.count));
        if (moves >= e.count) {
            solved();
            return;
        }
        break;
    case SchoolExercise::Capture:
        if (countPieces(m_pos, ~m_user) == 0) {
            solved();
            return;
        }
        break;
    case SchoolExercise::Survive:
        if (m_racers.last() != NoSquare && e.targets.contains(m_racers.last())) {
            failed(tr("The king has broken through. Try again!"));
            return;
        }
        setStatus(tr("Moves held: %1 of %2").arg(moves).arg(e.count));
        if (moves >= e.count && !userMoved) {
            solved();
            return;
        }
        break;
    case SchoolExercise::Draw:
        if (draw) {
            solved();
            return;
        }
        if (e.count > 0 && moves >= e.count && !userMoved) {
            solved();
            return;
        }
        break;
    case SchoolExercise::Mate:
    case SchoolExercise::Game:
        if (draw) {
            if (stalemate && userMoved)
                failed(tr("Are you stoned?! That is stalemate - only a draw."), true);
            else
                failed(tr("That is a draw. Try again!"));
            return;
        }
        if (e.type == SchoolExercise::Mate && countPieces(m_pos, m_user) == 0) {
            failed(tr("Are you stoned?! Without pieces there is no mate."), true);
            return;
        }
        break;
    default:
        break;
    }
    if (e.limit > 0 && moves >= e.limit && userMoved) {
        failed(tr("That took too many moves. Try again!"));
        return;
    }
    if (m_pos.legalMoves().empty()) {
        failed(tr("No more moves."));
        return;
    }
    if (m_pos.sideToMove() != m_user)
        QTimer::singleShot(kOpponentDelayMs, this, [this, chapter = m_chapter, item = m_item, n = m_positions.size()] {
            if (chapter == m_chapter && item == m_item && n == m_positions.size() && !m_done)
                opponentTurn();
        });
}

void ChessSchoolDialog::opponentTurn()
{
    const SchoolExercise &e = exercise();
    if (m_pos.sideToMove() == m_user || m_done)
        return;
    m_busy = true;
    QSet<quint64> history;
    for (const Position &p : m_positions)
        history.insert(p.hash());
    Move m;
    switch (e.opponent) {
    case SchoolExercise::SolutionLine:
        if (m_solutionIndex < e.solution.size()) {
            m = parseSan(m_pos, e.solution.at(m_solutionIndex));
            ++m_solutionIndex;
        }
        break;
    case SchoolExercise::Kpk:
        m = school::kpkMove(m_pos, history);
        break;
    case SchoolExercise::Engine: {
        // UCI engines need both kings; pawn games and the like use the own search
        const bool kings = m_pos.kingSquare(White) != NoSquare && m_pos.kingSquare(Black) != NoSquare;
        const bool race = !kings || e.type == SchoolExercise::Capture || e.type == SchoolExercise::Reach;
        if (e.depth > 0) {
            m = school::search(m_pos, history, 400 + 200 * e.depth, e.depth, race);
            break;
        }
        if (m_analysis && kings) {
            if (!m_analysis->isRunning())
                m_analysis->start(m_engine, 1, 32);
            m_analysis->setMultiPv(1);
            m_analysis->analyse(m_pos, {});
            QTimer::singleShot(e.type == SchoolExercise::Game ? 900 : 600, this,
                               [this, chapter = m_chapter, item = m_item, n = m_positions.size(), tries = 0]() mutable {
                                   if (chapter != m_chapter || item != m_item || n != m_positions.size())
                                       return;
                                   playOpponent(engineMove());
                               });
            return;
        }
        m = school::search(m_pos, history, e.type == SchoolExercise::Game || !kings ? 1200 : 500, 8, race);
        break;
    }
    case SchoolExercise::Defender:
    default:
        if (e.type == SchoolExercise::Reach && m_racers.last() >= 0)
            m = school::raceMove(m_pos, m_racers.last(), e.targets, false, history);
        else if (e.type == SchoolExercise::Survive && m_racers.last() != NoSquare)
            m = school::raceMove(m_pos, m_racers.last(), e.targets, true, history);
        else if (e.type == SchoolExercise::Mate && e.count > 0 && e.count <= 5) {
            MateSolver solver;
            const int left = e.count - userMoveCount();
            m = solver.bestDefence(m_pos, qMax(1, left));
        }
        if (m.isNull() && kpk::probe(m_pos) != kpk::Result::Unknown)
            m = school::kpkMove(m_pos, history);
        if (m.isNull())
            m = school::search(m_pos, history, 500, 7, e.type == SchoolExercise::Capture);
        break;
    }
    playOpponent(m);
}

Move ChessSchoolDialog::engineMove()
{
    Move m;
    if (m_analysis && !m_analysis->lines().isEmpty() && !m_analysis->lines().first().pv.isEmpty()
        && m_analysis->position() == m_pos)
        m = parseUci(m_pos, m_analysis->lines().first().pv.first());
    if (m_analysis)
        m_analysis->pause();
    if (m.isNull() || !m_pos.isLegal(m)) {
        QSet<quint64> history;
        for (const Position &p : m_positions)
            history.insert(p.hash());
        m = school::search(m_pos, history, 800, 8);
    }
    return m;
}

void ChessSchoolDialog::playOpponent(Move m)
{
    m_busy = false;
    if (m.isNull() || !m_pos.isLegal(m)) {
        // nothing to answer (e.g. no pieces): the user moves again
        m_pos.setSideToMove(m_user);
        m_pos.setEnPassantSquare(NoSquare);
        m_positions.last() = m_pos;
        m_board->setPosition(m_pos);
        return;
    }
    const Position before = m_pos;
    m_pos = before.after(m);
    int racer = m_racers.last();
    if (racer >= 0 && racer == m.to() && exercise().type == SchoolExercise::Reach)
        racer = NoSquare;
    else if (racer == m.from())
        racer = m.to();
    m_board->animateMove(before, m, kMoveMs);
    m_board->setLastMove(m);
    m_positions.append(m_pos);
    m_racers.append(racer);
    m_visitedHistory.append(m_visited);
    afterMove(false);
}

void ChessSchoolDialog::takeBack()
{
    if (m_positions.size() < 2)
        return;
    m_busy = false;
    m_done = false;
    // back to the position before the user's last move
    do {
        m_positions.removeLast();
        m_racers.removeLast();
        m_visitedHistory.removeLast();
    } while (m_positions.size() > 1 && m_positions.last().sideToMove() != m_user);
    m_pos = m_positions.last();
    m_visited = m_visitedHistory.last();
    const SchoolExercise &e = exercise();
    if (e.type == SchoolExercise::Line) {
        m_solutionIndex = 0;
        for (int i = 1; i < m_positions.size(); ++i)
            ++m_solutionIndex;
    }
    m_board->setPosition(m_pos);
    m_board->setLastMove(Move());
    m_board->setMovableColors(m_user == White, m_user == Black);
    updateExerciseMarks();
    m_takeBack->setEnabled(m_positions.size() > 1);
    setStatus(QString());
    m_mascot->hide();
}

Move ChessSchoolDialog::userSearchMove()
{
    const SchoolExercise &e = exercise();
    QSet<quint64> history;
    for (const Position &p : m_positions)
        history.insert(p.hash());
    switch (e.type) {
    case SchoolExercise::Line:
        return m_solutionIndex < e.solution.size() ? parseSan(m_pos, e.solution.at(m_solutionIndex)) : Move();
    case SchoolExercise::Mate:
        if (e.count > 0 && e.count <= 5) {
            MateSolver solver;
            return solver.bestAttack(m_pos, qMax(1, e.count - userMoveCount()));
        }
        break;
    case SchoolExercise::Reach:
        if (m_racers.last() >= 0)
            return school::raceMove(m_pos, m_racers.last(), e.targets, true, history);
        break;
    case SchoolExercise::Survive:
        return school::raceMove(m_pos, m_racers.last(), e.targets, false, history);
    default:
        break;
    }
    if (kpk::probe(m_pos) != kpk::Result::Unknown)
        return school::kpkMove(m_pos, history);
    return school::search(m_pos, history, 700, 8, e.type == SchoolExercise::Capture);
}

void ChessSchoolDialog::showHint()
{
    if (m_done || m_busy || m_pos.sideToMove() != m_user)
        return;
    const SchoolExercise &e = exercise();
    ++m_hintLevel;
    if (m_hintLevel == 1 && !e.hint.isEmpty()) {
        setStatus(tr("Tip: %1").arg(e.hint.text()), QStringLiteral("#2c6e9b"));
        return;
    }
    const Move m = userSearchMove();
    if (m.isNull()) {
        setStatus(tr("No tip here."));
        return;
    }
    updateExerciseMarks();
    if (m_hintLevel <= (e.hint.isEmpty() ? 1 : 2)) {
        m_board->setMark(m.from(), QColor(240, 150, 30, 150));
        setStatus(tr("Tip: move the marked piece."), QStringLiteral("#2c6e9b"));
    } else {
        m_board->addArrow(m.from(), m.to(), school::colorByName(QStringLiteral("orange")));
        setStatus(tr("Tip: %1").arg(san(m_pos, m)), QStringLiteral("#2c6e9b"));
    }
}

void ChessSchoolDialog::showSolution()
{
    const SchoolExercise &e = exercise();
    if (e.type != SchoolExercise::Line || m_busy)
        return;
    restartExercise();
    m_done = true;
    m_busy = true;
    QStringList text;
    Position p = m_pos;
    QVector<Move> moves;
    for (const QString &s : e.solution) {
        const Move m = parseSan(p, s);
        if (m.isNull())
            break;
        text << san(p, m);
        moves.append(m);
        p = p.after(m);
    }
    setStatus(tr("Solution: %1").arg(text.join(QLatin1Char(' '))), QStringLiteral("#2c6e9b"));
    // play the moves one after the other
    auto step = std::make_shared<std::function<void(int)>>();
    *step = [this, moves, step, chapter = m_chapter, item = m_item](int i) {
        if (chapter != m_chapter || item != m_item || i >= moves.size()) {
            m_busy = false;
            return;
        }
        const Position before = m_board->position();
        m_board->animateMove(before, moves.at(i), kMoveMs);
        m_board->setLastMove(moves.at(i));
        QTimer::singleShot(900, this, [step, i] { (*step)(i + 1); });
    };
    QTimer::singleShot(300, this, [step] { (*step)(0); });
}

void ChessSchoolDialog::onSquareClicked(int square)
{
    const SchoolExercise &e = exercise();
    if (e.type != SchoolExercise::Squares || m_done)
        return;
    if (e.targets.contains(square)) {
        m_visited.insert(square);
        updateExerciseMarks();
        const int need = e.need > 0 ? e.need : int(e.targets.size());
        if (m_visited.size() >= need)
            solved();
        else
            setStatus(tr("Right! %1 of %2").arg(m_visited.size()).arg(need), QStringLiteral("#27ae60"));
    } else {
        m_board->setMark(square, QColor(220, 50, 40, 140));
        setStatus(tr("No, that is %1.").arg(squareName(square)), QStringLiteral("#c0392b"));
        QTimer::singleShot(700, this, [this] { updateExerciseMarks(); });
    }
}

void ChessSchoolDialog::answerQuiz()
{
    const SchoolExercise &e = exercise();
    const int chosen = m_quizGroup->checkedId();
    if (chosen < 0) {
        setStatus(tr("Choose an answer first."));
        return;
    }
    if (chosen == e.answer) {
        m_quizAnswer->setEnabled(false);
        solved();
    } else {
        ++m_wrong;
        setStatus(e.hint.isEmpty() ? tr("Unfortunately not. Look again!")
                                   : tr("Unfortunately not. Tip: %1").arg(e.hint.text()),
                  QStringLiteral("#c0392b"));
    }
}

void ChessSchoolDialog::solved()
{
    const SchoolExercise &e = exercise();
    m_done = true;
    m_busy = false;
    m_board->setMovableColors(false, false);
    setSolved(m_chapter, m_item);
    QString text = m_wrong == 0 && m_hintLevel == 0 ? tr("Excellent, solved!") : tr("Solved!");
    if (!e.done.isEmpty())
        text += QLatin1Char(' ') + e.done.text();
    setStatus(QStringLiteral("&#10004; ") + school::toHtml(text), QStringLiteral("#1e8449"));
    m_board->setMark(m_pos.kingSquare(~m_user), QColor());
    m_next->setFocus();
}

void ChessSchoolDialog::failed(const QString &text, bool stoned)
{
    m_done = true;
    m_busy = false;
    m_board->setMovableColors(false, false);
    setStatus(text + QLatin1Char(' ') + tr("Take back the move or start again."), QStringLiteral("#c0392b"));
    if (stoned) {
        m_mascotImage->setPixmap(QPixmap(QStringLiteral(":/images/tutor-gekifft.png")));
        m_mascotText->setText(school::toHtml(text));
        m_mascot->show();
    }
}
