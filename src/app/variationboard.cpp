// SPDX-License-Identifier: GPL-3.0-or-later
#include "variationboard.h"

#include "boardwidget.h"
#include "engineanalysis.h"
#include "fontutil.h"
#include "guitheme.h"
#include "mobile.h"
#include "notationwidget.h"

#include <chesscore/notation.h>

#include <QBoxLayout>
#include <QCheckBox>
#include <QCloseEvent>
#include <QInputDialog>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QToolButton>

using namespace mbc;

namespace {

// The game's own continuation is copied this far: next to an alternative only the move
// played (for comparison), else a few moves to replay.
constexpr int kMainLineNextToAlternative = 1;
constexpr int kMainLinePlies = 8;
constexpr int kVariationPlies = 80;

} // namespace

VariationBoard::VariationBoard(const QString &boardTheme, const QString &pieceSet, const QString &pieceLetters,
                               QWidget *parent)
    : QDialog(parent, Qt::Window)
    , m_letters(pieceLetters)
{
    setWindowTitle(tr("Replay on a separate board"));
    setAttribute(Qt::WA_DeleteOnClose, false);

    m_board = new BoardWidget(this);
    m_board->setBoardTheme(boardTheme);
    m_board->setPieceSet(pieceSet);
    m_board->setAutoQueen(false);
    connect(m_board, &BoardWidget::moveMade, this, &VariationBoard::onMove);

    m_title = new QLabel(this);
    m_title->setWordWrap(true);
    m_title->setTextFormat(Qt::RichText);
    QFont tf = m_title->font();
    tf.setBold(true);
    fontutil::scale(tf, 1.15);
    m_title->setFont(tf);

    auto *hint = new QLabel(tr("Step through the alternative with the arrow buttons or keys, click a move, "
                               "or try moves of your own on the board. The game in the main window stays "
                               "as it is."),
                            this);
    hint->setWordWrap(true);

    m_notation = new NotationWidget(this);
    m_notation->setGame(&m_game);
    m_notation->setPieceLetters(m_letters);
    m_notation->setReplayEnabled(false);
    connect(m_notation, &NotationWidget::nodeClicked, this, &VariationBoard::goTo);
    connect(m_notation, &NotationWidget::promoteRequested, this, [this](Game::NodeId id) {
        m_game.promoteVariation(id);
        updateView();
    });
    connect(m_notation, &NotationWidget::deleteRequested, this, [this](Game::NodeId id) {
        if (!m_game.isValidNode(id) || id == Game::RootNode)
            return;
        const Game::NodeId parent = m_game.parent(id);
        m_game.goToNode(parent);
        m_game.deleteFrom(id);
        m_game.goToNode(parent);
        setPathThrough(parent);
        updateView();
    });
    connect(m_notation, &NotationWidget::commentRequested, this, [this](Game::NodeId id) {
        if (!m_game.isValidNode(id))
            return;
        bool ok = false;
        const QString text = QInputDialog::getMultiLineText(this, tr("Comment"), tr("Comment:"), m_game.comment(id), &ok);
        if (ok) {
            m_game.setComment(id, text.trimmed());
            updateView();
        }
    });

    m_engineBox = new QCheckBox(tr("&Engine judges the position"), this);
    m_engineBox->setChecked(QSettings().value(QStringLiteral("variationBoard/engine"), true).toBool());
    connect(m_engineBox, &QCheckBox::toggled, this, [this](bool on) {
        QSettings().setValue(QStringLiteral("variationBoard/engine"), on);
        updateEngine();
    });
    m_engineText = new QLabel(this);
    m_engineText->setWordWrap(true);
    m_engineText->setTextFormat(Qt::RichText);
    m_engineText->setMinimumHeight(m_engineText->fontMetrics().height() * 2);

    auto tool = [this](const char *icon, const QString &tip) {
        auto *b = new QToolButton(this);
        b->setIcon(guitheme::toolbarIcon(QLatin1String(icon)));
        b->setToolTip(tip);
        b->setAutoRaise(true);
        b->setIconSize(QSize(28, 28));
        return b;
    };
    m_firstButton = tool("first", tr("To the start of the alternative (Home)"));
    m_backButton = tool("back", tr("Back (Left arrow)"));
    m_forwardButton = tool("forward", tr("Forward (Right arrow)"));
    m_lastButton = tool("last", tr("To the end (End)"));
    QToolButton *flip = tool("flip", tr("Flip the board"));
    connect(m_firstButton, &QToolButton::clicked, this, &VariationBoard::first);
    connect(m_backButton, &QToolButton::clicked, this, &VariationBoard::back);
    connect(m_forwardButton, &QToolButton::clicked, this, &VariationBoard::forward);
    connect(m_lastButton, &QToolButton::clicked, this, &VariationBoard::last);
    connect(flip, &QToolButton::clicked, this, [this] { m_board->setFlipped(!m_board->isFlipped()); });
    auto *nav = new QHBoxLayout;
    nav->addStretch();
    for (QToolButton *b : { m_firstButton, m_backButton, m_forwardButton, m_lastButton, flip })
        nav->addWidget(b);
    nav->addStretch();

    for (const auto &k : { std::make_pair(Qt::Key_Left, &VariationBoard::back),
                           std::make_pair(Qt::Key_Right, &VariationBoard::forward),
                           std::make_pair(Qt::Key_Home, &VariationBoard::first),
                           std::make_pair(Qt::Key_End, &VariationBoard::last) }) {
        auto *s = new QShortcut(QKeySequence(k.first), this);
        connect(s, &QShortcut::activated, this, k.second);
    }

    auto *resetButton = new QPushButton(tr("&Start again"), this);
    resetButton->setToolTip(tr("Removes your own moves and shows the alternative as at the start"));
    connect(resetButton, &QPushButton::clicked, this, &VariationBoard::reset);
    auto *closeButton = new QPushButton(tr("&Close"), this);
    connect(closeButton, &QPushButton::clicked, this, &VariationBoard::reject);
    auto *buttons = new QHBoxLayout;
    buttons->addWidget(resetButton);
    buttons->addStretch();
    buttons->addWidget(closeButton);

    auto *right = new QVBoxLayout;
    right->addWidget(m_title);
    right->addWidget(hint);
    right->addWidget(m_notation, 1);
    right->addWidget(m_engineBox);
    right->addWidget(m_engineText);
    right->addLayout(nav);
    right->addLayout(buttons);

    // a phone in portrait: board on top
    auto *layout = new QBoxLayout(mobile::isPhone() ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight, this);
    layout->addWidget(m_board, 3);
    layout->addLayout(right, 2);
    resize(980, 600);
}

VariationBoard::~VariationBoard()
{
    if (m_analysis)
        m_analysis->stop();
}

void VariationBoard::setEngine(const EngineEntry &engine, int threads, int hashMb)
{
    m_engine = engine;
    m_threads = qMax(1, threads);
    m_hashMb = qMax(16, hashMb);
    m_engineBox->setEnabled(m_engine.isValid());
    if (!m_engine.isValid()) {
        if (m_analysis)
            m_analysis->stop();
        m_engineText->setText(tr("No analysis engine (menu Engines > Manage engines)."));
    }
}

void VariationBoard::findStart(const Game &game, Game::NodeId node, Game::NodeId *base, Game::NodeId *select)
{
    *base = Game::RootNode;
    *select = -1;
    if (!game.isValidNode(node))
        return;
    if (node == Game::RootNode) {
        const QVector<Game::NodeId> &kids = game.children(Game::RootNode);
        *select = kids.size() > 1 ? kids.at(1) : (kids.isEmpty() ? -1 : kids.first());
        return;
    }
    // inside a variation: from the move before the variation on
    Game::NodeId cur = node;
    while (cur != Game::RootNode) {
        const Game::NodeId parent = game.parent(cur);
        if (game.children(parent).first() != cur) {
            *base = parent;
            *select = cur;
            return;
        }
        cur = parent;
    }
    // a move of the main line: its alternatives (the better move of the analysis), or the
    // alternatives to the next move, or the move itself
    const Game::NodeId parent = game.parent(node);
    const QVector<Game::NodeId> &siblings = game.children(parent);
    if (siblings.size() > 1) {
        *base = parent;
        *select = siblings.at(1);
        return;
    }
    const QVector<Game::NodeId> &next = game.children(node);
    if (next.size() > 1) {
        *base = node;
        *select = next.at(1);
        return;
    }
    *base = parent;
    *select = node;
}

void VariationBoard::copyTree(const Game &src, Game::NodeId from, Game::NodeId to, int depth, int mainDepth)
{
    const QVector<Game::NodeId> kids = src.children(from);
    for (const Game::NodeId c : kids) {
        const bool main = src.isMainLine(c);
        if (main ? mainDepth >= m_mainPlies : depth >= kVariationPlies)
            continue;
        m_game.goToNode(to);
        if (!m_game.addMove(src.nodeMove(c)))
            continue;
        const Game::NodeId id = m_game.currentNode();
        m_game.setComment(id, src.comment(c));
        m_game.setNags(id, src.nags(c));
        m_game.setEvaluation(id, src.evaluation(c));
        if (c == m_sourceNode)
            m_selected = id;
        copyTree(src, c, id, depth + 1, main ? mainDepth + 1 : m_mainPlies);
    }
}

void VariationBoard::showLine(const Game &game, Game::NodeId node, bool flipped)
{
    if (&game != &m_source)
        m_source = game;
    Game::NodeId base = Game::RootNode;
    Game::NodeId select = -1;
    findStart(m_source, node, &base, &select);
    m_sourceNode = select;
    m_selected = -1;
    m_mainPlies = select >= 0 && !m_source.isMainLine(select) ? kMainLineNextToAlternative : kMainLinePlies;
    m_game.reset(m_source.nodePosition(base));
    copyTree(m_source, base, Game::RootNode, 0, 0);
    m_game.goToStart();

    // title: "Alternative to 16...Bg4??" or the line itself
    QString title;
    if (m_selected >= 0) {
        const Game::NodeId parent = m_game.parent(m_selected);
        const QVector<Game::NodeId> &siblings = m_game.children(parent);
        auto moveName = [this](Game::NodeId id) {
            const Position &before = m_game.nodePosition(m_game.parent(id));
            QString s = before.sideToMove() == White ? QStringLiteral("%1.").arg(before.fullmoveNumber())
                                                      : QStringLiteral("%1...").arg(before.fullmoveNumber());
            s += localizeSan(m_game.nodeSan(id), m_letters);
            for (const int nag : m_game.nags(id))
                if (nag <= 6)
                    s += NotationWidget::nagSymbol(nag);
            return s;
        };
        if (siblings.first() != m_selected)
            title = tr("Alternative to %1: %2").arg(moveName(siblings.first()), moveName(m_selected));
        else
            title = tr("Replay from %1").arg(moveName(m_selected));
    }
    m_title->setText(title.toHtmlEscaped());
    setPathThrough(m_selected >= 0 ? m_selected : Game::RootNode);
    m_board->setFlipped(flipped);
    updateView();
    show();
    raise();
    activateWindow();
}

void VariationBoard::setPathThrough(Game::NodeId id)
{
    m_path.clear();
    if (!m_game.isValidNode(id))
        id = Game::RootNode;
    for (Game::NodeId n = id; n != Game::RootNode; n = m_game.parent(n))
        m_path.prepend(n);
    m_path.prepend(Game::RootNode);
    Game::NodeId n = id;
    while (!m_game.children(n).isEmpty()) {
        n = m_game.children(n).first();
        m_path.append(n);
    }
}

void VariationBoard::goTo(Game::NodeId id)
{
    if (!m_game.isValidNode(id))
        return;
    m_game.goToNode(id);
    if (!m_path.contains(id))
        setPathThrough(id);
    updateView();
}

void VariationBoard::first()
{
    goTo(Game::RootNode);
}

void VariationBoard::back()
{
    const Game::NodeId cur = m_game.currentNode();
    if (cur != Game::RootNode)
        goTo(m_game.parent(cur));
}

void VariationBoard::forward()
{
    const int i = m_path.indexOf(m_game.currentNode());
    if (i >= 0 && i + 1 < m_path.size()) {
        const Position before = m_game.position();
        const Game::NodeId next = m_path.at(i + 1);
        m_game.goToNode(next);
        updateView();
        m_board->animateMove(before, m_game.nodeMove(next));
    } else if (!m_game.children(m_game.currentNode()).isEmpty()) {
        goTo(m_game.children(m_game.currentNode()).first());
    }
}

void VariationBoard::last()
{
    if (!m_path.isEmpty())
        goTo(m_path.constLast());
}

void VariationBoard::reset()
{
    const bool flipped = m_board->isFlipped();
    Game copy = m_source;
    const Game::NodeId node = m_sourceNode;
    showLine(copy, node, flipped);
}

void VariationBoard::onMove(Move move)
{
    if (m_game.addMove(move))
        setPathThrough(m_game.currentNode());
    updateView();
}

void VariationBoard::updateView()
{
    const Position &pos = m_game.position();
    m_board->setPosition(pos);
    m_board->setLastMove(m_game.lastMove());
    const bool over = pos.legalMoves().empty();
    m_board->setMovableColors(!over && pos.sideToMove() == White, !over && pos.sideToMove() == Black);
    m_board->clearMarks();
    m_board->setCommentAnnotations(m_game.currentNode() == Game::RootNode ? QString()
                                                                         : m_game.comment(m_game.currentNode()));
    m_notation->refresh();
    const int i = m_path.indexOf(m_game.currentNode());
    m_firstButton->setEnabled(m_game.currentNode() != Game::RootNode);
    m_backButton->setEnabled(m_game.currentNode() != Game::RootNode);
    m_forwardButton->setEnabled(!m_game.children(m_game.currentNode()).isEmpty());
    m_lastButton->setEnabled(i >= 0 && i + 1 < m_path.size());
    updateEngine();
}

void VariationBoard::updateEngine()
{
    if (!m_engine.isValid() || !m_engineBox->isChecked() || !isVisible()) {
        if (m_analysis && m_analysis->isRunning())
            m_analysis->stop();
        if (m_engine.isValid())
            m_engineText->clear();
        return;
    }
    if (!m_analysis) {
        m_analysis = new EngineAnalysis(this);
        m_analysis->setMultiPv(1);
        connect(m_analysis, &EngineAnalysis::updated, this, &VariationBoard::onEngineUpdated);
        connect(m_analysis, &EngineAnalysis::errorOccurred, this, [this](const QString &message) {
            m_engineText->setText(tr("The engine does not work: %1").arg(message.toHtmlEscaped()));
            m_engineBox->setChecked(false);
        });
    }
    const Position &pos = m_game.position();
    if (pos.legalMoves().empty()) {
        m_analysis->pause();
        m_engineText->setText(pos.isCheckmate() ? tr("Checkmate.") : tr("Stalemate."));
        return;
    }
    if (!m_analysis->isRunning())
        m_analysis->start(m_engine, m_threads, m_hashMb);
    QStringList moves;
    for (const Game::NodeId id : m_game.currentLine())
        if (id != Game::RootNode)
            moves << toUci(m_game.nodeMove(id));
    m_analysis->analyse(m_game.startPosition(), moves);
    m_engineText->setText(tr("%1 is thinking...").arg(m_engine.name.toHtmlEscaped()));
}

QString VariationBoard::lineText(const Position &start, const QStringList &uci, int maxPlies) const
{
    Position p = start;
    QStringList out;
    for (int i = 0; i < uci.size() && i < maxPlies; ++i) {
        const Move m = parseUci(p, uci.at(i));
        if (m.isNull())
            break;
        QString number;
        if (p.sideToMove() == White)
            number = QString::number(p.fullmoveNumber()) + QLatin1Char('.');
        else if (i == 0)
            number = QString::number(p.fullmoveNumber()) + QStringLiteral("...");
        out << number + localizeSan(toSan(p, m), m_letters);
        p.makeMove(m);
    }
    return out.join(QLatin1Char(' '));
}

void VariationBoard::onEngineUpdated()
{
    if (!m_analysis || !m_analysis->isRunning() || m_analysis->lines().isEmpty())
        return;
    if (m_analysis->position().toFen() != m_game.position().toFen())
        return;
    const EngineAnalysis::Line &l = m_analysis->lines().constFirst();
    if (!l.eval.valid)
        return;
    m_engineText->setText(tr("<b>%1</b> %2 (depth %3): %4")
                              .arg(m_analysis->engineName().toHtmlEscaped(), l.eval.toString())
                              .arg(l.depth)
                              .arg(lineText(m_analysis->position(), l.pv, 10).toHtmlEscaped()));
}

void VariationBoard::closeEvent(QCloseEvent *e)
{
    if (m_analysis)
        m_analysis->stop();
    QDialog::closeEvent(e);
}

void VariationBoard::reject()
{
    if (m_analysis)
        m_analysis->stop();
    QDialog::reject();
}
