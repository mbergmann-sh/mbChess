// SPDX-License-Identifier: GPL-3.0-or-later
#include "session.h"

#include <chesscore/notation.h>

#include <QCoreApplication>

namespace mbc::net {

QString Offer::text() const
{
    QString t = player;
    if (rating > 0)
        t += QStringLiteral(" (%1)").arg(rating);
    t += QStringLiteral("  %1+%2").arg(baseMs / 60000).arg(incrementMs / 1000);
    if (!kind.isEmpty())
        t += QLatin1Char(' ') + kind;
    t += rated ? QCoreApplication::translate("mbc::net::Session", " rated")
               : QCoreApplication::translate("mbc::net::Session", " unrated");
    if (color == QLatin1String("white"))
        t += QCoreApplication::translate("mbc::net::Session", ", plays White");
    else if (color == QLatin1String("black"))
        t += QCoreApplication::translate("mbc::net::Session", ", plays Black");
    return t;
}

Session::Session(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<GameStart>();
}

void Session::setState(State s)
{
    if (s == m_state)
        return;
    m_state = s;
    emit stateChanged(s);
}

void Session::beginGame(const GameStart &g)
{
    m_game = g;
    m_moves = g.moves;
    setState(State::Playing);
    emit gameStarted(g);
}

void Session::setMoves(const QStringList &moves)
{
    if (moves == m_moves)
        return;
    m_moves = moves;
    emit movesChanged(moves);
}

void Session::finishGame(Result result, const QString &reason)
{
    if (m_state != State::Playing)
        return;
    setState(State::Online);
    emit gameEnded(result, reason);
}

void Session::setOffers(const QVector<Offer> &offers)
{
    m_offers = offers;
    emit offersChanged();
}

Move parseUciLenient(const Position &pos, const QString &uci)
{
    Move m = parseUci(pos, uci);
    if (!m.isNull() || uci.size() < 4)
        return m;
    // king takes own rook: e1h1 -> e1g1, e1a1 -> e1c1
    static const struct { const char *from, *to; } castles[] = {
        { "e1h1", "e1g1" }, { "e1a1", "e1c1" }, { "e8h8", "e8g8" }, { "e8a8", "e8c8" } };
    for (const auto &c : castles)
        if (uci.left(4) == QLatin1String(c.from))
            return parseUci(pos, QLatin1String(c.to));
    return m;
}

Move moveBetween(const Position &before, const Position &after)
{
    for (const Move &m : before.legalMoves()) {
        const Position p = before.after(m);
        bool same = true;
        for (int sq = 0; sq < 64 && same; ++sq)
            same = p.pieceAt(sq) == after.pieceAt(sq);
        if (same)
            return m;
    }
    return Move();
}

} // namespace mbc::net
