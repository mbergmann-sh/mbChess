// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - the comments the game analysis writes into a game. They begin with an
// invisible PGN command "[%mbc kind]" (kind: inaccuracy, mistake, blunder, good,
// summary) and run to the end of the comment, after any comment of the user's own:
//   {Starker Angriff. [%mbc blunder] Grober Fehler: Schwarz verliert die Dame: ...}
// The command survives saving and loading the PGN file (comments lose their line breaks
// there), shows which part to colour in the move list and which part a new analysis
// replaces. Other programs skip unknown [%...] commands.
#pragma once

#include <QRegularExpression>
#include <QString>
#include <QStringList>

namespace analysiscomment {

enum class Kind { None, Inaccuracy, Mistake, Blunder, Good, Summary };

inline QString kindName(Kind k)
{
    switch (k) {
    case Kind::Inaccuracy: return QStringLiteral("inaccuracy");
    case Kind::Mistake: return QStringLiteral("mistake");
    case Kind::Blunder: return QStringLiteral("blunder");
    case Kind::Good: return QStringLiteral("good");
    case Kind::Summary: return QStringLiteral("summary");
    case Kind::None: break;
    }
    return QString();
}

inline Kind kindFromName(const QString &name)
{
    for (Kind k : { Kind::Inaccuracy, Kind::Mistake, Kind::Blunder, Kind::Good, Kind::Summary })
        if (name.compare(kindName(k), Qt::CaseInsensitive) == 0)
            return k;
    return Kind::None;
}

// "[%mbc blunder] text"
inline QString make(Kind kind, const QString &text)
{
    return QStringLiteral("[%mbc %1] %2").arg(kindName(kind), text);
}

struct Parts
{
    QString user;        // the comment before the analysis (may contain other commands)
    QString analysis;    // the analysis part, from "[%mbc" on, commands included
    Kind kind = Kind::None;
};

inline Parts split(const QString &comment)
{
    Parts p;
    static const QRegularExpression rx(QStringLiteral("\\[%mbc\\s+(\\w+)\\s*\\]"));
    const QRegularExpressionMatch m = rx.match(comment);
    if (!m.hasMatch()) {
        p.user = comment;
        return p;
    }
    p.user = comment.left(m.capturedStart()).trimmed();
    p.analysis = comment.mid(m.capturedStart()).trimmed();
    p.kind = kindFromName(m.captured(1));
    return p;
}

// Remarks of the game analysis before 1.0.0-beta4 (plain text lines, no command).
inline bool isLegacyLine(const QString &line)
{
    static const QRegularExpression re(QStringLiteral("^(Besser war|Better was|Gewinn verschenkt|"
                                                      "Win thrown away|Partie verloren|Game thrown away) "));
    return re.match(line).hasMatch();
}

// The comment without anything the game analysis wrote.
inline QString withoutAnalysis(const QString &comment)
{
    QStringList keep;
    for (const QString &line : split(comment).user.split(QLatin1Char('\n'))) {
        QString l = line.trimmed();
        if (isLegacyLine(l))
            continue;
        // a saved file joins the lines: an old remark then follows the user's text
        static const QRegularExpression tail(QStringLiteral("\\s(Besser war|Better was|Gewinn verschenkt|"
                                                            "Win thrown away|Partie verloren|Game thrown away) .*$"));
        l.remove(tail);
        if (!l.isEmpty())
            keep << l;
    }
    return keep.join(QLatin1Char('\n'));
}

inline QString append(const QString &comment, const QString &analysis)
{
    if (analysis.isEmpty())
        return comment;
    return comment.isEmpty() ? analysis : comment + QLatin1Char(' ') + analysis;
}

} // namespace analysiscomment
