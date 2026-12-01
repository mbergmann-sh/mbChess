// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - graphical chess board: wooden look or a texture theme, SVG or bitmap
// pieces, move input by
// click-click or drag & drop, highlights for selection, targets, last move and check.
#pragma once

#include <chesscore/position.h>

#include <QHash>
#include <QImage>
#include <QPixmap>
#include <QVector>
#include <QWidget>

class QMimeData;
class QSvgRenderer;

class BoardWidget : public QWidget
{
    Q_OBJECT
public:
    explicit BoardWidget(QWidget *parent = nullptr);
    ~BoardWidget() override;

    void setPosition(const mbc::Position &pos);
    const mbc::Position &position() const { return m_position; }

    void setLastMove(mbc::Move move);
    void setFlipped(bool flipped);
    bool isFlipped() const { return m_flipped; }

    // Which colours the user may move (e.g. only White when playing against an engine).
    void setMovableColors(bool white, bool black);
    void setShowCoordinates(bool show);
    // Blindfold chess: the pieces (and hints that give them away) are not drawn.
    void setBlind(bool on);
    bool isBlind() const { return m_blind; }
    // Promotions become a queen without asking.
    void setAutoQueen(bool on) { m_autoQueen = on; }

    // Themes by name (see themes.h); unknown names fall back to the defaults.
    void setBoardTheme(const QString &name);
    void setPieceSet(const QString &name);
    QString boardTheme() const { return m_boardTheme; }
    QString pieceSet() const { return m_pieceSet; }

    // Board editor: pieces are moved freely (drag & drop, also between board and palette),
    // a click puts the place piece, a right click removes a piece. No legality checks.
    void setEditMode(bool on);
    bool isEditMode() const { return m_editMode; }
    void setPlacePiece(mbc::Piece piece) { m_placePiece = piece; }
    mbc::Piece placePiece() const { return m_placePiece; }
    // Training: a click only reports its square (squareClicked), nothing is moved.
    void setSquareMode(bool on);
    // Coloured marks on squares (training feedback), drawn under the pieces; an
    // invalid colour removes the mark. frame: only a frame around the square.
    void setMark(int sq, const QColor &color, bool frame = false);
    void clearMarks();

    // Lessons (chess school): arrows, frames around blocks of squares and a speech
    // bubble, drawn over the pieces. clearOverlays() removes them (not the marks).
    void addArrow(int from, int to, const QColor &color, bool dashed = false);
    void addRect(int corner1, int corner2, const QColor &color);
    void setBubble(int sq, const QString &text);   // empty text: no bubble
    void clearOverlays();
    // Drawings of the user (right mouse button) or of PGN comments ([%csl]/[%cal]): an
    // own layer that clearMarks()/clearOverlays() leave alone.
    void setAnnotations(const QVector<QPair<int, QColor>> &squares,
                        const QVector<QPair<QPair<int, int>, QColor>> &arrows);
    // The same from the [%csl]/[%cal] commands of a PGN comment.
    void setCommentAnnotations(const QString &comment);
    // Slides the piece of the move (and the rook of a castling) to its target; the board
    // shows the position after the move. An illegal move (lesson pictures without kings)
    // simply carries the piece over. ms <= 0: no animation.
    void animateMove(const mbc::Position &before, mbc::Move move, int ms = 320);
    bool isAnimating() const { return m_animation != nullptr; }
    // The position after a move, also for lesson moves that are not legal.
    static mbc::Position positionAfter(const mbc::Position &before, mbc::Move move);
    // MIME type of a dragged piece: "<piece>" or "<piece> <source square>"
    static const char *const PieceMimeType;

    // The piece in the current piece set (for palettes and menus).
    QPixmap piecePixmap(mbc::Piece piece, int size);

    QSize sizeHint() const override { return { 560, 560 }; }
    QSize minimumSizeHint() const override { return { 240, 240 }; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return w; }

signals:
    // A legal move chosen by the user (promotion piece already selected).
    void moveMade(mbc::Move move);
    // Square mode: the user clicked this square.
    void squareClicked(int square);
    // animateMove() is done.
    void animationFinished();
    // Edit mode: the position was changed by the user.
    void positionEdited(const mbc::Position &position);
    // Drawn with the right mouse button (like Lichess): a square (from == to) or an
    // arrow. color: 'G' (no modifier), 'R' (Shift or Ctrl), 'B' (Alt), 'Y' (Alt + Shift/Ctrl).
    void annotationDrawn(int from, int to, QChar color);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    void updateGeometryCache();
    QRectF squareRect(int sq) const;
    int squareAt(const QPointF &p) const;
    bool canMoveFrom(int sq) const;
    void select(int sq);
    void clearSelection();
    bool isTarget(int sq) const;
    void tryMove(int to, const QPoint &globalPos);
    mbc::PieceType askPromotion(mbc::Color color, const QPoint &globalPos);

    const QPixmap &background();
    void editPress(QMouseEvent *event);
    void editMove(QMouseEvent *event);
    void editRelease(QMouseEvent *event);
    void startPieceDrag(int sq, bool copy);
    void placePieceAt(int sq, mbc::Piece piece, int sourceSq = mbc::NoSquare);
    int dropSquare(const QMimeData *mime, const QPointF &pos, mbc::Piece *piece = nullptr) const;

    mbc::Position m_position;
    mbc::Move m_lastMove;
    bool m_flipped = false;
    bool m_movable[2] = { true, true };
    bool m_showCoordinates = true;
    bool m_autoQueen = false;
    bool m_blind = false;

    int m_selected = mbc::NoSquare;
    mbc::MoveList m_selectedMoves;
    bool m_pressed = false;
    bool m_dragging = false;
    QPoint m_pressPos;
    QPointF m_dragPos;
    int m_hover = mbc::NoSquare;
    bool m_editMode = false;
    bool m_squareMode = false;
    struct Mark { QColor color; bool frame; };
    QHash<int, Mark> m_marks;
    struct Arrow { int from; int to; QColor color; bool dashed; };
    struct Block { int a; int b; QColor color; };
    QVector<Arrow> m_arrows;
    QVector<QPair<int, QColor>> m_annSquares;
    QVector<Arrow> m_annArrows;
    QVector<Block> m_blocks;
    int m_bubbleSquare = mbc::NoSquare;
    QString m_bubbleText;
    struct Slide { int from; int to; mbc::Piece piece; };
    QVector<Slide> m_slides;
    int m_capturedSquare = mbc::NoSquare;
    mbc::Piece m_captured = mbc::NoPiece;
    class QVariantAnimation *m_animation = nullptr;
    qreal m_animProgress = 1.0;
    void stopAnimation();
    int m_drawFrom = mbc::NoSquare;   // right button: square where drawing started
    int m_drawTo = mbc::NoSquare;
    QChar m_drawColor;
    static QChar drawColor(Qt::KeyboardModifiers mods);
    void drawArrow(QPainter &p, const Arrow &a);
    void drawBubble(QPainter &p);
    mbc::Piece m_placePiece = mbc::NoPiece;
    int m_dragSource = mbc::NoSquare;   // edit mode: square of the dragged piece

    // geometry
    QRectF m_boardRect;
    qreal m_squareSize = 0;
    qreal m_border = 0;

    QString m_boardTheme;
    QString m_pieceSet;
    bool m_themed = false;   // false: the drawn wooden board
    QColor m_lightColor, m_darkColor;
    QImage m_lightTexture;   // optional, drawn over the colour
    QImage m_darkTexture;
    QColor m_frameColor;     // invalid: wood in the theme's colour
    QColor m_coordinateColor;
    QColor m_borderLineColor; // optional line around the squares
    bool m_squareTextures = false; // each texture fills one square
    QSvgRenderer *m_renderers[12] = {};  // SVG pieces ...
    QImage m_pieceImages[12];            // ... or bitmaps
    bool m_discs = false;                // symbols drawn on wooden discs
    QPixmap m_background;
    QHash<quint64, QPixmap> m_pieceCache;
};
