// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - names the tactical motif of a move with the terms of the chess school
// (fork, double attack, pin, skewer, discovered check, double check, discovered attack,
// smothered mate, back rank mate). Used by the tutor to explain why a move is bad or
// what the better move would have done.
#pragma once

#include <chesscore/move.h>
#include <chesscore/position.h>

#include <QString>
#include <QStringList>

namespace tactics {

enum class Motif { None, Fork, DoubleAttack, Pin, Skewer, DiscoveredCheck, DoubleCheck, DiscoveredAttack,
                   SmotheredMate, BackRankMate };

struct Finding
{
    Motif motif = Motif::None;
    QString text;                 // one sentence (rich text), empty for None
};

// The motif of move m (legal in pos), for the side that plays it.
Finding analyse(const mbc::Position &pos, mbc::Move m);
// The motif of a line (UCI moves from pos): the first move, or the mate at its end.
Finding analyseLine(const mbc::Position &pos, const QStringList &uci, int maxPlies = 6);
// The technical term alone ("fork", "Gabel", ...)
QString name(Motif m);

} // namespace tactics
