// SPDX-License-Identifier: GPL-3.0-or-later
#include "notationexplain.h"

#include "notationwidget.h"

#include <chesscore/notation.h>
#include <pgn/pgn.h>

#include <QMap>
#include <QRegularExpression>
#include <QStringList>

using namespace mbc;

namespace notationexplain {

namespace {

QString pick(const QString &language, const QString &de, const QString &en)
{
    return language == QLatin1String("de") ? de : en;
}

// "der Läufer" / "the bishop" (nominative), with or without article
QString pieceName(PieceType t, const QString &lang, bool article = false)
{
    static const char *const de[] = { "Bauer", "Springer", "Läufer", "Turm", "Dame", "König" };
    static const char *const deArt[] = { "der Bauer", "der Springer", "der Läufer", "der Turm", "die Dame", "der König" };
    static const char *const en[] = { "pawn", "knight", "bishop", "rook", "queen", "king" };
    if (t < Pawn || t > King)
        return QString();
    if (lang == QLatin1String("de"))
        return QString::fromUtf8(article ? deArt[t] : de[t]);
    return article ? QStringLiteral("the ") + QLatin1String(en[t]) : QLatin1String(en[t]);
}

// "ein Läufer" / "a bishop"
QString aPiece(PieceType t, const QString &lang)
{
    if (lang == QLatin1String("de"))
        return (t == Queen ? QStringLiteral("eine ") : QStringLiteral("ein ")) + pieceName(t, lang);
    return QStringLiteral("a ") + pieceName(t, lang);
}

// accusative for German: "den Läufer", "die Dame"
QString thePieceAcc(PieceType t, const QString &lang)
{
    if (lang != QLatin1String("de"))
        return pieceName(t, lang, true);
    return (t == Queen ? QStringLiteral("die ") : QStringLiteral("den ")) + pieceName(t, lang)
           + (t == Pawn ? QStringLiteral("n") : QString());
}

QString colorName(Color c, const QString &lang)
{
    return c == White ? pick(lang, QStringLiteral("Weiß"), QStringLiteral("White"))
                      : pick(lang, QStringLiteral("Schwarz"), QStringLiteral("Black"));
}

QString item(const QString &sign, const QString &text)
{
    return QStringLiteral("<li><b>%1</b> &ndash; %2</li>").arg(sign.toHtmlEscaped(), text);
}

QString moveNumber(const Position &before)
{
    return before.sideToMove() == White ? QStringLiteral("%1.").arg(before.fullmoveNumber())
                                        : QStringLiteral("%1...").arg(before.fullmoveNumber());
}

QString pawns(double value, const QString &lang)
{
    // "0,7" in German, "0.7" in English
    QString s = QString::number(qAbs(value), 'f', qAbs(value) < 10 ? 1 : 0);
    if (lang == QLatin1String("de"))
        s.replace(QLatin1Char('.'), QLatin1Char(','));
    return s;
}

} // namespace

QString localizedComment(const QString &comment, const QString &language)
{
    static const QRegularExpression marker(QStringLiteral("\\[%([a-z]{2})\\]"));
    if (!comment.contains(QLatin1String("[%")))
        return comment;
    QMap<QString, QString> parts;
    QString first;
    QRegularExpressionMatchIterator it = marker.globalMatch(comment);
    QRegularExpressionMatch prev;
    int headEnd = -1;
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        if (headEnd < 0)
            headEnd = m.capturedStart();
        if (prev.hasMatch()) {
            const QString text = comment.mid(prev.capturedEnd(), m.capturedStart() - prev.capturedEnd()).trimmed();
            parts.insert(prev.captured(1), text);
            if (first.isEmpty())
                first = text;
        }
        prev = m;
    }
    if (!prev.hasMatch())
        return comment;
    const QString last = comment.mid(prev.capturedEnd()).trimmed();
    parts.insert(prev.captured(1), last);
    if (first.isEmpty())
        first = last;
    const QString head = comment.left(headEnd).trimmed();
    const QString text = parts.value(language, parts.value(QStringLiteral("en"), first));
    return head.isEmpty() ? text : head + QLatin1Char(' ') + text;
}

void localizeComments(Game *game, const QString &language)
{
    QVector<Game::NodeId> todo { Game::RootNode };
    while (!todo.isEmpty()) {
        const Game::NodeId id = todo.takeLast();
        const QString c = game->comment(id);
        if (!c.isEmpty())
            game->setComment(id, localizedComment(c, language));
        todo += game->children(id);
    }
}

namespace {
void writeLine(const Game &game, Game::NodeId first, QVector<Game::NodeId> *out)
{
    Game::NodeId cur = first;
    while (cur >= 0) {
        out->append(cur);
        const Game::NodeId parent = game.parent(cur);
        const QVector<Game::NodeId> &siblings = game.children(parent);
        if (!siblings.isEmpty() && siblings.first() == cur)
            for (int i = 1; i < siblings.size(); ++i)
                writeLine(game, siblings.at(i), out);
        const QVector<Game::NodeId> &kids = game.children(cur);
        cur = kids.isEmpty() ? -1 : kids.first();
    }
}
} // namespace

QVector<Game::NodeId> readingOrder(const Game &game)
{
    QVector<Game::NodeId> out;
    const QVector<Game::NodeId> &kids = game.children(Game::RootNode);
    if (!kids.isEmpty())
        writeLine(game, kids.first(), &out);
    return out;
}

bool startsVariation(const Game &game, Game::NodeId id)
{
    if (id == Game::RootNode || !game.isValidNode(id))
        return false;
    return game.children(game.parent(id)).first() != id;
}

int variationsEndingAfter(const Game &game, Game::NodeId id)
{
    if (!game.isValidNode(id) || id == Game::RootNode || !game.children(id).isEmpty())
        return 0;
    if (game.children(game.parent(id)).size() > 1 && !startsVariation(game, id))
        return 0;             // its own variations follow before any bracket closes
    int n = 0;
    Game::NodeId cur = id;   // the last move of a line
    for (;;) {
        while (cur != Game::RootNode && !startsVariation(game, cur))
            cur = game.parent(cur);
        if (cur == Game::RootNode)
            break;            // the main line has no bracket
        ++n;
        const QVector<Game::NodeId> &sib = game.children(game.parent(cur));
        if (sib.last() != cur)
            break;            // another variation follows
        const Game::NodeId main = sib.first();
        if (!game.children(main).isEmpty())
            break;            // the outer line goes on after the bracket
        cur = main;           // the outer line ends here as well
    }
    return n;
}

QString figurineSan(const QString &san)
{
    static const QString letters = QStringLiteral("KQRBN");
    static const QString figures = QStringLiteral("♔♕♖♗♘");
    QString out = san;
    for (int i = 0; i < out.size(); ++i) {
        const int idx = letters.indexOf(out.at(i));
        if (idx >= 0)
            out[i] = figures.at(idx);
    }
    return out;
}

QString writtenMove(const Position &before, const QString &san, const QVector<int> &nags, const QString &letters,
                    bool withNumber)
{
    QString s = letters.isEmpty() ? figurineSan(san) : localizeSan(san, letters);
    for (int nag : nags)
        if (nag >= 1 && nag <= 7)
            s += NotationWidget::nagSymbol(nag);
    if (withNumber)
        s.prepend(moveNumber(before));
    return s;
}

QString writtenMove(const Game &game, Game::NodeId id, const QString &letters)
{
    if (!game.isValidNode(id) || id == Game::RootNode)
        return QString();
    return writtenMove(game.nodePosition(game.parent(id)), game.nodeSan(id), game.nags(id), letters);
}

QString nagMeaning(int nag, const QString &l)
{
    switch (nag) {
    case 1: return pick(l, QStringLiteral("ein guter Zug"), QStringLiteral("a good move"));
    case 2: return pick(l, QStringLiteral("ein Fehler"), QStringLiteral("a mistake"));
    case 3: return pick(l, QStringLiteral("ein glänzender Zug"), QStringLiteral("a brilliant move"));
    case 4: return pick(l, QStringLiteral("ein grober Fehler, ein Patzer"), QStringLiteral("a blunder"));
    case 5: return pick(l, QStringLiteral("ein interessanter Zug, einen Versuch wert"),
                        QStringLiteral("an interesting move, worth a try"));
    case 6: return pick(l, QStringLiteral("ein zweifelhafter Zug, eine Ungenauigkeit"),
                        QStringLiteral("a dubious move, an inaccuracy"));
    case 7: return pick(l, QStringLiteral("der einzige gute Zug"), QStringLiteral("the only good move"));
    case 10: return pick(l, QStringLiteral("die Stellung ist ausgeglichen"), QStringLiteral("the position is equal"));
    case 13: return pick(l, QStringLiteral("die Stellung ist unklar"), QStringLiteral("the position is unclear"));
    case 14: return pick(l, QStringLiteral("Weiß steht etwas besser"), QStringLiteral("White is slightly better"));
    case 15: return pick(l, QStringLiteral("Schwarz steht etwas besser"), QStringLiteral("Black is slightly better"));
    case 16: return pick(l, QStringLiteral("Weiß steht deutlich besser"), QStringLiteral("White is clearly better"));
    case 17: return pick(l, QStringLiteral("Schwarz steht deutlich besser"), QStringLiteral("Black is clearly better"));
    case 18: return pick(l, QStringLiteral("Weiß gewinnt"), QStringLiteral("White is winning"));
    case 19: return pick(l, QStringLiteral("Schwarz gewinnt"), QStringLiteral("Black is winning"));
    default: break;
    }
    return QString();
}

QString evaluationMeaning(const Evaluation &e, const QString &l)
{
    if (!e.valid)
        return QString();
    if (e.mate) {
        const int n = qAbs(e.value);
        const QString side = colorName(e.value > 0 ? White : Black, l);
        if (n == 0)
            return pick(l, QStringLiteral("die Stellung ist matt"), QStringLiteral("the position is mate"));
        return pick(l, QStringLiteral("%1 setzt in %2 matt (die Engine hat das Matt schon gefunden)")
                           .arg(side, n == 1 ? QStringLiteral("einem Zug") : QStringLiteral("%1 Zügen").arg(n)),
                    QStringLiteral("%1 mates in %2 (the engine has already found the mate)")
                        .arg(side, n == 1 ? QStringLiteral("one move") : QStringLiteral("%1 moves").arg(n)));
    }
    const int cp = e.value;
    const QString side = colorName(cp > 0 ? White : Black, l);
    const QString amount = pawns(cp / 100.0, l);
    const int a = qAbs(cp);
    QString verdict;
    if (a <= 30)
        verdict = pick(l, QStringLiteral("die Stellung ist ungefähr ausgeglichen (=)"),
                       QStringLiteral("the position is about equal (=)"));
    else if (a <= 70)
        verdict = pick(l, QStringLiteral("%1 steht etwas besser (%2)"), QStringLiteral("%1 is slightly better (%2)"))
                      .arg(side, cp > 0 ? QStringLiteral("⩲") : QStringLiteral("⩱"));
    else if (a <= 200)
        verdict = pick(l, QStringLiteral("%1 steht deutlich besser (%2)"), QStringLiteral("%1 is clearly better (%2)"))
                      .arg(side, cp > 0 ? QStringLiteral("±") : QStringLiteral("∓"));
    else
        verdict = pick(l, QStringLiteral("%1 steht auf Gewinn (%2)"), QStringLiteral("%1 is winning (%2)"))
                      .arg(side, cp > 0 ? QStringLiteral("+−") : QStringLiteral("−+"));
    if (a <= 30)
        return verdict;
    return pick(l, QStringLiteral("%1, so viel wert wie etwa %2 Bauern mehr"),
                QStringLiteral("%1, worth about %2 pawns more"))
        .arg(verdict, amount);
}

QString explainSan(const Position &before, const QString &san, const QString &letters, const QString &l,
                   bool withNumber)
{
    const Move m = parseSan(before, san);
    QStringList items;
    const Color side = before.sideToMove();
    if (withNumber) {
        const int n = before.fullmoveNumber();
        if (side == White)
            items << item(QStringLiteral("%1.").arg(n), pick(l, QStringLiteral("die Zugnummer: der %1. Zug, Weiß zieht."),
                                                             QStringLiteral("the move number: move %1, White moves."))
                                                            .arg(n));
        else
            items << item(QStringLiteral("%1...").arg(n),
                          pick(l, QStringLiteral("der %1. Zug von <b>Schwarz</b>. Steht ein schwarzer Zug allein, bekommt er drei Punkte; in einer Zeile wie „1.e4 e5“ steht er einfach hinter dem weißen Zug."),
                               QStringLiteral("<b>Black's</b> move %1. A black move standing on its own gets three dots; in a line like \"1.e4 e5\" it simply follows White's move."))
                              .arg(n));
    }
    if (m.isNull())
        return QStringLiteral("<ul>%1</ul>").arg(items.join(QString()));

    QString core = san;
    QString suffix;
    while (!core.isEmpty() && (core.endsWith(QLatin1Char('+')) || core.endsWith(QLatin1Char('#')))) {
        suffix.prepend(core.right(1));
        core.chop(1);
    }
    const Piece moving = before.pieceAt(m.from());
    const PieceType type = typeOf(moving);

    if (m.isCastling()) {
        const bool kingSide = m.flag() == Move::CastleKingSide;
        items << item(kingSide ? QStringLiteral("O-O") : QStringLiteral("O-O-O"),
                      kingSide ? pick(l, QStringLiteral("die <b>kurze Rochade</b> (zwei O, am Königsflügel): der König zieht zwei Felder nach rechts, der Turm springt über ihn. Oft auch 0-0 geschrieben."),
                                      QStringLiteral("<b>short castling</b> (two O's, on the kingside): the king moves two squares to the right, the rook jumps over it. Often written 0-0, too."))
                               : pick(l, QStringLiteral("die <b>lange Rochade</b> (drei O, am Damenflügel): der König zieht zwei Felder nach links, der Turm springt über ihn. Oft auch 0-0-0 geschrieben."),
                                      QStringLiteral("<b>long castling</b> (three O's, on the queenside): the king moves two squares to the left, the rook jumps over it. Often written 0-0-0, too.")));
    } else {
        const QString target = squareName(m.to());
        int pos = 0;
        if (type == Pawn) {
            items << item(pick(l, QStringLiteral("(kein Buchstabe)"), QStringLiteral("(no letter)")),
                          pick(l, QStringLiteral("es zieht ein <b>Bauer</b>."), QStringLiteral("a <b>pawn</b> moves.")));
        } else {
            const QString letter = letters.size() == 5 ? localizeSan(core.left(1), letters) : figurineSan(core.left(1));
            items << item(letter, pick(l, QStringLiteral("es zieht %1."), QStringLiteral("%1 moves.")).arg(QStringLiteral("<b>%1</b>").arg(aPiece(type, l))));
            pos = 1;
        }
        // between the letter and the target: the file/rank of the piece, then "x"
        const int targetAt = core.indexOf(target, pos);
        QString between = targetAt > pos ? core.mid(pos, targetAt - pos) : QString();
        const bool capture = between.endsWith(QLatin1Char('x'));
        if (capture)
            between.chop(1);
        if (!between.isEmpty() && type != Pawn) {
            QString which;
            if (between.size() == 2)
                which = pick(l, QStringLiteral("der vom Feld %1"), QStringLiteral("the one on %1")).arg(between);
            else if (between.at(0).isDigit())
                which = pick(l, QStringLiteral("der von der %1. Reihe"), QStringLiteral("the one on rank %1")).arg(between);
            else
                which = pick(l, QStringLiteral("der von der %1-Linie"), QStringLiteral("the one on the %1-file")).arg(between);
            items << item(between, pick(l, QStringLiteral("eine <b>Zusatzangabe</b>: zwei gleiche Figuren könnten nach %1 ziehen, gemeint ist %2."),
                                        QStringLiteral("an <b>extra sign</b>: two pieces of the same kind could go to %1, it is %2."))
                                       .arg(target, which));
        }
        if (capture) {
            const Piece victim = m.isEnPassant() ? makePiece(~side, Pawn) : before.pieceAt(m.to());
            if (type == Pawn)
                items << item(between + QStringLiteral("x"),
                              pick(l, QStringLiteral("der Bauer von der <b>%1-Linie</b> <b>schlägt</b> (x) %2."),
                                   QStringLiteral("the pawn from the <b>%1-file</b> <b>captures</b> (x) %2."))
                                  .arg(between, thePieceAcc(typeOf(victim), l)));
            else
                items << item(QStringLiteral("x"), pick(l, QStringLiteral("<b>schlägt</b>: hier %1."), QStringLiteral("<b>captures</b>: here %1."))
                                                       .arg(thePieceAcc(typeOf(victim), l)));
        }
        items << item(target, pick(l, QStringLiteral("das <b>Zielfeld</b>."), QStringLiteral("the <b>target square</b>.")));
        if (m.isEnPassant())
            items << item(QStringLiteral("e.p."),
                          pick(l, QStringLiteral("<b>en passant</b> (im Vorbeigehen): der geschlagene Bauer steht auf %1, neben dem Zielfeld. Das e.p. wird oft weggelassen."),
                               QStringLiteral("<b>en passant</b> (in passing): the captured pawn stands on %1, next to the target square. The e.p. is often left out."))
                              .arg(squareName(makeSquare(fileOf(m.to()), rankOf(m.from())))));
        if (m.isPromotion()) {
            const QString promo = letters.size() == 5 ? localizeSan(core.right(2), letters) : figurineSan(core.right(2));
            items << item(promo, pick(l, QStringLiteral("<b>Umwandlung</b>: der Bauer wird zu %1."),
                                      QStringLiteral("<b>promotion</b>: the pawn becomes %1."))
                                     .arg(aPiece(m.promotion(), l)
                                              .replace(QStringLiteral("ein "), QStringLiteral("einem "))
                                              .replace(QStringLiteral("eine "), QStringLiteral("einer "))));
        }
    }
    if (suffix == QLatin1String("#"))
        items << item(QStringLiteral("#"), pick(l, QStringLiteral("<b>Matt!</b> Die Partie ist zu Ende."),
                                                 QStringLiteral("<b>mate!</b> The game is over.")));
    else if (suffix == QLatin1String("+"))
        items << item(QStringLiteral("+"), pick(l, QStringLiteral("<b>Schach</b>: der König wird angegriffen."),
                                                 QStringLiteral("<b>check</b>: the king is attacked.")));
    return QStringLiteral("<ul>%1</ul>").arg(items.join(QString()));
}

QString explainNode(const Game &game, Game::NodeId id, const QString &letters, const QString &l)
{
    if (!game.isValidNode(id))
        return QString();
    QString html;
    if (id == Game::RootNode) {
        html = pick(l, QStringLiteral("<p>Die Ausgangsstellung. Mit <b>Vor</b> oder <b>Abspielen</b> geht es Zug für Zug durch die Notation.</p>"),
                    QStringLiteral("<p>The starting position. With <b>Forward</b> or <b>Play</b> you go through the notation move by move.</p>"));
        if (!game.comment(id).isEmpty())
            html += QStringLiteral("<p><i>%1</i></p>").arg(pgn::commentText(game.comment(id)).toHtmlEscaped());
        return html;
    }
    const Position &before = game.nodePosition(game.parent(id));
    const QString written = writtenMove(game, id, letters);
    html += QStringLiteral("<p style=\"font-size:x-large\"><b>%1</b></p>").arg(written.toHtmlEscaped());

    if (startsVariation(game, id)) {
        const Game::NodeId mainMove = game.children(game.parent(id)).first();
        html += QStringLiteral("<p><b>(</b> &ndash; %1</p>")
                    .arg(pick(l, QStringLiteral("hier beginnt eine <b>Variante</b>: statt %1 hätte man auch so spielen können. Die Züge in der Klammer wurden <b>nicht</b> gespielt."),
                              QStringLiteral("a <b>variation</b> starts here: instead of %1 one could also have played like this. The moves in the bracket were <b>not</b> played."))
                             .arg(writtenMove(game, mainMove, letters).toHtmlEscaped()));
    }

    html += explainSan(before, game.nodeSan(id), letters, l);

    QStringList signs;
    for (int nag : game.nags(id)) {
        const QString meaning = nagMeaning(nag, l);
        if (!meaning.isEmpty())
            signs << item(NotationWidget::nagSymbol(nag), meaning + QLatin1Char('.'));
    }
    const Evaluation ev = game.evaluation(id);
    if (ev.valid)
        signs << item(QString(ev.toString()).replace(QLatin1Char('-'), QChar(0x2212)),
                      pick(l, QStringLiteral("die <b>Bewertung der Engine</b> aus Sicht von Weiß: %1."),
                           QStringLiteral("the <b>engine's evaluation</b> from White's point of view: %1."))
                          .arg(evaluationMeaning(ev, l)));
    if (!signs.isEmpty())
        html += QStringLiteral("<ul>%1</ul>").arg(signs.join(QString()));

    const QString comment = pgn::commentText(game.comment(id));
    if (!comment.isEmpty())
        html += QStringLiteral("<p><i>%1</i></p>").arg(comment.toHtmlEscaped());

    const int ends = variationsEndingAfter(game, id);
    if (ends > 0)
        html += QStringLiteral("<p><b>%1</b> &ndash; %2</p>")
                    .arg(QString(ends, QLatin1Char(')')),
                         pick(l, QStringLiteral("die Variante endet hier. Danach geht es mit der Partie weiter, vor der Klammer."),
                              QStringLiteral("the variation ends here. Then the game goes on from before the bracket.")));
    return html;
}

} // namespace notationexplain
