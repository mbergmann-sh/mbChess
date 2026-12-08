// SPDX-License-Identifier: GPL-3.0-or-later
#include "eventexport.h"

#include <QCoreApplication>
#include <QDate>
#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfWriter>
#include <QSaveFile>
#include <QTextDocument>

namespace events {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("events", text);
}

QString esc(const QString &s)
{
    return s.toHtmlEscaped();
}

QString tiebreakValue(const QString &key, double v)
{
    if (tiebreakIsRating(key))
        return v > 0 || key == QLatin1String("win") || key == QLatin1String("blk") ? QString::number(qRound(v)) : QString();
    if (key == QLatin1String("sb"))
        return QString::number(v, 'f', 2);
    return pointsText(v);
}

QString ratingText(int r)
{
    return r > 0 ? QString::number(r) : QString();
}

QString dateText(const QString &iso)
{
    const QDate d = QDate::fromString(iso, Qt::ISODate);
    return d.isValid() ? d.toString(QStringLiteral("dd.MM.yyyy")) : iso;
}

QString headerHtml(const Event &e)
{
    QString h = QStringLiteral("<h2>%1</h2><p>").arg(esc(e.name));
    QStringList facts;
    facts << typeName(e.type);
    if (!e.site.isEmpty())
        facts << esc(e.site);
    QString dates = dateText(e.created);
    if (!e.endDate.isEmpty() && e.endDate != e.created)
        dates += QStringLiteral(" – ") + dateText(e.endDate);
    facts << dates;
    facts << timeControlText(e);
    facts << statusText(e);
    h += facts.join(QStringLiteral(" · "));
    if (!e.arbiter.isEmpty())
        h += QStringLiteral("<br>") + tr("Arbiter: %1").arg(esc(e.arbiter));
    h += QStringLiteral("</p>");
    return h;
}

const char *tableStart = "<table border=\"1\" cellspacing=\"0\" cellpadding=\"3\" style=\"border-collapse:collapse\">";

QString th(const QString &s)
{
    return QStringLiteral("<th style=\"white-space:nowrap\">%1</th>").arg(esc(s));
}

QString td(const QString &s, bool center = false)
{
    // nowrap: QTextDocument would squeeze the columns otherwise
    return center ? QStringLiteral("<td align=\"center\" style=\"white-space:nowrap\">%1</td>").arg(esc(s))
                  : QStringLiteral("<td style=\"white-space:nowrap\">%1</td>").arg(esc(s));
}

QString lastFirst(const QString &name)
{
    const QString n = name.simplified();
    if (n.contains(QLatin1Char(',')))
        return n;
    const int space = int(n.lastIndexOf(QLatin1Char(' ')));
    if (space < 0)
        return n;
    return n.mid(space + 1) + QStringLiteral(", ") + n.left(space);
}

void put(QString &line, int column, const QString &text, int width, bool right)
{
    // column: 1-based, as in the TRF description
    QString t = text.left(width);
    t = right ? t.rightJustified(width, QLatin1Char(' ')) : t.leftJustified(width, QLatin1Char(' '));
    const int at = column - 1;
    if (line.size() < at + width)
        line = line.leftJustified(at + width, QLatin1Char(' '));
    line.replace(at, width, t);
}

QString trfDate(const QString &iso)
{
    const QDate d = QDate::fromString(iso, Qt::ISODate);
    return d.isValid() ? d.toString(QStringLiteral("yyyy/MM/dd")) : QString();
}

QString trfPoints(double p)
{
    return QString::number(p, 'f', 1);
}

} // namespace

QString htmlReport(const Event &e, int parts)
{
    const QVector<Standing> table = standings(e);
    QString h = QStringLiteral("<html><head><meta charset=\"utf-8\"><title>%1</title></head><body>").arg(esc(e.name));
    h += headerHtml(e);

    if (parts & ReportStandings) {
        h += QStringLiteral("<h3>%1</h3>").arg(esc(tr("Standings")));
        h += QLatin1String(tableStart);
        h += QStringLiteral("<tr>") + th(tr("Rank")) + th(tr("No.")) + th(tr("Title")) + th(tr("Name")) + th(tr("Club"))
            + th(ratingBaseName(e.ratingBase)) + th(tr("Points")) + th(tr("Games"));
        for (const QString &k : e.tiebreaks)
            h += th(tiebreakShort(k));
        h += QStringLiteral("</tr>");
        for (const Standing &s : table) {
            const Participant p = e.participant(s.id);
            h += QStringLiteral("<tr>") + td(QString::number(s.rank), true) + td(QString::number(s.startRank), true)
                + td(p.title, true) + td(s.name + (p.withdrawn() ? tr(" (withdrew)") : QString())) + td(p.club)
                + td(ratingText(ratingOf(e, s.id)), true) + td(pointsText(s.points), true)
                + td(QString::number(s.games), true);
            for (int k = 0; k < e.tiebreaks.size(); ++k)
                h += td(tiebreakValue(e.tiebreaks.at(k), s.tiebreaks.value(k)), true);
            h += QStringLiteral("</tr>");
        }
        h += QStringLiteral("</table>");
        QStringList legend;
        for (const QString &k : e.tiebreaks)
            legend << QStringLiteral("%1 = %2").arg(tiebreakShort(k), tiebreakName(k));
        if (!legend.isEmpty())
            h += QStringLiteral("<p><small>%1</small></p>").arg(esc(legend.join(QStringLiteral(", "))));
    }

    if (parts & ReportCrosstable) {
        if (e.type == Type::RoundRobin) {
            h += QStringLiteral("<h3>%1</h3>").arg(esc(tr("Crosstable")));
            h += QLatin1String(tableStart);
            h += QStringLiteral("<tr>") + th(tr("Rank")) + th(tr("Name"));
            for (int i = 0; i < table.size(); ++i)
                h += th(QString::number(i + 1));
            h += th(tr("Points")) + QStringLiteral("</tr>");
            for (int r = 0; r < table.size(); ++r) {
                const Standing &s = table.at(r);
                h += QStringLiteral("<tr>") + td(QString::number(s.rank), true)
                    + td(QStringLiteral("%1. %2").arg(r + 1).arg(s.name));
                for (int c = 0; c < table.size(); ++c)
                    h += td(crossCell(e, s.id, table.at(c).id), true);
                h += td(pointsText(s.points), true) + QStringLiteral("</tr>");
            }
            h += QStringLiteral("</table>");
        } else if (e.type == Type::Swiss) {
            h += QStringLiteral("<h3>%1</h3>").arg(esc(tr("Progress table")));
            h += QLatin1String(tableStart);
            h += QStringLiteral("<tr>") + th(tr("No.")) + th(tr("Name"));
            for (int r = 1; r <= e.pairedRounds; ++r)
                h += th(tr("Rd %1").arg(r));
            h += th(tr("Points")) + th(tr("Rank")) + QStringLiteral("</tr>");
            QHash<QString, const Standing *> byId;
            for (const Standing &s : table)
                byId.insert(s.id, &s);
            for (int i = 0; i < e.players.size(); ++i) {
                const QString &id = e.players.at(i);
                const Standing *s = byId.value(id);
                h += QStringLiteral("<tr>") + td(QString::number(i + 1), true) + td(e.playerName(id));
                for (int r = 1; r <= e.pairedRounds; ++r) {
                    QString cell = swissCell(e, id, r);
                    if (s && r - 1 < s->afterRound.size() && !cell.isEmpty())
                        cell += QStringLiteral(" (%1)").arg(pointsText(s->afterRound.at(r - 1)));
                    h += td(cell, true);
                }
                h += td(s ? pointsText(s->points) : QString(), true) + td(s ? QString::number(s->rank) : QString(), true)
                    + QStringLiteral("</tr>");
            }
            h += QStringLiteral("</table><p><small>%1</small></p>")
                     .arg(esc(tr("Cell: start number of the opponent, w = White, b = Black, result; F = bye, P = pause; "
                                 "points after the round in brackets.")));
        }
    }

    if (parts & ReportPairings) {
        const int last = qMax(e.pairedRounds, 0);
        for (int r = 1; r <= last; ++r) {
            // the rounds start on a new page after the tables
            h += QStringLiteral("<h3%1>%2</h3>")
                     .arg(r == 1 && (parts & (ReportStandings | ReportCrosstable)) ? QStringLiteral(" style=\"page-break-before: always\"")
                                                                                 : QString(),
                          esc(e.type == Type::Match ? tr("Game %1").arg(r) : tr("Round %1").arg(r)));
            h += QLatin1String(tableStart);
            h += QStringLiteral("<tr>") + th(tr("Board")) + th(tr("White")) + th(tr("Black")) + th(tr("Result"))
                + QStringLiteral("</tr>");
            for (const Pairing &p : e.pairings) {
                if (p.round != r)
                    continue;
                h += QStringLiteral("<tr>") + td(QString::number(p.board), true) + td(e.playerName(p.white))
                    + td(p.isBye() ? (p.absent ? tr("(pause)") : tr("(bye)")) : e.playerName(p.black))
                    + td(resultText(p), true) + QStringLiteral("</tr>");
            }
            h += QStringLiteral("</table>");
        }
    }

    if (parts & ReportParticipants) {
        h += QStringLiteral("<h3>%1</h3>").arg(esc(tr("Participants")));
        h += QLatin1String(tableStart);
        h += QStringLiteral("<tr>") + th(tr("No.")) + th(tr("Title")) + th(tr("Name")) + th(tr("Club")) + th(tr("Elo"))
            + th(tr("DWZ")) + th(tr("Country")) + th(tr("FIDE ID")) + QStringLiteral("</tr>");
        for (int i = 0; i < e.players.size(); ++i) {
            const Participant p = e.participant(e.players.at(i));
            h += QStringLiteral("<tr>") + td(QString::number(i + 1), true) + td(p.title, true) + td(p.name) + td(p.club)
                + td(ratingText(p.elo), true) + td(ratingText(p.dwz), true) + td(p.federation, true) + td(p.fideId, true)
                + QStringLiteral("</tr>");
        }
        h += QStringLiteral("</table>");
    }
    h += QStringLiteral("<p><small>%1</small></p></body></html>")
             .arg(esc(tr("Made with mbChess on %1").arg(QDate::currentDate().toString(QStringLiteral("dd.MM.yyyy")))));
    return h;
}

QString roundHtml(const Event &e, int round)
{
    const QVector<Standing> table = standings(e);
    QHash<QString, double> points;
    for (const Standing &s : table) {
        // points before this round
        points.insert(s.id, round >= 2 && round - 2 < s.afterRound.size() ? s.afterRound.at(round - 2) : 0.0);
    }
    QString h = QStringLiteral("<html><head><meta charset=\"utf-8\"></head><body>");
    h += headerHtml(e);
    h += QStringLiteral("<h2>%1</h2>").arg(esc(e.type == Type::Match ? tr("Game %1").arg(round) : tr("Round %1").arg(round)));
    h += QLatin1String(tableStart);
    h += QStringLiteral("<tr>") + th(tr("Board")) + th(tr("No.")) + th(tr("White")) + th(tr("Pts.")) + th(QStringLiteral("–"))
        + th(tr("No.")) + th(tr("Black")) + th(tr("Pts.")) + th(tr("Result")) + QStringLiteral("</tr>");
    for (const Pairing &p : e.pairings) {
        if (p.round != round)
            continue;
        const Participant w = e.participant(p.white);
        QString wn = w.name;
        if (!w.title.isEmpty())
            wn = w.title + QLatin1Char(' ') + wn;
        if (p.isBye()) {
            h += QStringLiteral("<tr>") + td(QString::number(p.board), true) + td(QString::number(e.indexOf(p.white) + 1), true)
                + td(wn) + td(pointsText(points.value(p.white)), true) + td(QString()) + td(QString())
                + td(p.absent ? tr("(pause)") : tr("(bye)")) + td(QString()) + td(resultText(p), true) + QStringLiteral("</tr>");
            continue;
        }
        const Participant b = e.participant(p.black);
        QString bn = b.name;
        if (!b.title.isEmpty())
            bn = b.title + QLatin1Char(' ') + bn;
        h += QStringLiteral("<tr>") + td(QString::number(p.board), true) + td(QString::number(e.indexOf(p.white) + 1), true)
            + td(wn) + td(pointsText(points.value(p.white)), true) + td(QStringLiteral("–"), true)
            + td(QString::number(e.indexOf(p.black) + 1), true) + td(bn) + td(pointsText(points.value(p.black)), true)
            + td(p.played() ? resultText(p) : QStringLiteral("     "), true) + QStringLiteral("</tr>");
    }
    h += QStringLiteral("</table></body></html>");
    return h;
}

bool writePdf(const QString &html, const QString &file, bool landscape)
{
    QPdfWriter writer(file);
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageOrientation(landscape ? QPageLayout::Landscape : QPageLayout::Portrait);
    writer.setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);
    writer.setResolution(300);
    writer.setCreator(QStringLiteral("mbChess"));
    QTextDocument doc;
    QFont f = doc.defaultFont();
    f.setPointSizeF(9.5);
    doc.setDefaultFont(f);
    doc.setHtml(html);
    doc.print(&writer);
    return QFile::exists(file);
}

bool writeText(const QString &text, const QString &file, bool bom)
{
    QSaveFile f(file);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    QByteArray data = text.toUtf8();
    if (bom)
        data.prepend("\xEF\xBB\xBF");
    f.write(data);
    return f.commit();
}

QString standingsCsv(const Event &e)
{
    auto field = [](QString s) {
        if (s.contains(QLatin1Char(';')) || s.contains(QLatin1Char('"')) || s.contains(QLatin1Char('\n')))
            s = QLatin1Char('"') + s.replace(QLatin1Char('"'), QStringLiteral("\"\"")) + QLatin1Char('"');
        return s;
    };
    const QVector<Standing> table = standings(e);
    QStringList head{ tr("Rank"), tr("No."), tr("Title"), tr("Name"), tr("Club"), tr("Elo"), tr("DWZ"), tr("Points"),
                      tr("Games"), tr("Wins"), tr("Draws"), tr("Losses") };
    for (const QString &k : e.tiebreaks)
        head << tiebreakName(k);
    QStringList lines{ head.join(QLatin1Char(';')) };
    for (const Standing &s : table) {
        const Participant p = e.participant(s.id);
        QStringList l{ QString::number(s.rank), QString::number(s.startRank), field(p.title), field(s.name), field(p.club),
                       ratingText(p.elo), ratingText(p.dwz), QString::number(s.points, 'f', 1).replace(QLatin1Char('.'), QLatin1Char(',')),
                       QString::number(s.games), QString::number(s.wins), QString::number(s.draws),
                       QString::number(s.losses) };
        for (int k = 0; k < e.tiebreaks.size(); ++k) {
            const double v = s.tiebreaks.value(k);
            l << (tiebreakIsRating(e.tiebreaks.at(k)) ? QString::number(qRound(v))
                                                      : QString::number(v, 'f', 2).replace(QLatin1Char('.'), QLatin1Char(',')));
        }
        lines << l.join(QLatin1Char(';'));
    }
    return lines.join(QStringLiteral("\r\n")) + QStringLiteral("\r\n");
}

QString trf(const Event &e)
{
    const QVector<Standing> table = standings(e);
    QHash<QString, const Standing *> byId;
    for (const Standing &s : table)
        byId.insert(s.id, &s);
    QStringList lines;
    lines << QStringLiteral("012 ") + e.name;
    if (!e.site.isEmpty())
        lines << QStringLiteral("022 ") + e.site;
    lines << QStringLiteral("042 ") + trfDate(e.created);
    if (!e.endDate.isEmpty())
        lines << QStringLiteral("052 ") + trfDate(e.endDate);
    int ratedPlayers = 0;
    for (const QString &id : e.players)
        if (e.participant(id).elo > 0)
            ++ratedPlayers;
    lines << QStringLiteral("062 %1").arg(e.players.size());
    lines << QStringLiteral("072 %1").arg(ratedPlayers);
    lines << QStringLiteral("082 0");
    lines << QStringLiteral("092 ")
            + (e.type == Type::Swiss ? QStringLiteral("Swiss System")
                                     : e.doubleRound ? QStringLiteral("Double Round Robin") : QStringLiteral("Round Robin"));
    if (!e.arbiter.isEmpty())
        lines << QStringLiteral("102 ") + e.arbiter;
    if (e.baseMs > 0)
        lines << QStringLiteral("122 %1'+%2\"").arg(e.baseMs / 60000).arg(e.incrementMs / 1000);
    for (int i = 0; i < e.players.size(); ++i) {
        const QString &id = e.players.at(i);
        const Participant p = e.participant(id);
        const Standing *s = byId.value(id);
        QString line;
        put(line, 1, QStringLiteral("001"), 3, false);
        put(line, 5, QString::number(i + 1), 4, true);
        // FIDE titles as in TRF: g, i, wg, f, wi, c, wf, wc
        QString title = p.title.toLower();
        if (title.endsWith(QLatin1Char('m')))
            title.chop(1);
        put(line, 11, title, 3, true);
        put(line, 15, lastFirst(p.name), 33, false);
        put(line, 49, p.elo > 0 ? QString::number(p.elo) : QString(), 4, true);
        put(line, 54, p.federation.toUpper(), 3, false);
        put(line, 58, p.fideId, 11, true);
        put(line, 70, p.birthYear.isEmpty() ? QString() : p.birthYear + QStringLiteral("/00/00"), 10, false);
        put(line, 81, s ? trfPoints(s->points) : QStringLiteral("0.0"), 4, true);
        put(line, 86, s ? QString::number(s->rank) : QString(), 4, true);
        for (int r = 1; r <= e.pairedRounds; ++r) {
            const int col = 92 + (r - 1) * 10;
            QString opp = QStringLiteral("0000"), colour = QStringLiteral("-"), result = QStringLiteral(" ");
            bool found = false;
            for (const Pairing &pr : e.pairings) {
                if (pr.round != r || (pr.white != id && pr.black != id))
                    continue;
                found = true;
                if (pr.isBye()) {
                    if (pr.played()) {
                        if (pr.absent)
                            result = pr.whiteScore > 0.75 ? QStringLiteral("F") : pr.whiteScore > 0.25 ? QStringLiteral("H")
                                                                                                      : QStringLiteral("Z");
                        else
                            result = QStringLiteral("U");
                    }
                    break;
                }
                const bool white = pr.white == id;
                opp = QString::number(e.indexOf(white ? pr.black : pr.white) + 1).rightJustified(4, QLatin1Char(' '));
                colour = white ? QStringLiteral("w") : QStringLiteral("b");
                if (pr.played()) {
                    const double sc = white ? pr.whiteScore : pr.blackScore();
                    if (pr.isForfeit())
                        result = sc > 0.75 ? QStringLiteral("+") : QStringLiteral("-");
                    else
                        result = sc > 0.75 ? QStringLiteral("1") : sc > 0.25 ? QStringLiteral("=") : QStringLiteral("0");
                }
                break;
            }
            if (!found)
                result = QStringLiteral("Z"); // not paired (withdrew)
            put(line, col, opp, 4, true);
            put(line, col + 5, colour, 1, false);
            put(line, col + 7, result, 1, false);
        }
        lines << line;
    }
    return lines.join(QStringLiteral("\r\n")) + QStringLiteral("\r\n");
}

QVector<Participant> parseParticipantsCsv(const QString &text)
{
    QVector<Participant> list;
    QStringList lines = text.split(QRegularExpression(QStringLiteral("\r\n|\n|\r")), Qt::SkipEmptyParts);
    if (lines.isEmpty())
        return list;
    if (lines.first().startsWith(QChar(0xfeff)))
        lines.first().remove(0, 1);
    const QString first = lines.first();
    const QChar sep = first.count(QLatin1Char(';')) > 0         ? QLatin1Char(';')
        : first.count(QLatin1Char('\t')) > 0                     ? QLatin1Char('\t')
                                                                 : QLatin1Char(',');
    auto splitLine = [sep](const QString &line) {
        QStringList out;
        QString cur;
        bool quoted = false;
        for (int i = 0; i < line.size(); ++i) {
            const QChar c = line.at(i);
            if (quoted) {
                if (c == QLatin1Char('"')) {
                    if (i + 1 < line.size() && line.at(i + 1) == QLatin1Char('"')) {
                        cur += c;
                        ++i;
                    } else {
                        quoted = false;
                    }
                } else {
                    cur += c;
                }
            } else if (c == QLatin1Char('"')) {
                quoted = true;
            } else if (c == sep) {
                out << cur.trimmed();
                cur.clear();
            } else {
                cur += c;
            }
        }
        out << cur.trimmed();
        return out;
    };
    // columns
    enum Col { Name, First, Last, Club, Elo, Dwz, Title, Fide, Fed, Born, Count };
    QVector<int> col(Count, -1);
    const QStringList head = splitLine(first);
    bool header = false;
    for (int i = 0; i < head.size(); ++i) {
        const QString h = head.at(i).toLower().remove(QLatin1Char(' ')).remove(QLatin1Char('-')).remove(QLatin1Char('_'));
        auto set = [&](Col c) {
            if (col[c] < 0) {
                col[c] = i;
                header = true;
            }
        };
        if (h == QLatin1String("name") || h == QLatin1String("spieler") || h == QLatin1String("player")
            || h == QLatin1String("teilnehmer"))
            set(Name);
        else if (h == QLatin1String("vorname") || h == QLatin1String("firstname") || h == QLatin1String("first"))
            set(First);
        else if (h == QLatin1String("nachname") || h == QLatin1String("lastname") || h == QLatin1String("surname")
                 || h == QLatin1String("last") || h == QLatin1String("familienname"))
            set(Last);
        else if (h == QLatin1String("verein") || h == QLatin1String("club") || h == QLatin1String("team")
                 || h == QLatin1String("mannschaft"))
            set(Club);
        else if (h == QLatin1String("elo") || h == QLatin1String("fideelo") || h == QLatin1String("rating")
                 || h == QLatin1String("rtg"))
            set(Elo);
        else if (h == QLatin1String("dwz"))
            set(Dwz);
        else if (h == QLatin1String("titel") || h == QLatin1String("title") || h == QLatin1String("tit"))
            set(Title);
        else if (h == QLatin1String("fideid") || h == QLatin1String("fide") || h == QLatin1String("fidenr")
                 || h == QLatin1String("fidenummer") || h == QLatin1String("id"))
            set(Fide);
        else if (h == QLatin1String("land") || h == QLatin1String("country") || h == QLatin1String("fed")
                 || h == QLatin1String("federation") || h == QLatin1String("nation"))
            set(Fed);
        else if (h == QLatin1String("geburtsjahr") || h == QLatin1String("born") || h == QLatin1String("jahrgang")
                 || h == QLatin1String("birthyear") || h == QLatin1String("geb"))
            set(Born);
    }
    if (!header) {
        col[Name] = 0;
        col[Club] = 1;
        col[Elo] = 2;
        col[Dwz] = 3;
        col[Title] = 4;
    } else {
        lines.removeFirst();
    }
    auto value = [&](const QStringList &f, Col c) { return col.at(c) >= 0 ? f.value(col.at(c)).trimmed() : QString(); };
    auto number = [](const QString &s) {
        bool ok = false;
        const int v = QString(s).remove(QLatin1Char('.')).toInt(&ok);
        return ok && v > 0 && v < 4000 ? v : 0;
    };
    for (const QString &line : std::as_const(lines)) {
        const QStringList f = splitLine(line);
        Participant p;
        QString name = value(f, Name);
        const QString firstName = value(f, First), lastName = value(f, Last);
        if (name.isEmpty())
            name = (firstName + QLatin1Char(' ') + lastName).simplified();
        else if (name.contains(QLatin1Char(','))) // "Last, First"
            name = (name.section(QLatin1Char(','), 1).trimmed() + QLatin1Char(' ') + name.section(QLatin1Char(','), 0, 0).trimmed())
                       .simplified();
        if (name.isEmpty())
            continue;
        p.name = name;
        p.club = value(f, Club);
        p.elo = number(value(f, Elo));
        p.dwz = number(value(f, Dwz));
        p.title = value(f, Title).toUpper().left(3);
        p.fideId = value(f, Fide);
        p.federation = value(f, Fed).toUpper().left(3);
        p.birthYear = value(f, Born).left(4);
        list << p;
    }
    return list;
}

} // namespace events
