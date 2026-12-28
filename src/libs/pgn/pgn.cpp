// SPDX-License-Identifier: GPL-3.0-or-later
#include "pgn.h"

#include <chesscore/notation.h>

#include <QFile>
#include <QRegularExpression>

namespace mbc::pgn {

namespace {

const char *const kSevenTagRoster[] = { "Event", "Site", "Date", "Round", "White", "Black", "Result" };

QString escapeTagValue(QString v)
{
    v.replace(QLatin1Char('\\'), QLatin1String("\\\\"));
    v.replace(QLatin1Char('"'), QLatin1String("\\\""));
    return v;
}

QString defaultTagValue(const QString &name)
{
    if (name == QLatin1String("Date"))
        return QStringLiteral("????.??.??");
    return QStringLiteral("?");
}

bool isResultToken(const QString &t)
{
    return t == QLatin1String("1-0") || t == QLatin1String("0-1") || t == QLatin1String("1/2-1/2")
        || t == QLatin1String("*");
}

bool isCastlingToken(const QString &t)
{
    QString s = t;
    while (!s.isEmpty() && QStringLiteral("+#!?").contains(s.back()))
        s.chop(1);
    s.replace(QLatin1Char('0'), QLatin1Char('O'));
    return s == QLatin1String("O-O") || s == QLatin1String("O-O-O");
}

// Parser state for one game
struct GameBuilder
{
    Game game;
    bool hasContent = false;     // tags or moves seen
    bool started = false;        // start position set up (after the tag section)
    bool broken = false;         // invalid FEN: ignore the movetext
    int brokenDepth = -1;        // illegal move in a variation at this depth: skip it
    QVector<Game::NodeId> stack; // cursor before each open variation
    QMap<QString, QString> tags;

    void begin(QStringList *errors, int number)
    {
        if (started)
            return;
        started = true;
        Position start = Position::startPosition();
        const QString fen = tags.value(QStringLiteral("FEN"));
        if (!fen.isEmpty()) {
            QString err;
            if (!start.setFromFen(fen, &err)) {
                if (errors)
                    *errors << QStringLiteral("Game %1: invalid FEN (%2)").arg(number).arg(err);
                broken = true;
                start = Position::startPosition();
            }
        }
        // Chess960: [Variant "Chess960"] (also "Fischerandom", "chess 960" ...)
        const QString variant = tags.value(QStringLiteral("Variant")).toLower().remove(QLatin1Char(' '));
        if (variant.contains(QLatin1String("960")) || variant.startsWith(QLatin1String("fischer")))
            start.setChess960(true);
        game.reset(start);
        for (auto it = tags.constBegin(); it != tags.constEnd(); ++it)
            if (it.key() != QLatin1String("FEN") && it.key() != QLatin1String("SetUp"))
                game.setTag(it.key(), it.value());
        game.setResult(resultFromString(tags.value(QStringLiteral("Result"))));
    }
};


QString commentToken(const QString &text, const Evaluation &eval)
{
    QString c = text;
    c.replace(QLatin1Char('}'), QLatin1Char(')'));
    if (eval.valid)
        c = QStringLiteral("[%eval %1]").arg(eval.mate ? eval.toString() : QString::number(eval.value / 100.0, 'f', 2))
            + (c.isEmpty() ? QString() : QStringLiteral(" ") + c);
    return QStringLiteral("{%1}").arg(c);
}

// Tokens for one move: number (if needed), SAN, NAGs, comment
void writeMove(const Game &game, Game::NodeId id, bool forceNumber, QStringList *tokens)
{
    const Position &before = game.nodePosition(game.parent(id));
    const int number = before.fullmoveNumber();
    if (before.sideToMove() == White)
        *tokens << QStringLiteral("%1.").arg(number);
    else if (forceNumber)
        *tokens << QStringLiteral("%1...").arg(number);
    *tokens << game.nodeSan(id);
    for (const int nag : game.nags(id))
        *tokens << QStringLiteral("$%1").arg(nag);
    if (!game.comment(id).isEmpty() || game.evaluation(id).valid)
        *tokens << commentToken(game.comment(id), game.evaluation(id));
}

// Writes the main continuation from "from" on, with the variations at every move.
void writeContinuation(const Game &game, Game::NodeId from, bool forceNumber, QStringList *tokens)
{
    Game::NodeId current = from;
    bool force = forceNumber;
    while (!game.children(current).isEmpty()) {
        const QVector<Game::NodeId> &kids = game.children(current);
        const Game::NodeId main = kids.first();
        writeMove(game, main, force, tokens);
        force = !game.comment(main).isEmpty() || game.evaluation(main).valid;
        for (int k = 1; k < kids.size(); ++k) {
            tokens->append(QStringLiteral("("));
            writeMove(game, kids.at(k), true, tokens);
            writeContinuation(game, kids.at(k), !game.comment(kids.at(k)).isEmpty(), tokens);
            tokens->append(QStringLiteral(")"));
            force = true;
        }
        current = main;
    }
}

int brokenAt(const GameBuilder &b)
{
    return b.brokenDepth >= 0 && b.stack.size() >= b.brokenDepth ? b.brokenDepth : -1;
}

// Attaches a comment to the current move; "[%eval 0.35]" becomes the evaluation.
void addComment(Game *game, QString text)
{
    static const QRegularExpression evalRx(QStringLiteral("\\[%eval\\s+([^\\]\\s]+)\\s*\\]"));
    const QRegularExpressionMatch m = evalRx.match(text);
    if (m.hasMatch()) {
        const Evaluation e = Evaluation::fromString(m.captured(1));
        if (e.valid)
            game->setEvaluation(game->currentNode(), e);
        text.remove(m.capturedStart(), m.capturedLength());
    }
    text = text.simplified();
    if (text.isEmpty())
        return;
    const Game::NodeId id = game->currentNode();
    const QString old = game->comment(id);
    game->setComment(id, old.isEmpty() ? text : old + QLatin1Char(' ') + text);
}

// ChessBase writes the evaluations of a game as one profile in the first comment:
// "[%evp first,last,v1,v2,...]", centipawns from White's point of view, one value per
// position from ply `first` on. They become the evaluations of the main line.
void applyEvaluationProfile(Game *game)
{
    static const QRegularExpression evpRx(QStringLiteral("\\[%evp\\s+([-0-9,\\s]+)\\]"));
    QString comment = game->comment(Game::RootNode);
    const QRegularExpressionMatch m = evpRx.match(comment);
    if (!m.hasMatch())
        return;
    const QStringList parts = m.captured(1).split(QLatin1Char(','), Qt::SkipEmptyParts);
    comment.remove(m.capturedStart(), m.capturedLength());
    game->setComment(Game::RootNode, comment.simplified());
    if (parts.size() < 3)
        return;
    const int first = parts.at(0).trimmed().toInt();
    const QVector<Game::NodeId> line = game->mainLine();
    for (int k = 2; k < parts.size(); ++k) {
        const int ply = first + k - 2; // 0 = start position
        if (ply < 1 || ply > line.size())
            continue;
        const Game::NodeId id = line.at(ply - 1);
        if (game->evaluation(id).valid)
            continue;
        bool ok = false;
        const int value = parts.at(k).trimmed().toInt(&ok);
        if (!ok)
            continue;
        Evaluation e;
        e.valid = true;
        e.value = qBound(-30000, value, 30000);
        game->setEvaluation(id, e);
    }
}

} // namespace

QString write(const Game &game)
{
    QString out;
    QMap<QString, QString> tags = game.tags();
    tags.insert(QStringLiteral("Result"), resultToString(game.result()));

    for (const char *name : kSevenTagRoster) {
        const QString n = QLatin1String(name);
        const QString v = tags.value(n);
        out += QStringLiteral("[%1 \"%2\"]\n").arg(n, escapeTagValue(v.isEmpty() ? defaultTagValue(n) : v));
        tags.remove(n);
    }
    tags.remove(QStringLiteral("SetUp"));
    tags.remove(QStringLiteral("FEN"));
    const Position &start = game.startPosition();
    if (start.isChess960() && !tags.contains(QStringLiteral("Variant")))
        tags.insert(QStringLiteral("Variant"), QStringLiteral("Chess960"));
    if (start.toFen() != QLatin1String(Position::StartFen) || start.isChess960()) {
        out += QStringLiteral("[SetUp \"1\"]\n");
        out += QStringLiteral("[FEN \"%1\"]\n").arg(start.toFen());
    }
    for (auto it = tags.constBegin(); it != tags.constEnd(); ++it)
        out += QStringLiteral("[%1 \"%2\"]\n").arg(it.key(), escapeTagValue(it.value()));
    out += QLatin1Char('\n');

    // Movetext with variations, comments, NAGs and evaluations
    QStringList tokens;
    if (!game.comment(Game::RootNode).isEmpty())
        tokens << commentToken(game.comment(Game::RootNode), Evaluation());
    writeContinuation(game, Game::RootNode, true, &tokens);
    tokens << resultToString(game.result());

    QString line;
    for (const QString &t : tokens) {
        if (!line.isEmpty() && line.size() + 1 + t.size() > 79) {
            out += line + QLatin1Char('\n');
            line.clear();
        }
        if (!line.isEmpty() && !line.endsWith(QLatin1Char('(')) && t != QLatin1String(")"))
            line += QLatin1Char(' ');
        line += t;
    }
    out += line + QStringLiteral("\n\n");
    return out;
}

QVector<Game> read(const QString &text, QStringList *errors)
{
    QVector<Game> games;
    GameBuilder b;

    auto finish = [&]() {
        if (b.hasContent) {
            b.begin(errors, games.size() + 1);
            applyEvaluationProfile(&b.game);
            b.game.goToStart();
            b.game.goToLineEnd();
            games.push_back(b.game);
        }
        b = GameBuilder();
    };

    const int n = text.size();
    int i = 0;
    bool lineStart = true;
    while (i < n) {
        const QChar c = text.at(i);

        if (c == QLatin1Char('\n')) {
            lineStart = true;
            ++i;
            continue;
        }
        if (c.isSpace()) {
            ++i;
            continue;
        }
        const bool atLineStart = lineStart;
        lineStart = false;

        // Escape line
        if (c == QLatin1Char('%') && atLineStart) {
            while (i < n && text.at(i) != QLatin1Char('\n'))
                ++i;
            continue;
        }
        // Comments
        if (c == QLatin1Char('{')) {
            const int end = text.indexOf(QLatin1Char('}'), i + 1);
            const QString body = text.mid(i + 1, (end < 0 ? n : end) - i - 1);
            i = end < 0 ? n : end + 1;
            if (b.hasContent && brokenAt(b) < 0) {
                b.begin(errors, games.size() + 1);
                addComment(&b.game, body);
            }
            continue;
        }
        if (c == QLatin1Char(';')) {
            const int start = i + 1;
            while (i < n && text.at(i) != QLatin1Char('\n'))
                ++i;
            if (b.hasContent && brokenAt(b) < 0) {
                b.begin(errors, games.size() + 1);
                addComment(&b.game, text.mid(start, i - start));
            }
            continue;
        }
        // Variations: an alternative to the move just played
        if (c == QLatin1Char('(')) {
            ++i;
            if (b.hasContent) {
                b.begin(errors, games.size() + 1);
                b.stack.append(b.game.currentNode());
                if (brokenAt(b) < 0 && b.game.currentNode() != Game::RootNode)
                    b.game.goBack();
            }
            continue;
        }
        if (c == QLatin1Char(')')) {
            ++i;
            if (!b.stack.isEmpty()) {
                b.game.goToNode(b.stack.takeLast());
                if (b.brokenDepth > b.stack.size())
                    b.brokenDepth = -1;
            }
            continue;
        }
        // Tag pair
        if (c == QLatin1Char('[') && b.stack.isEmpty()) {
            if (b.started) // tags after movetext: next game
                finish();
            int j = i + 1;
            while (j < n && text.at(j).isSpace())
                ++j;
            const int nameStart = j;
            while (j < n && (text.at(j).isLetterOrNumber() || text.at(j) == QLatin1Char('_')))
                ++j;
            const QString name = text.mid(nameStart, j - nameStart);
            while (j < n && text.at(j) != QLatin1Char('"') && text.at(j) != QLatin1Char(']'))
                ++j;
            QString value;
            if (j < n && text.at(j) == QLatin1Char('"')) {
                ++j;
                while (j < n && text.at(j) != QLatin1Char('"')) {
                    if (text.at(j) == QLatin1Char('\\') && j + 1 < n)
                        ++j;
                    value += text.at(j);
                    ++j;
                }
                ++j;
            }
            while (j < n && text.at(j) != QLatin1Char(']') && text.at(j) != QLatin1Char('\n'))
                ++j;
            i = j < n && text.at(j) == QLatin1Char(']') ? j + 1 : j;
            if (!name.isEmpty()) {
                b.tags.insert(name, value);
                b.hasContent = true;
            }
            continue;
        }

        // A token up to the next delimiter
        int j = i;
        while (j < n && !text.at(j).isSpace() && !QStringLiteral("{}();[]").contains(text.at(j)))
            ++j;
        if (j == i) { // stray delimiter such as ']' or '}'
            ++i;
            continue;
        }
        QString token = text.mid(i, j - i);
        i = j;

        if (token.startsWith(QLatin1Char('$'))) {
            bool ok = false;
            const int nag = token.mid(1).toInt(&ok);
            if (ok && b.started && brokenAt(b) < 0 && b.game.currentNode() != Game::RootNode) {
                QVector<int> nags = b.game.nags(b.game.currentNode());
                nags.append(nag);
                b.game.setNags(b.game.currentNode(), nags);
            }
            continue;
        }
        if (isResultToken(token)) {
            if (!b.stack.isEmpty())
                continue; // stray result inside a variation
            b.hasContent = true;
            b.begin(errors, games.size() + 1);
            const Result r = resultFromString(token);
            if (r != Result::Unknown || b.game.result() == Result::Unknown)
                b.game.setResult(r);
            finish();
            continue;
        }
        // Move numbers, possibly glued to the move ("12.e4", "12...Nf6")
        if (!isCastlingToken(token)) {
            int k = 0;
            while (k < token.size() && token.at(k).isDigit())
                ++k;
            // also dots alone, as in "12. ... Nf6"
            if (k < token.size() && token.at(k) == QLatin1Char('.')) {
                while (k < token.size() && token.at(k) == QLatin1Char('.'))
                    ++k;
                token = token.mid(k);
            } else if (k == token.size()) {
                continue; // bare number
            }
        }
        if (token.isEmpty() || token == QLatin1String("e.p.")) // "exd6 e.p."
            continue;

        b.hasContent = true;
        b.begin(errors, games.size() + 1);
        if (b.broken || brokenAt(b) >= 0)
            continue;
        // move suffixes ! ? !! ?? !? ?! become NAGs
        int nag = 0;
        static const char *const suffixes[] = { "!!", "??", "!?", "?!", "!", "?" };
        static const int suffixNags[] = { 3, 4, 5, 6, 1, 2 };
        for (int k = 0; k < 6; ++k) {
            if (token.endsWith(QLatin1String(suffixes[k]))) {
                nag = suffixNags[k];
                token.chop(int(qstrlen(suffixes[k])));
                break;
            }
        }
        const Move m = parseSan(b.game.position(), token);
        if (m.isNull() || !b.game.addMove(m)) {
            if (errors)
                *errors << QStringLiteral("Game %1: illegal or unreadable move \"%2\" after %3 plies")
                               .arg(games.size() + 1)
                               .arg(token)
                               .arg(b.game.plyCount());
            if (b.stack.isEmpty())
                b.broken = true;          // main line: ignore the rest
            else
                b.brokenDepth = b.stack.size(); // skip the rest of this variation
        } else if (nag) {
            b.game.setNags(b.game.currentNode(), { nag });
        }
    }
    finish();
    return games;
}

QString decode(const QByteArray &bytes)
{
    QByteArray data = bytes;
    if (data.startsWith("\xEF\xBB\xBF"))
        data.remove(0, 3);
    const QString utf8 = QString::fromUtf8(data);
    // Invalid UTF-8 shows up as U+FFFD; then the file is most likely Windows-1252
    // (ChessBase, Fritz) or Latin-1.
    if (utf8.contains(QChar::ReplacementCharacter) && !data.contains("\xEF\xBF\xBD"))
        return fromWindows1252(data);
    return utf8;
}

QString fromWindows1252(const QByteArray &bytes)
{
    static const ushort high[32] = {
        0x20ac, 0x0081, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021, 0x02c6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008d,
        0x017d, 0x008f, 0x0090, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x02dc, 0x2122, 0x0161, 0x203a,
        0x0153, 0x009d, 0x017e, 0x0178,
    };
    QString s = QString::fromLatin1(bytes);
    for (QChar &c : s)
        if (c.unicode() >= 0x80 && c.unicode() < 0xa0)
            c = QChar(high[c.unicode() - 0x80]);
    return s;
}

CommentGraphics commentGraphics(const QString &comment)
{
    CommentGraphics g;
    if (!comment.contains(QLatin1String("[%")))
        return g;
    static const QRegularExpression rx(QStringLiteral("\\[%(csl|cal)\\s+([^\\]]*)\\]"));
    auto it = rx.globalMatch(comment);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const bool arrows = m.captured(1) == QLatin1String("cal");
        for (const QString &item : m.captured(2).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            const QString t = item.trimmed();
            if (t.size() != (arrows ? 5 : 3))
                continue;
            Mark mark;
            mark.color = t.at(0).toUpper();
            mark.square = parseSquare(t.mid(1, 2));
            if (arrows)
                mark.to = parseSquare(t.mid(3, 2));
            if (mark.square == NoSquare || (arrows && mark.to == NoSquare))
                continue;
            (arrows ? g.arrows : g.squares).append(mark);
        }
    }
    return g;
}

QString commentText(const QString &comment)
{
    if (!comment.contains(QLatin1String("[%")))
        return comment;
    static const QRegularExpression rx(QStringLiteral("\\[%\\w+[^\\]]*\\]"));
    QString s = comment;
    s.remove(rx);
    return s.simplified();
}

QString removeCommentGraphics(const QString &comment)
{
    if (!comment.contains(QLatin1String("[%")))
        return comment;
    static const QRegularExpression rx(QStringLiteral("\\s*\\[%(csl|cal)\\s+[^\\]]*\\]"));
    QString s = comment;
    s.remove(rx);
    return s.trimmed();
}

QString toggleCommentMark(const QString &comment, int from, int to, QChar color)
{
    if (from < 0 || from > 63 || to < 0 || to > 63)
        return comment;
    CommentGraphics g = commentGraphics(comment);
    color = color.toUpper();
    const bool arrow = from != to;
    QVector<Mark> &list = arrow ? g.arrows : g.squares;
    bool found = false;
    for (int i = 0; i < list.size(); ++i) {
        if (list[i].square != from || (arrow && list[i].to != to))
            continue;
        found = true;
        if (list[i].color == color)
            list.removeAt(i);
        else
            list[i].color = color;
        break;
    }
    if (!found) {
        Mark m;
        m.square = from;
        m.to = arrow ? to : -1;
        m.color = color;
        list.append(m);
    }
    QStringList cmds;
    auto sq = [](int s) { return QString(QChar('a' + s % 8)) + QChar('1' + s / 8); };
    QStringList items;
    for (const Mark &m : g.squares)
        items << QString(m.color) + sq(m.square);
    if (!items.isEmpty())
        cmds << QStringLiteral("[%csl ") + items.join(QLatin1Char(',')) + QLatin1Char(']');
    items.clear();
    for (const Mark &m : g.arrows)
        items << QString(m.color) + sq(m.square) + sq(m.to);
    if (!items.isEmpty())
        cmds << QStringLiteral("[%cal ") + items.join(QLatin1Char(',')) + QLatin1Char(']');
    const QString rest = removeCommentGraphics(comment);
    if (!rest.isEmpty())
        cmds << rest;
    return cmds.join(QLatin1Char(' '));
}

bool readFile(const QString &fileName, QVector<Game> *games, QString *error)
{
    QFile f(fileName);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = f.errorString();
        return false;
    }
    QStringList problems;
    *games = read(decode(f.readAll()), &problems);
    if (error)
        *error = problems.join(QLatin1Char('\n'));
    return true;
}

namespace {
bool writeText(const QString &fileName, const QString &text, QIODevice::OpenMode mode, QString *error)
{
    QFile f(fileName);
    if (!f.open(mode)) {
        if (error)
            *error = f.errorString();
        return false;
    }
    const QByteArray data = text.toUtf8();
    if (f.write(data) != data.size()) {
        if (error)
            *error = f.errorString();
        return false;
    }
    return true;
}
} // namespace

bool appendToFile(const QString &fileName, const Game &game, QString *error)
{
    return writeText(fileName, write(game), QIODevice::WriteOnly | QIODevice::Append, error);
}

bool writeFile(const QString &fileName, const Game &game, QString *error)
{
    return writeText(fileName, write(game), QIODevice::WriteOnly | QIODevice::Truncate, error);
}

} // namespace mbc::pgn
