// SPDX-License-Identifier: GPL-3.0-or-later
#include "notationtrainerdialog.h"

#include "boardwidget.h"
#include "datafolders.h"
#include "fontutil.h"
#include "guitheme.h"
#include "languagemanager.h"
#include "mobile.h"
#include "notationexplain.h"
#include "notationwidget.h"
#include "trainer.h"

#include <chesscore/notation.h>
#include <pgn/pgn.h>

#include <QApplication>
#include <QBoxLayout>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSettings>
#include <QShortcut>
#include <QStyle>
#include <QTextBrowser>
#include <QTimer>
#include <QToolButton>

#include <algorithm>

using namespace mbc;

namespace {

const int kQuestions = 10;        // questions in a round
const int kPenaltyMs = 5000;      // for each mistake
const int kPlayIntervalMs = 3200; // "Play": time per move
const QColor kGood(60, 170, 60, 170);
const QColor kBad(210, 40, 40, 170);
const QColor kAsk(250, 200, 30, 200);

const char *const kModeKeys[NotationTrainerDialog::ModeCount] = { "examples", "playMove", "writeMove", "readSigns" };

// Read the signs: a sign and what it means
struct Sign
{
    const char *sign;
    const char *de;
    const char *en;
};
const Sign kSigns[] = {
    { "!!", "ein glänzender Zug", "a brilliant move" },
    { "!", "ein guter Zug", "a good move" },
    { "!?", "ein interessanter Zug, einen Versuch wert", "an interesting move, worth a try" },
    { "?!", "ein zweifelhafter Zug, eine Ungenauigkeit", "a dubious move, an inaccuracy" },
    { "?", "ein Fehler", "a mistake" },
    { "??", "ein grober Fehler, ein Patzer", "a blunder" },
    { "=", "die Stellung ist ausgeglichen", "the position is equal" },
    { "⩲", "Weiß steht etwas besser", "White is slightly better" },
    { "±", "Weiß steht deutlich besser", "White is clearly better" },
    { "+−", "Weiß gewinnt", "White is winning" },
    { "⩱", "Schwarz steht etwas besser", "Black is slightly better" },
    { "∓", "Schwarz steht deutlich besser", "Black is clearly better" },
    { "−+", "Schwarz gewinnt", "Black is winning" },
    { "∞", "die Stellung ist unklar", "the position is unclear" },
    { "x", "schlägt", "captures" },
    { "+", "Schach", "check" },
    { "#", "Matt", "mate" },
    { "O-O", "kurze Rochade (Königsflügel)", "short castling (kingside)" },
    { "O-O-O", "lange Rochade (Damenflügel)", "long castling (queenside)" },
    { "e.p.", "en passant: Schlagen im Vorbeigehen", "en passant: capturing in passing" },
    { "e8=D|e8=Q", "der Bauer wird auf e8 zur Dame", "the pawn becomes a queen on e8" },
    { "16.", "der 16. Zug von Weiß", "White's 16th move" },
    { "16...", "der 16. Zug von Schwarz", "Black's 16th move" },
    { "Sbd7|Nbd7", "der Springer von der b-Linie zieht nach d7", "the knight from the b-file moves to d7" },
    { "T1e2|R1e2", "der Turm von der 1. Reihe zieht nach e2", "the rook from the 1st rank moves to e2" },
    { "exd5", "der e-Bauer schlägt auf d5", "the e-pawn captures on d5" },
    { "+0.70", "die Engine sieht Weiß etwas im Vorteil", "the engine sees White slightly ahead" },
    { "−1.50", "die Engine sieht Schwarz deutlich im Vorteil", "the engine sees Black clearly ahead" },
    { "0.00", "die Engine hält die Stellung für ausgeglichen", "the engine thinks the position is equal" },
    { "#3", "Weiß setzt in 3 Zügen matt", "White mates in 3 moves" },
    { "#−2", "Schwarz setzt in 2 Zügen matt", "Black mates in 2 moves" },
    { "( … )", "eine Variante: Züge, die nicht gespielt wurden", "a variation: moves that were not played" },
};
const int kSignCount = int(sizeof(kSigns) / sizeof(kSigns[0]));

QString signText(int i, bool german)
{
    const QString s = QString::fromUtf8(kSigns[i].sign);
    const int bar = s.indexOf(QLatin1Char('|'));
    if (bar < 0)
        return s;
    return german ? s.left(bar) : s.mid(bar + 1);
}

QString seconds(qint64 ms)
{
    return QLocale().toString(ms / 1000.0, 'f', 1);
}

// Real positions from games: the tactics puzzles as the user sees them.
const QVector<Position> &positions()
{
    static QVector<Position> list;
    if (!list.isEmpty())
        return list;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    for (const training::Puzzle &p : training::tacticPuzzles()) {
        Position pos;
        if (!pos.setFromFen(p.fen))
            continue;
        if (!p.firstMove.isEmpty()) {
            const Move m = parseUci(pos, p.firstMove);
            if (m.isNull())
                continue;
            pos.makeMove(m);
        }
        if (pos.status() == GameStatus::Ongoing)
            list << pos;
    }
    QApplication::restoreOverrideCursor();
    return list;
}

// A move worth reading: captures, checks, castling, promotions, en passant and moves
// that need an extra letter come more often than quiet moves.
bool pickQuestion(Position *pos, Move *move, QString *san)
{
    const QVector<Position> &all = positions();
    if (all.isEmpty())
        return false;
    QRandomGenerator *rng = QRandomGenerator::global();
    for (int tries = 0; tries < 20; ++tries) {
        const Position &p = all.at(rng->bounded(all.size()));
        const MoveList moves = p.legalMoves();
        QVector<int> weights;
        QVector<Move> list;
        int total = 0;
        for (const Move &m : moves) {
            if (m.isPromotion() && m.promotion() != Queen && m.promotion() != Knight)
                continue;
            const QString s = toSan(p, m);
            int w = 2;
            if (typeOf(p.pieceAt(m.from())) == Pawn && !p.isCapture(m))
                w = 1;
            if (p.isCapture(m))
                w += 3;
            if (s.endsWith(QLatin1Char('+')) || s.endsWith(QLatin1Char('#')))
                w += 3;
            if (m.isCastling() || m.isPromotion())
                w += 8;
            if (m.isEnPassant())
                w += 12;
            if (typeOf(p.pieceAt(m.from())) != Pawn && !m.isCastling()) {
                QString core = s;
                core.remove(QLatin1Char('+')).remove(QLatin1Char('#')).remove(QLatin1Char('x'));
                if (core.size() > 3)
                    w += 8;   // Nbd7, R1e2
            }
            list << m;
            weights << w;
            total += w;
        }
        if (list.isEmpty())
            continue;
        int r = rng->bounded(total);
        for (int i = 0; i < list.size(); ++i) {
            r -= weights.at(i);
            if (r < 0) {
                *pos = p;
                *move = list.at(i);
                *san = toSan(p, list.at(i));
                return true;
            }
        }
    }
    return false;
}

// The user's text as English SAN: own piece letters and figurines become K Q R B N,
// a move number in front ("23...", "23.") is dropped.
QString normalizedInput(QString text, const QString &letters)
{
    text = text.trimmed();
    static const QRegularExpression number(QStringLiteral("^\\d+\\s*\\.+\\s*"));
    text.remove(number);
    text.remove(QLatin1Char(' '));
    static const QString english = QStringLiteral("KQRBN");
    static const QString figures = QStringLiteral("♔♕♖♗♘♚♛♜♝♞");
    QString out;
    for (int i = 0; i < text.size(); ++i) {
        QChar c = text.at(i);
        const int f = figures.indexOf(c);
        if (f >= 0)
            c = english.at(f % 5);
        else if (letters.size() == 5 && c.isUpper()) {
            const int k = letters.indexOf(c);
            if (k >= 0)
                c = english.at(k);
        }
        out += c;
    }
    out.replace(QChar(0x2212), QLatin1Char('-'));
    return out;
}

} // namespace

QString NotationTrainerDialog::modeName(int mode)
{
    switch (mode) {
    case Examples: return tr("Explained examples");
    case PlayMove: return tr("Play the move");
    case WriteMove: return tr("Write the move");
    case ReadSigns: return tr("Read the signs");
    default: break;
    }
    return QString();
}

QString NotationTrainerDialog::menuText(int mode)
{
    QString text = modeName(mode) + QStringLiteral("...");
    if (mode != Examples) {
        const qint64 best =
            QSettings().value(QStringLiteral("training/notation/%1/best").arg(QLatin1String(kModeKeys[mode])), 0).toLongLong();
        if (best > 0)
            text = tr("%1 (best %2 s)").arg(text, seconds(best));
    }
    return text;
}

void NotationTrainerDialog::resetResults()
{
    QSettings s;
    for (int m = 0; m < ModeCount; ++m)
        s.remove(QStringLiteral("training/notation/%1").arg(QLatin1String(kModeKeys[m])));
}

QVector<Game> NotationTrainerDialog::loadExamples(const QString &language)
{
    QVector<Game> out;
    QStringList files { QStringLiteral(":/training/notation/examples.pgn") };
    const QDir own(datafolders::trainingFolder() + QStringLiteral("/Notation"));
    for (const QString &f : own.entryList({ QStringLiteral("*.pgn") }, QDir::Files, QDir::Name))
        files << own.filePath(f);
    for (const QString &file : files) {
        QVector<Game> games;
        QString error;
        if (!pgn::readFile(file, &games, &error))
            continue;
        for (Game g : games) {
            notationexplain::localizeComments(&g, language);
            QString name = g.tag(QStringLiteral("Name_") + language);
            if (name.isEmpty())
                name = g.tag(QStringLiteral("Name_en"));
            if (name.isEmpty()) {
                const QString w = g.tag(QStringLiteral("White")), b = g.tag(QStringLiteral("Black"));
                name = (w.isEmpty() || w == QLatin1String("?")) ? QFileInfo(file).completeBaseName() : w + QStringLiteral(" – ") + b;
            }
            g.setTag(QStringLiteral("mbcName"), name);
            QString intro = g.tag(QStringLiteral("Intro_") + language);
            if (intro.isEmpty())
                intro = g.tag(QStringLiteral("Intro_en"));
            g.setTag(QStringLiteral("mbcIntro"), intro);
            g.goToStart();
            out << g;
        }
    }
    return out;
}

NotationTrainerDialog::NotationTrainerDialog(Mode mode, const QString &boardTheme, const QString &pieceSet,
                                             const QString &pieceLetters, QWidget *parent)
    : QDialog(parent, Qt::Window)
    , m_mode(mode)
    , m_pieceLetters(pieceLetters)
{
    setWindowTitle(tr("Reading notation") + QStringLiteral(" – ") + modeName(mode));

    m_board = new BoardWidget(this);
    m_board->setBoardTheme(boardTheme);
    m_board->setPieceSet(pieceSet);
    m_board->setPosition(Position::startPosition());
    m_board->setMovableColors(false, false);
    m_board->setAutoQueen(false);

    auto *title = new QLabel(modeName(mode), this);
    QFont tf = title->font();
    fontutil::scale(tf, 1.4);
    tf.setBold(true);
    title->setFont(tf);

    m_figurines = new QCheckBox(tr("Show &figurines (♘f3) instead of letters"), this);
    m_figurines->setChecked(QSettings().value(QStringLiteral("training/notation/figurines"), false).toBool());

    m_explain = new QTextBrowser(this);
    m_explain->setOpenLinks(false);
    m_explain->setMinimumHeight(m_explain->fontMetrics().height() * 6);

    auto *right = new QVBoxLayout;
    right->addWidget(title);
    if (mode == Examples)
        buildExamples(right);
    else
        buildDrill(right);

    auto *close = new QPushButton(tr("Close"), this);
    close->setAutoDefault(false);
    connect(close, &QPushButton::clicked, this, &NotationTrainerDialog::reject);
    right->addWidget(close);

    connect(m_figurines, &QCheckBox::toggled, this, [this](bool on) {
        QSettings().setValue(QStringLiteral("training/notation/figurines"), on);
        if (m_mode == Examples) {
            m_notation->setPieceLetters(on ? QStringLiteral("♔♕♖♗♘") : m_pieceLetters);
            updateExampleView();
        } else if (m_running && !m_answered && m_mode == PlayMove) {
            m_task->setText(notationexplain::writtenMove(m_pos, m_san, {}, letters()));
        }
    });

    auto *rightWidget = new QWidget(this);
    rightWidget->setLayout(right);
    // a phone in portrait: board on top
    auto *layout = new QBoxLayout(mobile::isPhone() ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight, this);
    layout->addWidget(m_board, 3);
    layout->addWidget(rightWidget, 2);
    if (!mobile::isPhone())
        rightWidget->setMinimumWidth(qMax(340, rightWidget->sizeHint().width()));
    if (mode == ReadSigns)
        resize(520, 600);
    else
        resize(1060, 720);
}

NotationTrainerDialog::~NotationTrainerDialog() = default;

void NotationTrainerDialog::reject()
{
    if (m_playTimer)
        m_playTimer->stop();
    if (m_tick)
        m_tick->stop();
    QDialog::reject();
}

QString NotationTrainerDialog::letters() const
{
    return m_figurines->isChecked() ? QString() : m_pieceLetters;
}

QString NotationTrainerDialog::language() const
{
    return LanguageManager::activeLanguage();
}

// --- Explained examples ---------------------------------------------------------------

void NotationTrainerDialog::buildExamples(QVBoxLayout *right)
{
    m_examples = loadExamples(language());
    m_exampleBox = new QComboBox(this);
    for (const Game &g : m_examples)
        m_exampleBox->addItem(g.tag(QStringLiteral("mbcName")));
    m_intro = new QLabel(this);
    m_intro->setWordWrap(true);

    m_notation = new NotationWidget(this);
    m_notation->setGame(&m_game);
    m_notation->setPieceLetters(m_figurines->isChecked() ? QStringLiteral("♔♕♖♗♘") : m_pieceLetters);
    m_notation->setEditable(false);
    m_notation->setReplayEnabled(false);
    m_notation->setMaximumHeight(m_notation->fontMetrics().height() * (mobile::isPhone() ? 5 : 12));
    connect(m_notation, &NotationWidget::nodeClicked, this, [this](Game::NodeId id) {
        const int i = m_order.indexOf(id);
        goToStep(i, false);
    });

    auto tool = [this](const QIcon &icon, const QString &tip) {
        auto *b = new QToolButton(this);
        b->setIcon(icon);
        b->setToolTip(tip);
        b->setAutoRaise(true);
        b->setIconSize(QSize(28, 28));
        return b;
    };
    QToolButton *first = tool(guitheme::toolbarIcon(QStringLiteral("first")), tr("To the start (Home)"));
    QToolButton *back = tool(guitheme::toolbarIcon(QStringLiteral("back")), tr("Back (Left arrow)"));
    m_playButton = tool(style()->standardIcon(QStyle::SP_MediaPlay), tr("Play: step through on its own (Space)"));
    QToolButton *forward = tool(guitheme::toolbarIcon(QStringLiteral("forward")), tr("Forward (Right arrow)"));
    QToolButton *last = tool(guitheme::toolbarIcon(QStringLiteral("last")), tr("To the end (End)"));
    QToolButton *flip = tool(guitheme::toolbarIcon(QStringLiteral("flip")), tr("Flip the board"));
    connect(first, &QToolButton::clicked, this, [this] { goToStep(-1, false); });
    connect(back, &QToolButton::clicked, this, [this] { step(-1); });
    connect(m_playButton, &QToolButton::clicked, this, &NotationTrainerDialog::togglePlay);
    connect(forward, &QToolButton::clicked, this, [this] { step(1); });
    connect(last, &QToolButton::clicked, this, [this] { goToStep(m_order.size() - 1, false); });
    connect(flip, &QToolButton::clicked, this, [this] { m_board->setFlipped(!m_board->isFlipped()); });
    auto *nav = new QHBoxLayout;
    nav->addStretch();
    for (QToolButton *b : { first, back, m_playButton, forward, last, flip })
        nav->addWidget(b);
    nav->addStretch();
    const std::pair<Qt::Key, int> keys[] = { { Qt::Key_Left, -1 }, { Qt::Key_Right, 1 } };
    for (const auto &k : keys) {
        auto *s = new QShortcut(QKeySequence(k.first), this);
        const int d = k.second;
        connect(s, &QShortcut::activated, this, [this, d] { step(d); });
    }
    connect(new QShortcut(QKeySequence(Qt::Key_Home), this), &QShortcut::activated, this, [this] { goToStep(-1, false); });
    connect(new QShortcut(QKeySequence(Qt::Key_End), this), &QShortcut::activated, this,
            [this] { goToStep(m_order.size() - 1, false); });
    connect(new QShortcut(QKeySequence(Qt::Key_Space), this), &QShortcut::activated, this,
            &NotationTrainerDialog::togglePlay);

    m_playTimer = new QTimer(this);
    m_playTimer->setInterval(kPlayIntervalMs);
    connect(m_playTimer, &QTimer::timeout, this, [this] {
        if (m_step + 1 >= m_order.size())
            togglePlay();
        else
            step(1);
    });

    right->addWidget(m_exampleBox);
    right->addWidget(m_intro);
    right->addWidget(m_notation);
    right->addLayout(nav);
    right->addWidget(m_explain, 1);
    right->addWidget(m_figurines);

    connect(m_exampleBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int i) {
        QSettings().setValue(QStringLiteral("training/notation/example"), i);
        selectExample(i);
    });
    const int last_ = qBound(0, QSettings().value(QStringLiteral("training/notation/example"), 0).toInt(),
                             qMax(0, m_examples.size() - 1));
    if (m_examples.isEmpty()) {
        m_intro->setText(tr("No examples found."));
        return;
    }
    m_exampleBox->setCurrentIndex(last_);
    selectExample(last_);
}

void NotationTrainerDialog::selectExample(int index)
{
    if (index < 0 || index >= m_examples.size())
        return;
    if (m_playTimer->isActive())
        togglePlay();
    m_game = m_examples.at(index);
    m_game.goToStart();
    m_order = notationexplain::readingOrder(m_game);
    m_intro->setText(m_game.tag(QStringLiteral("mbcIntro")));
    m_board->setFlipped(m_game.tag(QStringLiteral("Result")) == QLatin1String("0-1"));
    goToStep(-1, false);
}

void NotationTrainerDialog::goToStep(int stepIndex, bool animate)
{
    stepIndex = qBound(-1, stepIndex, int(m_order.size()) - 1);
    const Game::NodeId id = stepIndex < 0 ? Game::RootNode : m_order.at(stepIndex);
    const Game::NodeId before = m_step < 0 ? Game::RootNode : m_order.value(m_step, Game::RootNode);
    m_step = stepIndex;
    m_game.goToNode(id);
    m_board->clearOverlays();
    if (id == Game::RootNode) {
        m_board->setPosition(m_game.startPosition());
        m_board->setLastMove(Move::null());
    } else {
        const Game::NodeId parent = m_game.parent(id);
        const Move move = m_game.nodeMove(id);
        // a variation goes back first: the position before its move, then the move
        if (animate) {
            if (parent != before)
                m_board->setPosition(m_game.nodePosition(parent));
            m_board->animateMove(m_game.nodePosition(parent), move);
        } else {
            m_board->setPosition(m_game.nodePosition(id));
        }
        m_board->setLastMove(move);
        m_board->setCommentAnnotations(m_game.comment(id));
    }
    updateExampleView();
}

void NotationTrainerDialog::step(int delta)
{
    if (delta > 0)
        goToStep(m_step + 1, true);
    else
        goToStep(m_step - 1, false);
}

void NotationTrainerDialog::togglePlay()
{
    if (!m_playTimer)
        return;
    if (m_playTimer->isActive()) {
        m_playTimer->stop();
        m_playButton->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
        return;
    }
    if (m_step + 1 >= m_order.size())
        goToStep(-1, false);
    m_playTimer->start();
    m_playButton->setIcon(style()->standardIcon(QStyle::SP_MediaPause));
    step(1);
}

void NotationTrainerDialog::updateExampleView()
{
    m_notation->refresh();
    const Game::NodeId id = m_step < 0 ? Game::RootNode : m_order.at(m_step);
    m_explain->setHtml(notationexplain::explainNode(m_game, id, letters(), language()));
}

// --- Drills ---------------------------------------------------------------------------

QString NotationTrainerDialog::settingsKey() const
{
    return QStringLiteral("training/notation/%1").arg(QLatin1String(kModeKeys[m_mode]));
}

void NotationTrainerDialog::buildDrill(QVBoxLayout *right)
{
    auto *description = new QLabel(this);
    description->setWordWrap(true);
    switch (m_mode) {
    case PlayMove:
        description->setText(tr("A move is shown in notation. Play it on the board. %1 moves against the clock, "
                                "every mistake costs 5 seconds.")
                                 .arg(kQuestions));
        break;
    case WriteMove:
        description->setText(tr("A move is played on the board. Write it down in notation (with x, + or # where "
                                "needed) and press Enter. %1 moves against the clock, every mistake costs 5 seconds.")
                                 .arg(kQuestions));
        break;
    default:
        description->setText(tr("What does the sign mean? Pick the right answer. %1 questions against the clock, "
                                "every mistake costs 5 seconds.")
                                 .arg(kQuestions));
        break;
    }
    right->addWidget(description);

    m_task = new QLabel(this);
    m_task->setAlignment(Qt::AlignCenter);
    m_task->setWordWrap(true);
    QFont f = m_task->font();
    fontutil::scale(f, m_mode == ReadSigns ? 3 : 2.4);
    f.setBold(true);
    m_task->setFont(f);
    m_task->setMinimumHeight(QFontMetrics(f).height() + 8);
    right->addSpacing(6);
    right->addWidget(m_task);

    if (m_mode == WriteMove) {
        m_input = new QLineEdit(this);
        m_input->setAlignment(Qt::AlignCenter);
        QFont fi = m_input->font();
        fontutil::scale(fi, 1.8);
        m_input->setFont(fi);
        m_input->setEnabled(false);
        m_input->setPlaceholderText(m_pieceLetters == QLatin1String("KDTLS") ? QStringLiteral("Sf3, exd5, O-O, e8=D+")
                                                                            : QStringLiteral("Nf3, exd5, O-O, e8=Q+"));
        connect(m_input, &QLineEdit::returnPressed, this, &NotationTrainerDialog::checkWritten);
        right->addWidget(m_input);
        m_again = new QPushButton(tr("Show the move &again"), this);
        m_again->setAutoDefault(false);
        m_again->setEnabled(false);
        connect(m_again, &QPushButton::clicked, this, &NotationTrainerDialog::showWrittenMove);
        right->addWidget(m_again);
    }
    if (m_mode == ReadSigns) {
        auto *grid = new QGridLayout;
        for (int i = 0; i < 4; ++i) {
            auto *b = new QPushButton(this);
            b->setAutoDefault(false);
            b->setEnabled(false);
            b->setMinimumHeight(b->sizeHint().height() * 2);
            b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
            connect(b, &QPushButton::clicked, this, [this, i] { answerSign(i); });
            grid->addWidget(b, i, 0);
            m_options << b;
        }
        right->addLayout(grid);
        m_board->hide();   // no board needed: the signs are on the right
    }

    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    m_status->setTextFormat(Qt::RichText);
    m_time = new QLabel(this);
    m_best = new QLabel(this);
    right->addWidget(m_status);
    if (m_mode != ReadSigns)
        right->addWidget(m_explain, 1);
    else {
        m_explain->hide();
        right->addStretch(1);
    }
    right->addWidget(m_time);
    right->addWidget(m_best);
    if (m_mode != ReadSigns)
        right->addWidget(m_figurines);
    else
        m_figurines->hide();

    m_start = new QPushButton(tr("&Start"), this);
    // Enter in the input field checks the move, it must not start a new round
    m_start->setAutoDefault(false);
    m_start->setDefault(m_mode != WriteMove);
    connect(m_start, &QPushButton::clicked, this, &NotationTrainerDialog::startRound);
    right->addWidget(m_start);

    connect(m_board, &BoardWidget::moveMade, this, &NotationTrainerDialog::onBoardMove);
    m_tick = new QTimer(this);
    m_tick->setInterval(100);
    connect(m_tick, &QTimer::timeout, this, &NotationTrainerDialog::updateTime);

    const qint64 best = QSettings().value(settingsKey() + QStringLiteral("/best"), 0).toLongLong();
    m_best->setText(best > 0 ? tr("Best time: %1 s").arg(seconds(best)) : QString());
    m_explain->setHtml(m_mode == PlayMove
                           ? tr("<p>Example: <b>%1</b> means: a knight moves to f3.</p>")
                                 .arg(localizeSan(QStringLiteral("Nf3"), m_pieceLetters))
                           : tr("<p>Example: a knight moves from g1 to f3: you write <b>%1</b>.</p>")
                                 .arg(localizeSan(QStringLiteral("Nf3"), m_pieceLetters)));
    if (m_mode == ReadSigns)
        m_task->setText(QStringLiteral("?!"));
}

void NotationTrainerDialog::startRound()
{
    m_running = true;
    m_question = 0;
    m_mistakes = 0;
    m_penaltyMs = 0;
    m_start->setText(tr("&Start again"));
    if (m_mode == ReadSigns) {
        m_signOrder.clear();
        for (int i = 0; i < kSignCount; ++i)
            m_signOrder << i;
        std::shuffle(m_signOrder.begin(), m_signOrder.end(), *QRandomGenerator::global());
        m_signOrder.resize(qMin(kQuestions, kSignCount));
    }
    m_clock.start();
    m_tick->start();
    nextQuestion();
}

void NotationTrainerDialog::nextQuestion()
{
    if (!m_running)
        return;
    if (m_question >= kQuestions) {
        finishRound();
        return;
    }
    m_answered = false;
    m_status->setText(tr("Question %1 of %2").arg(m_question + 1).arg(kQuestions));
    m_board->clearMarks();
    m_board->clearOverlays();
    if (m_mode == ReadSigns) {
        const int right = m_signOrder.at(m_question);
        const bool german = language() == QLatin1String("de");
        m_task->setText(signText(right, german));
        QVector<int> options { right };
        while (options.size() < 4) {
            const int o = QRandomGenerator::global()->bounded(kSignCount);
            if (!options.contains(o))
                options << o;
        }
        std::shuffle(options.begin(), options.end(), *QRandomGenerator::global());
        for (int i = 0; i < 4; ++i) {
            const Sign &s = kSigns[options.at(i)];
            m_options.at(i)->setText(QString::fromUtf8(german ? s.de : s.en));
            m_options.at(i)->setEnabled(true);
            m_options.at(i)->setStyleSheet(QString());
            if (options.at(i) == right)
                m_rightOption = i;
        }
        return;
    }
    if (!pickQuestion(&m_pos, &m_move, &m_san)) {
        m_status->setText(tr("No positions found."));
        m_running = false;
        return;
    }
    m_board->setFlipped(m_pos.sideToMove() == Black);
    m_board->setPosition(m_pos);
    m_board->setLastMove(Move::null());
    m_explain->clear();
    if (m_mode == PlayMove) {
        m_task->setText(notationexplain::writtenMove(m_pos, m_san, {}, letters()));
        m_board->setMovableColors(m_pos.sideToMove() == White, m_pos.sideToMove() == Black);
    } else {
        m_task->setText(m_pos.sideToMove() == White ? QStringLiteral("%1. ?").arg(m_pos.fullmoveNumber())
                                                    : QStringLiteral("%1... ?").arg(m_pos.fullmoveNumber()));
        m_board->setMovableColors(false, false);
        m_input->clear();
        m_input->setEnabled(true);
        m_input->setFocus();
        m_again->setEnabled(true);
        QTimer::singleShot(500, this, &NotationTrainerDialog::showWrittenMove);
    }
}

void NotationTrainerDialog::showWrittenMove()
{
    if (m_mode != WriteMove || !m_running)
        return;
    m_board->setPosition(m_pos);
    m_board->animateMove(m_pos, m_move, 700);
    m_board->setLastMove(m_move);
}

void NotationTrainerDialog::mistake(const QString &text)
{
    ++m_mistakes;
    m_penaltyMs += kPenaltyMs;
    m_status->setText(QStringLiteral("<span style=\"color:#c62828\"><b>%1</b></span> %2")
                          .arg(tr("Not quite."), text));
}

void NotationTrainerDialog::onBoardMove(Move move)
{
    if (m_mode != PlayMove || !m_running || m_answered)
        return;
    const QString written = notationexplain::writtenMove(m_pos, m_san, {}, letters());
    if (move == m_move) {
        m_answered = true;
        m_board->setMovableColors(false, false);
        m_board->animateMove(m_pos, move, 0);
        m_board->setLastMove(move);
        m_board->setMark(move.to(), kGood);
        m_status->setText(QStringLiteral("<span style=\"color:#2e7d32\"><b>%1</b></span>").arg(tr("Right!")));
        m_explain->setHtml(notationexplain::explainSan(m_pos, m_san, letters(), language()));
        ++m_question;
        QTimer::singleShot(1100, this, &NotationTrainerDialog::nextQuestion);
        return;
    }
    const QString played = notationexplain::writtenMove(m_pos, toSan(m_pos, move), {}, letters());
    mistake(tr("You played %1, but the move to play is %2. Read it part by part:").arg(played.toHtmlEscaped(), written.toHtmlEscaped()));
    m_board->setMark(move.to(), kBad);
    m_explain->setHtml(notationexplain::explainSan(m_pos, m_san, letters(), language()));
}

void NotationTrainerDialog::checkWritten()
{
    if (m_mode != WriteMove || !m_running || m_answered)
        return;
    const QString text = normalizedInput(m_input->text(), m_pieceLetters);
    if (text.isEmpty())
        return;
    const QString written = notationexplain::writtenMove(m_pos, m_san, {}, letters());
    const Move parsed = parseSan(m_pos, text);
    QString problem;
    if (parsed.isNull()) {
        problem = tr("%1 is not a move in this position (or it is not clear which piece is meant).")
                      .arg(m_input->text().toHtmlEscaped());
    } else if (parsed != m_move) {
        problem = tr("%1 is a different move.").arg(m_input->text().toHtmlEscaped());
    } else {
        const bool mate = m_san.endsWith(QLatin1Char('#'));
        const bool check = m_san.endsWith(QLatin1Char('+'));
        const bool capture = m_pos.isCapture(m_move) && !m_move.isCastling();
        if (mate && !text.contains(QLatin1Char('#')))
            problem = tr("The move is right, but it gives mate: the # is missing.");
        else if (check && !text.contains(QLatin1Char('+')))
            problem = tr("The move is right, but it gives check: the + is missing.");
        else if (capture && !text.contains(QLatin1Char('x')) && !text.contains(QLatin1Char(':')))
            problem = tr("The move is right, but it captures: the x is missing.");
    }
    if (!problem.isEmpty()) {
        mistake(problem + QLatin1Char(' ') + tr("Right is <b>%1</b>.").arg(written.toHtmlEscaped()));
        m_explain->setHtml(notationexplain::explainSan(m_pos, m_san, letters(), language()));
        m_input->selectAll();
        return;
    }
    m_answered = true;
    m_input->setEnabled(false);
    m_status->setText(QStringLiteral("<span style=\"color:#2e7d32\"><b>%1</b></span> %2")
                          .arg(tr("Right!"), written.toHtmlEscaped()));
    m_explain->setHtml(notationexplain::explainSan(m_pos, m_san, letters(), language()));
    m_board->setMark(m_move.to(), kGood);
    ++m_question;
    QTimer::singleShot(1100, this, &NotationTrainerDialog::nextQuestion);
}

void NotationTrainerDialog::answerSign(int option)
{
    if (m_mode != ReadSigns || !m_running || m_answered)
        return;
    m_answered = true;
    for (QPushButton *b : m_options)
        b->setEnabled(false);
    m_options.at(m_rightOption)->setStyleSheet(QStringLiteral("background-color:#66bb6a; color:black;"));
    int delay = 600;
    if (option == m_rightOption) {
        m_status->setText(QStringLiteral("<span style=\"color:#2e7d32\"><b>%1</b></span>").arg(tr("Right!")));
    } else {
        m_options.at(option)->setStyleSheet(QStringLiteral("background-color:#ef5350; color:black;"));
        mistake(tr("Right is: %1.").arg(m_options.at(m_rightOption)->text().toHtmlEscaped()));
        delay = 2200;
    }
    ++m_question;
    QTimer::singleShot(delay, this, &NotationTrainerDialog::nextQuestion);
}

void NotationTrainerDialog::updateTime()
{
    if (!m_running)
        return;
    m_time->setText(tr("Time: %1 s (mistakes: %2)").arg(seconds(m_clock.elapsed() + m_penaltyMs)).arg(m_mistakes));
}

void NotationTrainerDialog::finishRound()
{
    m_running = false;
    m_tick->stop();
    const qint64 total = m_clock.elapsed() + m_penaltyMs;
    updateTime();
    m_time->setText(tr("Time: %1 s (mistakes: %2)").arg(seconds(total)).arg(m_mistakes));
    QSettings s;
    const qint64 best = s.value(settingsKey() + QStringLiteral("/best"), 0).toLongLong();
    QString text = tr("Done! %1 s with %2 mistakes.").arg(seconds(total)).arg(m_mistakes);
    if (best <= 0 || total < best) {
        s.setValue(settingsKey() + QStringLiteral("/best"), total);
        m_best->setText(tr("Best time: %1 s").arg(seconds(total)));
        if (best > 0)
            text += QLatin1Char(' ') + tr("A new best time!");
    }
    m_status->setText(QStringLiteral("<b>%1</b>").arg(text.toHtmlEscaped()));
    m_task->setText(QString());
    m_board->setMovableColors(false, false);
    if (m_input)
        m_input->setEnabled(false);
    if (m_again)
        m_again->setEnabled(false);
    m_start->setText(tr("&Start"));
}
