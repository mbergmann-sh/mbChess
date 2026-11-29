// SPDX-License-Identifier: GPL-3.0-or-later
#include "schoollesson.h"

#include "datafolders.h"
#include "languagemanager.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QRegularExpression>
#include <QTextStream>

#include <algorithm>

using namespace mbc;

QString SchoolText::text() const
{
    // not cached: the language can be switched while the program runs
    const bool german = LanguageManager::activeLanguage() == QLatin1String("de");
    if (german)
        return de.isEmpty() ? en : de;
    return en.isEmpty() ? de : en;
}

int SchoolChapter::exerciseCount() const
{
    int n = 0;
    for (const SchoolItem &i : items)
        n += i.isLesson ? 0 : 1;
    return n;
}

namespace school {

QString partName(int part)
{
    switch (part) {
    case 1: return QCoreApplication::translate("ChessSchool", "Part 1: The pieces and the rules");
    case 2: return QCoreApplication::translate("ChessSchool", "Part 2: Attack, defence and mating patterns");
    case 3: return QCoreApplication::translate("ChessSchool", "Part 3: Tactics and endgames");
    case 4: return QCoreApplication::translate("ChessSchool", "Part 4: Practice games");
    default: return QCoreApplication::translate("ChessSchool", "Part %1").arg(part);
    }
}

QColor colorByName(const QString &name)
{
    const QString n = name.toLower();
    if (n == QLatin1String("green")) return QColor(70, 170, 60);
    if (n == QLatin1String("blue")) return QColor(60, 110, 210);
    if (n == QLatin1String("red")) return QColor(220, 50, 40);
    if (n == QLatin1String("orange")) return QColor(240, 150, 30);
    if (n == QLatin1String("yellow")) return QColor(235, 210, 40);
    if (n == QLatin1String("purple")) return QColor(150, 70, 190);
    if (n == QLatin1String("grey") || n == QLatin1String("gray")) return QColor(120, 120, 120);
    return QColor();
}

QString toHtml(const QString &text)
{
    QString s = text.toHtmlEscaped();
    s.replace(QRegularExpression(QStringLiteral("\\*\\*(.+?)\\*\\*")), QStringLiteral("<b>\\1</b>"));
    s.replace(QRegularExpression(QStringLiteral("\\*(.+?)\\*")), QStringLiteral("<i>\\1</i>"));
    s.replace(QLatin1String("\n"), QLatin1String("<br>"));
    return s;
}

bool positionFromFen(const QString &fen, Position *pos, QString *error)
{
    if (pos->setFromFen(fen, error))
        return true;
    const QStringList f = fen.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (f.isEmpty())
        return false;
    const QStringList ranks = f.first().split(QLatin1Char('/'));
    if (ranks.size() != 8)
        return false;
    Position p;
    for (int r = 0; r < 8; ++r) {
        int file = 0;
        for (const QChar ch : ranks.at(r)) {
            if (ch.isDigit()) {
                file += ch.digitValue();
                continue;
            }
            static const QString letters = QStringLiteral("PNBRQKpnbrqk");
            const int idx = letters.indexOf(ch);
            if (idx < 0 || file > 7)
                return false;
            p.setPiece(makeSquare(file, 7 - r), Piece(idx));
            ++file;
        }
        if (file != 8)
            return false;
    }
    p.setSideToMove(f.size() > 1 && f.at(1) == QLatin1String("b") ? Black : White);
    *pos = p;
    if (error)
        error->clear();
    return true;
}

namespace {

bool parseCommands(const QString &line, QVector<SchoolCommand> *out, QString *error)
{
    const QStringList parts = line.split(QLatin1Char(';'), Qt::SkipEmptyParts);
    for (QString part : parts) {
        part = part.trimmed();
        if (part.isEmpty())
            continue;
        QStringList w = part.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        const QString verb = w.takeFirst().toLower();
        SchoolCommand c;
        if (verb == QLatin1String("fen")) {
            c.kind = SchoolCommand::Fen;
            c.fen = w.join(QLatin1Char(' '));
            out->append(c);
            continue;
        }
        if (verb == QLatin1String("move") || verb == QLatin1String("arrow") || verb == QLatin1String("darrow")) {
            c.kind = verb == QLatin1String("move") ? SchoolCommand::Move
                : verb == QLatin1String("arrow")   ? SchoolCommand::Arrow
                                                   : SchoolCommand::DashedArrow;
            if (w.isEmpty() || w.first().size() < 4) {
                *error = QStringLiteral("bad move in \"%1\"").arg(part);
                return false;
            }
            const QString m = w.takeFirst();
            const int from = parseSquare(m.left(2)), to = parseSquare(m.mid(2, 2));
            if (from == NoSquare || to == NoSquare) {
                *error = QStringLiteral("bad squares in \"%1\"").arg(part);
                return false;
            }
            PieceType promo = NoPieceType;
            if (m.size() == 5) {
                switch (m.at(4).toLower().toLatin1()) {
                case 'q': promo = Queen; break;
                case 'r': promo = Rook; break;
                case 'b': promo = Bishop; break;
                case 'n': promo = Knight; break;
                default: break;
                }
            }
            c.move = Move(from, to, promo);
            c.color = colorByName(w.isEmpty() ? QStringLiteral("green") : w.first());
            if (!c.color.isValid())
                c.color = colorByName(QStringLiteral("green"));
            out->append(c);
            continue;
        }
        if (verb == QLatin1String("mark") || verb == QLatin1String("frame") || verb == QLatin1String("rect")
            || verb == QLatin1String("bubble")) {
            c.kind = verb == QLatin1String("mark") ? SchoolCommand::Mark
                : verb == QLatin1String("frame")   ? SchoolCommand::Frame
                : verb == QLatin1String("rect")    ? SchoolCommand::Rect
                                                   : SchoolCommand::Bubble;
            for (const QString &x : w) {
                const int sq = parseSquare(x);
                if (sq != NoSquare) {
                    c.squares.append(sq);
                    continue;
                }
                const QColor col = colorByName(x);
                if (!col.isValid()) {
                    *error = QStringLiteral("unknown word \"%1\" in \"%2\"").arg(x, part);
                    return false;
                }
                c.color = col;
            }
            if (!c.color.isValid())
                c.color = colorByName(verb == QLatin1String("mark") ? QStringLiteral("yellow") : QStringLiteral("green"));
            if (c.squares.isEmpty() || (c.kind == SchoolCommand::Rect && c.squares.size() != 2)) {
                *error = QStringLiteral("squares missing in \"%1\"").arg(part);
                return false;
            }
            if (c.kind == SchoolCommand::Mark) {
                QColor fill = c.color;
                fill.setAlpha(110);
                c.color = fill;
            }
            out->append(c);
            continue;
        }
        *error = QStringLiteral("unknown command \"%1\"").arg(verb);
        return false;
    }
    return true;
}

QVector<int> parseSquares(const QString &value, bool *ok)
{
    QVector<int> out;
    *ok = true;
    for (const QString &s : value.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
        const int sq = parseSquare(s);
        if (sq == NoSquare)
            *ok = false;
        else
            out.append(sq);
    }
    return out;
}

bool setText(SchoolText *t, const QString &lang, const QString &value)
{
    QString v = value;
    v.replace(QLatin1String("\\n"), QLatin1String("\n"));
    if (lang == QLatin1String("de"))
        t->de = v;
    else if (lang == QLatin1String("en"))
        t->en = v;
    else
        return false;
    return true;
}

} // namespace

bool parseChapter(const QString &text, SchoolChapter *chapter, QString *error)
{
    enum Section { Head, Lesson, Exercise } section = Head;
    SchoolItem *item = nullptr;
    SchoolFrame *frame = nullptr;     // the frame captions belong to
    int optionIndexDe = 0, optionIndexEn = 0;
    int lineNo = 0;
    auto fail = [&](const QString &msg) {
        *error = QStringLiteral("line %1: %2").arg(lineNo).arg(msg);
        return false;
    };

    const QStringList lines = text.split(QLatin1Char('\n'));
    for (QString line : lines) {
        ++lineNo;
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
            continue;
        if (line == QLatin1String("[lesson]") || line == QLatin1String("[exercise]")) {
            section = line == QLatin1String("[lesson]") ? Lesson : Exercise;
            chapter->items.append(SchoolItem());
            item = &chapter->items.last();
            item->isLesson = section == Lesson;
            frame = nullptr;
            optionIndexDe = optionIndexEn = 0;
            continue;
        }
        const int colon = line.indexOf(QLatin1Char(':'));
        if (colon <= 0)
            return fail(QStringLiteral("\"key: value\" expected"));
        QString key = line.left(colon).trimmed();
        const QString value = line.mid(colon + 1).trimmed();
        QString lang;
        const int dot = key.lastIndexOf(QLatin1Char('.'));
        if (dot > 0 && (key.mid(dot + 1) == QLatin1String("de") || key.mid(dot + 1) == QLatin1String("en"))) {
            lang = key.mid(dot + 1);
            key = key.left(dot);
        }

        if (section == Head) {
            if (key == QLatin1String("id"))
                chapter->id = value;
            else if (key == QLatin1String("part"))
                chapter->part = value.toInt();
            else if (key == QLatin1String("order"))
                chapter->order = value.toInt();
            else if (key == QLatin1String("title") && setText(&chapter->title, lang, value)) {
            } else if (key == QLatin1String("intro") && setText(&chapter->intro, lang, value)) {
            } else if (key == QLatin1String("summary") && setText(&chapter->summary, lang, value)) {
            } else
                return fail(QStringLiteral("unknown key \"%1\"").arg(line.left(colon)));
            continue;
        }

        // keys shared by lessons and exercises
        QVector<SchoolFrame> &frames = item->isLesson ? item->lesson.frames : item->exercise.frames;
        if (key == QLatin1String("frame")) {
            frames.append(SchoolFrame());
            frame = &frames.last();
            QString err;
            if (!parseCommands(value, &frame->commands, &err))
                return fail(err);
            continue;
        }
        if (key == QLatin1String("caption") || key == QLatin1String("bubble")) {
            if (!frame)
                return fail(QStringLiteral("caption/bubble before the first frame"));
            setText(key == QLatin1String("caption") ? &frame->caption : &frame->bubble, lang, value);
            continue;
        }
        if (key == QLatin1String("fen")) {
            Position p;
            QString err;
            if (!positionFromFen(value, &p, &err))
                return fail(QStringLiteral("bad FEN: %1").arg(err));
            (item->isLesson ? item->lesson.fen : item->exercise.fen) = value;
            continue;
        }
        if (key == QLatin1String("flip")) {
            (item->isLesson ? item->lesson.flip : item->exercise.flip) = value == QLatin1String("1");
            continue;
        }

        if (item->isLesson) {
            SchoolLesson &l = item->lesson;
            if (key == QLatin1String("title") && setText(&l.title, lang, value)) {
            } else if (key == QLatin1String("text") && setText(&l.text, lang, value)) {
            } else if (key == QLatin1String("card.title") && setText(&l.cardTitle, lang, value)) {
            } else if (key == QLatin1String("card") && setText(&l.card, lang, value)) {
            } else
                return fail(QStringLiteral("unknown key \"%1\"").arg(line.left(colon)));
            continue;
        }

        SchoolExercise &e = item->exercise;
        bool ok = true;
        if (key == QLatin1String("type")) {
            static const char *const names[] = { "moves", "reach", "capture", "mate", "line", "quiz",
                                                 "squares", "survive", "draw", "game", "checks" };
            int t = -1;
            for (int i = 0; i < 11; ++i)
                if (value == QLatin1String(names[i]))
                    t = i;
            if (t < 0)
                return fail(QStringLiteral("unknown type \"%1\"").arg(value));
            e.type = SchoolExercise::Type(t);
            // the usual opponent of the type
            switch (e.type) {
            case SchoolExercise::FreeMoves:
            case SchoolExercise::Quiz:
            case SchoolExercise::Squares: e.opponent = SchoolExercise::NoOpponent; break;
            case SchoolExercise::Line: e.opponent = SchoolExercise::SolutionLine; break;
            case SchoolExercise::Game: e.opponent = SchoolExercise::Engine; break;
            default: e.opponent = SchoolExercise::Defender; break;
            }
        } else if (key == QLatin1String("opp")) {
            if (value == QLatin1String("none"))
                e.opponent = SchoolExercise::NoOpponent;
            else if (value == QLatin1String("defender"))
                e.opponent = SchoolExercise::Defender;
            else if (value == QLatin1String("line"))
                e.opponent = SchoolExercise::SolutionLine;
            else if (value == QLatin1String("engine"))
                e.opponent = SchoolExercise::Engine;
            else if (value == QLatin1String("kpk"))
                e.opponent = SchoolExercise::Kpk;
            else
                return fail(QStringLiteral("unknown opponent \"%1\"").arg(value));
        } else if (key == QLatin1String("side")) {
            e.side = value == QLatin1String("b") ? Black : White;
        } else if (key == QLatin1String("count") || key == QLatin1String("mate") || key == QLatin1String("moves")) {
            e.count = value.toInt(&ok);
        } else if (key == QLatin1String("limit")) {
            e.limit = value.toInt(&ok);
        } else if (key == QLatin1String("depth")) {
            e.depth = qBound(1, value.toInt(), 8);
        } else if (key == QLatin1String("need")) {
            e.need = value.toInt(&ok);
        } else if (key == QLatin1String("order")) {
            e.inOrder = value == QLatin1String("seq");
        } else if (key == QLatin1String("piece")) {
            e.piece = value == QLatin1String("any") ? SchoolExercise::AnyPiece : parseSquare(value);
            ok = e.piece != NoSquare;
        } else if (key == QLatin1String("targets") || key == QLatin1String("squares") || key == QLatin1String("forbid")) {
            e.targets = parseSquares(value, &ok);
        } else if (key == QLatin1String("solution")) {
            e.solution = value.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        } else if (key == QLatin1String("alt")) {
            e.alternatives = value.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        } else if (key == QLatin1String("answer")) {
            e.answer = value.toInt(&ok) - 1;
        } else if (key == QLatin1String("option")) {
            int &idx = lang == QLatin1String("en") ? optionIndexEn : optionIndexDe;
            if (e.options.size() <= idx)
                e.options.resize(idx + 1);
            setText(&e.options[idx], lang.isEmpty() ? QStringLiteral("de") : lang, value);
            ++idx;
        } else if (key == QLatin1String("title") && setText(&e.title, lang, value)) {
        } else if (key == QLatin1String("task") && setText(&e.task, lang, value)) {
        } else if (key == QLatin1String("hint") && setText(&e.hint, lang, value)) {
        } else if (key == QLatin1String("card.title") && setText(&e.cardTitle, lang, value)) {
        } else if (key == QLatin1String("card") && setText(&e.card, lang, value)) {
        } else if (key == QLatin1String("done") && setText(&e.done, lang, value)) {
        } else if (key == QLatin1String("question") && setText(&e.question, lang, value)) {
        } else
            return fail(QStringLiteral("unknown key \"%1\"").arg(line.left(colon)));
        if (!ok)
            return fail(QStringLiteral("bad value \"%1\"").arg(value));
    }
    if (chapter->id.isEmpty())
        return fail(QStringLiteral("id missing"));
    for (const SchoolItem &i : chapter->items) {
        const QString fen = i.isLesson ? i.lesson.fen : i.exercise.fen;
        if (fen.isEmpty()) {
            *error = QStringLiteral("\"%1\": FEN missing").arg(i.title().text());
            return false;
        }
    }
    return true;
}

QVector<SchoolChapter> loadCourse(QStringList *errors)
{
    QStringList files;
    const QDir builtin(QStringLiteral(":/school"));
    for (const QString &f : builtin.entryList({ QStringLiteral("*.txt") }, QDir::Files, QDir::Name))
        files << builtin.filePath(f);
    const QDir extra(datafolders::trainingFolder() + QStringLiteral("/School"));
    for (const QString &f : extra.entryList({ QStringLiteral("*.txt") }, QDir::Files, QDir::Name))
        files << extra.filePath(f);

    QVector<SchoolChapter> chapters;
    for (const QString &path : files) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            if (errors)
                errors->append(path + QStringLiteral(": ") + f.errorString());
            continue;
        }
        SchoolChapter c;
        QString err;
        if (!parseChapter(QString::fromUtf8(f.readAll()), &c, &err)) {
            if (errors)
                errors->append(QFileInfo(path).fileName() + QStringLiteral(": ") + err);
            continue;
        }
        // a user file with the id of a built-in chapter replaces it
        bool replaced = false;
        for (SchoolChapter &old : chapters)
            if (old.id == c.id) {
                old = c;
                replaced = true;
            }
        if (!replaced)
            chapters.append(c);
    }
    std::stable_sort(chapters.begin(), chapters.end(), [](const SchoolChapter &a, const SchoolChapter &b) {
        return a.part != b.part ? a.part < b.part : a.order < b.order;
    });
    return chapters;
}

} // namespace school
