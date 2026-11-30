// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - diagrams as pictures (clipboard, PNG) and games as PDF with diagrams.
#include "diagramexport.h"

#include "boardwidget.h"
#include "notationwidget.h"

#include <chesscore/notation.h>
#include <pgn/pgn.h>

#include <QFile>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QTextDocument>
#include <QUrl>

using namespace mbc;

namespace diagram {

namespace {

QColor markColor(QChar c, int alpha)
{
    QColor col;
    switch (c.unicode()) {
    case 'R': col = QColor(220, 40, 40); break;
    case 'Y': col = QColor(230, 190, 20); break;
    case 'B': col = QColor(40, 110, 230); break;
    case 'C': col = QColor(20, 190, 200); break;
    case 'O': col = QColor(240, 140, 20); break;
    default: col = QColor(30, 160, 60); break;
    }
    col.setAlpha(alpha);
    return col;
}

QString esc(const QString &s) { return s.toHtmlEscaped(); }

class PdfWriter
{
public:
    PdfWriter(const Game &game, const Style &style, const PdfOptions &options, QTextDocument *doc)
        : m_game(game), m_style(style), m_opt(options), m_doc(doc)
    {
    }

    QString html()
    {
        QString h;
        const QString white = m_game.tag(QStringLiteral("White"));
        const QString black = m_game.tag(QStringLiteral("Black"));
        h += QStringLiteral("<h2>%1 – %2</h2>").arg(esc(white.isEmpty() ? QStringLiteral("?") : white),
                                                    esc(black.isEmpty() ? QStringLiteral("?") : black));
        QStringList info;
        for (const char *t : { "Event", "Site", "Date", "Round", "ECO", "Opening" }) {
            const QString v = m_game.tag(QLatin1String(t));
            if (!v.isEmpty() && !v.startsWith(QLatin1Char('?')))
                info << esc(v);
        }
        info << esc(resultToString(m_game.result()));
        h += QStringLiteral("<p style=\"color:#555\">%1</p>").arg(info.join(QStringLiteral(" · ")));

        // A game from a set-up position starts with its diagram
        const bool setUp = m_game.startPosition().toFen() != Position::startPosition().toFen();
        if (setUp)
            h += diagramHtml(Game::RootNode);
        const QString rootComment = pgn::commentText(m_game.comment(Game::RootNode));
        if (!rootComment.isEmpty())
            h += QStringLiteral("<p><i>%1</i></p>").arg(esc(rootComment));

        m_par.clear();
        line(Game::RootNode, true, true);
        flush();
        h += m_out;
        if (m_opt.finalDiagram && !m_game.mainLine().isEmpty() && m_lastDiagram != m_game.mainLine().constLast())
            h += diagramHtml(m_game.mainLine().constLast());
        h += QStringLiteral("<p><b>%1</b></p>").arg(esc(resultToString(m_game.result())));
        return h;
    }

private:
    QString san(Game::NodeId id) const
    {
        QString s = localizeSan(m_game.nodeSan(id), m_opt.pieceLetters);
        for (int nag : m_game.nags(id))
            s += NotationWidget::nagSymbol(nag);
        return s;
    }

    QString moveText(Game::NodeId id, bool forceNumber) const
    {
        const Position &before = m_game.nodePosition(m_game.parent(id));
        const int number = before.fullmoveNumber();
        if (before.sideToMove() == White)
            return QStringLiteral("%1. %2").arg(number).arg(san(id));
        if (forceNumber)
            return QStringLiteral("%1… %2").arg(number).arg(san(id));
        return san(id);
    }

    // The moves after `from`; main: on the main line (diagrams, bold moves).
    void line(Game::NodeId from, bool forceNumber, bool main)
    {
        Game::NodeId cur = from;
        while (!m_game.children(cur).isEmpty()) {
            const QVector<Game::NodeId> kids = m_game.children(cur);
            const Game::NodeId next = kids.constFirst();
            const QString text = esc(moveText(next, forceNumber));
            m_par += main ? QStringLiteral("<b>%1</b> ").arg(text) : text + QLatin1Char(' ');
            forceNumber = false;
            const QString raw = m_game.comment(next);
            const QString comment = pgn::commentText(raw);
            if (!comment.isEmpty()) {
                m_par += QStringLiteral("<i>%1</i> ").arg(esc(comment));
                forceNumber = true;
            }
            if (m_opt.variations) {
                for (int i = 1; i < kids.size(); ++i) {
                    m_par += main ? QStringLiteral("<span style=\"color:#444\">(") : QStringLiteral("(");
                    const Game::NodeId v = kids.at(i);
                    m_par += esc(moveText(v, true)) + QLatin1Char(' ');
                    const QString vc = pgn::commentText(m_game.comment(v));
                    if (!vc.isEmpty())
                        m_par += QStringLiteral("<i>%1</i> ").arg(esc(vc));
                    line(v, !vc.isEmpty(), false);
                    if (m_par.endsWith(QLatin1Char(' ')))
                        m_par.chop(1);
                    m_par += main ? QStringLiteral(")</span> ") : QStringLiteral(") ");
                    forceNumber = true;
                }
            }
            if (main) {
                const Position &before = m_game.nodePosition(cur);
                const bool everyN = m_opt.every > 0 && before.sideToMove() == Black
                                    && before.fullmoveNumber() % m_opt.every == 0;
                const bool graphics = m_opt.commentDiagrams && !pgn::commentGraphics(raw).isEmpty();
                const bool last = m_game.children(next).isEmpty();
                if ((everyN || graphics) && !(last && m_opt.finalDiagram)) {
                    flush();
                    m_out += diagramHtml(next);
                    forceNumber = true;
                }
            }
            cur = next;
        }
    }

    void flush()
    {
        if (!m_par.trimmed().isEmpty())
            m_out += QStringLiteral("<p style=\"line-height:140%\">%1</p>").arg(m_par.trimmed());
        m_par.clear();
    }

    QString diagramHtml(Game::NodeId id)
    {
        m_lastDiagram = id;
        const QImage img = render(m_game.nodePosition(id), m_game.nodeMove(id), m_style, 720, m_game.comment(id));
        const QString name = QStringLiteral("diagram%1.png").arg(++m_count);
        m_doc->addResource(QTextDocument::ImageResource, QUrl(name), img);
        QString caption;
        if (id != Game::RootNode)
            caption = esc(moveText(id, true));
        return QStringLiteral("<table align=\"center\" style=\"margin-top:8px; margin-bottom:8px\"><tr><td align=\"center\">"
                              "<img src=\"%1\" width=\"260\" height=\"260\"><br><small>%2</small></td></tr></table>")
            .arg(name, caption);
    }

    const Game &m_game;
    Style m_style;
    PdfOptions m_opt;
    QTextDocument *m_doc;
    QString m_par;
    QString m_out;
    int m_count = 0;
    Game::NodeId m_lastDiagram = -1;
};

} // namespace

QImage render(const Position &position, Move lastMove, const Style &style, int size, const QString &comment)
{
    BoardWidget board;
    board.setAttribute(Qt::WA_DontShowOnScreen);
    board.setBoardTheme(style.boardTheme);
    board.setPieceSet(style.pieceSet);
    board.setShowCoordinates(style.coordinates);
    board.setFlipped(style.flipped);
    board.setPosition(position);
    board.setLastMove(lastMove);
    if (!comment.isEmpty()) {
        const pgn::CommentGraphics g = pgn::commentGraphics(comment);
        QVector<QPair<int, QColor>> squares;
        QVector<QPair<QPair<int, int>, QColor>> arrows;
        for (const pgn::Mark &m : g.squares)
            squares.append({ m.square, markColor(m.color, 120) });
        for (const pgn::Mark &m : g.arrows)
            arrows.append({ { m.square, m.to }, markColor(m.color, 200) });
        board.setAnnotations(squares, arrows);
    }
    board.resize(size, size);
    QImage img(size, size, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    board.render(&img);
    return img;
}

bool exportPdf(const Game &game, const QString &fileName, const Style &style, const PdfOptions &options,
               QString *error)
{
    QFile probe(fileName);
    if (!probe.open(QIODevice::WriteOnly)) {
        if (error)
            *error = probe.errorString();
        return false;
    }
    probe.close();

    QTextDocument doc;
    PdfWriter w(game, style, options, &doc);
    doc.setDefaultStyleSheet(QStringLiteral("h2 { margin-bottom: 2px; } p { margin-top: 4px; margin-bottom: 4px; }"));
    QFont font = doc.defaultFont();
    font.setPointSizeF(10.5);
    doc.setDefaultFont(font);
    doc.setHtml(w.html());

    QPdfWriter pdf(fileName);
    pdf.setCreator(QStringLiteral("mbChess"));
    pdf.setTitle(QStringLiteral("%1 – %2").arg(game.tag(QStringLiteral("White")), game.tag(QStringLiteral("Black"))));
    pdf.setPageLayout(QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Portrait, QMarginsF(18, 18, 18, 18),
                                  QPageLayout::Millimeter));
    pdf.setResolution(300);
    doc.print(&pdf);
    return true;
}

} // namespace diagram
