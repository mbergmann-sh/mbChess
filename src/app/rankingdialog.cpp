// SPDX-License-Identifier: GPL-3.0-or-later
#include "rankingdialog.h"
#include "fontutil.h"

#include "guitheme.h"
#include "languagemanager.h"
#include "mobile.h"
#include "players.h"

#include <QComboBox>
#include <QDate>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPdfWriter>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QSpinBox>
#include <QSplitter>
#include <QToolTip>
#include <QVBoxLayout>
#include <QtMath>

#include <algorithm>

using ranking::Criterion;

namespace {

// Dates in the language of the program (not of the system)
QLocale uiLocale()
{
    return LanguageManager::activeLanguage() == QLatin1String("de") ? QLocale(QLocale::German, QLocale::Germany) : QLocale(QLocale::English, QLocale::UnitedKingdom);
}

// A "nice" distance of the grid lines (1, 2, 5 x 10^n) for about `count` lines
double niceStep(double range, int count)
{
    if (range <= 0)
        return 1;
    const double raw = range / qMax(1, count);
    const double mag = qPow(10.0, qFloor(std::log10(raw)));
    const double f = raw / mag;
    return (f <= 1 ? 1 : f <= 2 ? 2 : f <= 5 ? 5 : 10) * mag;
}

struct Scale
{
    double lo = 0, hi = 1;
    double step = 1;
};

Scale scaleFor(const QVector<ranking::Row> &rows, Criterion c)
{
    double mn = 0, mx = 0;
    bool any = false;
    for (const ranking::Row &r : rows) {
        if (!r.ranked)
            continue;
        mn = any ? qMin(mn, r.value) : r.value;
        mx = any ? qMax(mx, r.value) : r.value;
        any = true;
    }
    Scale s;
    switch (c) {
    case Criterion::Percent:
    case Criterion::ComputerPercent:
        s.lo = 0;
        s.hi = 100;
        s.step = 25;
        return s;
    case Criterion::Rating:
    case Criterion::Official: {
        // ratings are close together: the bars begin a little below the lowest one
        if (!any)
            mn = mx = 1200;
        const double step = niceStep(qMax(100.0, mx - mn + 100), 5);
        s.lo = qMax(0.0, qFloor((mn - step / 2) / step) * step);
        s.hi = qCeil((mx + 1) / step) * step;
        s.step = step;
        return s;
    }
    case Criterion::Progress:
        s.lo = qMin(0.0, mn);
        s.hi = qMax(0.0, mx);
        if (s.hi - s.lo < 20)
            s.hi = s.lo + 20;
        s.step = niceStep(s.hi - s.lo, 5);
        s.lo = qFloor(s.lo / s.step) * s.step;
        s.hi = qCeil(s.hi / s.step) * s.step;
        return s;
    default:
        s.lo = 0;
        s.hi = qMax(1.0, mx);
        s.step = niceStep(s.hi, 5);
        if (s.step < 1)
            s.step = 1;
        s.hi = qCeil(s.hi / s.step) * s.step;
        return s;
    }
}

QString pointsText(double p)
{
    return ranking::valueText(Criterion::Points, p);
}

} // namespace

// ---------------------------------------------------------------------------
// RankingChart

RankingChart::RankingChart(QWidget *parent)
    : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
}

void RankingChart::setRows(const QVector<ranking::Row> &rows, Criterion criterion, int minGames)
{
    const QString key = currentKey();
    m_rows = rows;
    m_criterion = criterion;
    m_minGames = minGames;
    m_current = -1;
    m_pictures.clear();
    updateGeometry();
    setCurrentKey(key.isEmpty() && !m_rows.isEmpty() ? m_rows.first().entry.key() : key);
    if (m_current < 0 && !m_rows.isEmpty())
        setCurrentKey(m_rows.first().entry.key());
    update();
}

QString RankingChart::currentKey() const
{
    return m_current >= 0 && m_current < m_rows.size() ? m_rows.at(m_current).entry.key() : QString();
}

void RankingChart::setCurrentKey(const QString &key)
{
    int index = -1;
    for (int i = 0; i < m_rows.size(); ++i)
        if (m_rows.at(i).entry.key() == key)
            index = i;
    if (index == m_current)
        return;
    m_current = index;
    update();
    emit currentChanged(currentKey());
}

int RankingChart::rowHeight() const
{
    return qMax(36, qRound(fontMetrics().height() * 2.6));
}

int RankingChart::headerHeight() const
{
    return fontMetrics().height() + 10;
}

QSize RankingChart::sizeHint() const
{
    return QSize(560, headerHeight() + qMax(1, int(m_rows.size())) * rowHeight() + 6);
}

QSize RankingChart::minimumSizeHint() const
{
    return QSize(mobile::isPhone() ? 260 : 360, headerHeight() + qMax(1, int(m_rows.size())) * rowHeight() + 6);
}

int RankingChart::rowAt(int y) const
{
    const int r = (y - headerHeight()) / rowHeight();
    return y >= headerHeight() && r < m_rows.size() ? r : -1;
}

RankingChart::Colors RankingChart::colors(bool forPrint) const
{
    Colors c;
    const bool dark = !forPrint && guitheme::isDark();
    const QPalette &pal = palette();
    c.background = forPrint ? QColor(Qt::white) : pal.color(QPalette::Base);
    c.text = forPrint ? QColor(20, 20, 20) : pal.color(QPalette::Text);
    c.dim = forPrint ? QColor(110, 110, 110) : pal.color(QPalette::PlaceholderText);
    c.grid = dark ? QColor(255, 255, 255, 30) : QColor(0, 0, 0, 26);
    c.bar = dark ? QColor(86, 156, 214) : QColor(44, 110, 190);
    c.negative = dark ? QColor(230, 110, 95) : QColor(196, 70, 55);
    c.win = dark ? QColor(95, 185, 110) : QColor(52, 150, 75);
    c.draw = dark ? QColor(150, 150, 150) : QColor(165, 165, 165);
    c.loss = c.negative;
    c.selection = pal.color(QPalette::Highlight);
    c.selection.setAlpha(dark ? 70 : 45);
    c.gold = QColor(222, 178, 40);
    c.silver = QColor(168, 172, 180);
    c.bronze = QColor(190, 120, 70);
    return c;
}

QPixmap RankingChart::pictureFor(const ranking::Entry &e, int size, qreal dpr) const
{
    const QString cacheKey = QStringLiteral("%1@%2x%3").arg(e.key()).arg(size).arg(dpr);
    const auto it = m_pictures.constFind(cacheKey);
    if (it != m_pictures.constEnd())
        return *it;
    QPixmap pm;
    const players::Profile p = e.origin.isEmpty() ? players::get(e.id) : players::Profile();
    if (p.isValid())
        pm = players::picture(p, size, dpr);
    else
        pm = players::defaultPicture(size, dpr);
    m_pictures.insert(cacheKey, pm);
    return pm;
}

QString RankingChart::missingText(const ranking::Row &row) const
{
    const ranking::Entry &e = row.entry;
    switch (m_criterion) {
    case Criterion::Progress:
        return tr("no rated game yet");
    case Criterion::Official:
        return tr("no Elo/DWZ");
    case Criterion::ComputerPercent:
        return e.vsComputer.games() == 0 ? tr("no games yet")
                                         : tr("only %n game(s)", nullptr, e.vsComputer.games());
    case Criterion::Points:
    case Criterion::Percent:
    case Criterion::Games:
        return e.vsPlayers.games() == 0 ? tr("no games yet") : tr("only %n game(s)", nullptr, e.vsPlayers.games());
    default:
        return QStringLiteral("–");
    }
}

void RankingChart::paintChart(QPainter &p, int width, int top, const Colors &c, bool interactive) const
{
    const QFont base = p.font();
    const QFontMetrics fm(base);
    QFont small = base;
    fontutil::scale(small, 0.85);
    QFont bold = base;
    bold.setBold(true);
    const QFontMetrics fmSmall(small);
    const QFontMetrics fmBold(bold);

    const int rowH = qMax(36, qRound(fm.height() * 2.6));
    const int headH = fm.height() + 10;
    const int margin = 8;
    const bool narrow = width < 480;
    const int rankW = fm.horizontalAdvance(QStringLiteral("88")) + 14;
    const int picSize = narrow ? 0 : rowH - 8;
    int nameW = 0;
    for (const ranking::Row &r : m_rows)
        nameW = qMax(nameW, qMax(fmBold.horizontalAdvance(r.entry.name), fmSmall.horizontalAdvance(r.entry.club)));
    nameW = qBound(fm.horizontalAdvance(QStringLiteral("Mmmmmmmm")), nameW + 8, width * (narrow ? 34 : 30) / 100);
    int valueW = fm.horizontalAdvance(QStringLiteral("8888 %")) + 10;
    if (m_criterion == Criterion::Games || m_criterion == Criterion::Points)
        valueW = fm.horizontalAdvance(QStringLiteral("888½")) + 10;
    const int barLeft = margin + rankW + (picSize > 0 ? picSize + 8 : 0) + nameW + 6;
    const int barRight = width - margin - valueW;
    const int barW = qMax(20, barRight - barLeft);

    const Scale sc = scaleFor(m_rows, m_criterion);
    auto xOf = [&](double v) {
        const double t = (v - sc.lo) / (sc.hi - sc.lo);
        return barLeft + qBound(0.0, t, 1.0) * barW;
    };
    const bool stacked = ranking::isStacked(m_criterion);

    // header: the grid values
    p.setFont(small);
    p.setPen(c.dim);
    const int gridBottom = top + headH + int(m_rows.size()) * rowH;
    int labelRight = -1000;
    for (double v = sc.lo; v <= sc.hi + sc.step / 1000; v += sc.step) {
        const double x = xOf(v);
        p.setPen(QPen(c.grid, 1));
        p.drawLine(QPointF(x, top + headH - 2), QPointF(x, gridBottom));
        QString label = m_criterion == Criterion::Progress ? ranking::valueText(m_criterion, v)
            : (m_criterion == Criterion::Percent || m_criterion == Criterion::ComputerPercent)
            ? ranking::valueText(m_criterion, v)
            : QString::number(qRound(v));
        const int w = fmSmall.horizontalAdvance(label);
        const int lx = qRound(x - w / 2.0);
        if (lx > labelRight + 6) {
            p.setPen(c.dim);
            p.drawText(QRect(lx, top, w + 2, headH - 4), Qt::AlignCenter, label);
            labelRight = lx + w;
        }
    }
    if (m_criterion == Criterion::Progress) {
        p.setPen(QPen(c.dim, 1));
        p.drawLine(QPointF(xOf(0), top + headH - 2), QPointF(xOf(0), gridBottom));
    }

    if (m_rows.isEmpty()) {
        p.setFont(base);
        p.setPen(c.dim);
        p.drawText(QRect(0, top + headH, width, rowH), Qt::AlignCenter, tr("No players"));
        return;
    }

    for (int i = 0; i < m_rows.size(); ++i) {
        const ranking::Row &r = m_rows.at(i);
        const QRect row(0, top + headH + i * rowH, width, rowH);
        if (interactive && i == m_current)
            p.fillRect(row.adjusted(2, 1, -2, -1), c.selection);

        // rank, gold/silver/bronze for the first three
        const QRect rankRect(margin, row.top(), rankW, rowH);
        if (r.ranked) {
            if (r.rank <= 3) {
                const int d = qMin(rankW - 4, fm.height() + 8);
                const QRectF circle(rankRect.center().x() - d / 2.0 + 0.5, rankRect.center().y() - d / 2.0 + 0.5, d, d);
                p.setPen(Qt::NoPen);
                p.setBrush(r.rank == 1 ? c.gold : r.rank == 2 ? c.silver : c.bronze);
                p.setRenderHint(QPainter::Antialiasing, true);
                p.drawEllipse(circle);
                p.setPen(QColor(30, 30, 30));
            } else {
                p.setPen(c.text);
            }
            p.setFont(bold);
            p.drawText(rankRect, Qt::AlignCenter, QString::number(r.rank));
        } else {
            p.setFont(base);
            p.setPen(c.dim);
            p.drawText(rankRect, Qt::AlignCenter, QStringLiteral("–"));
        }

        // picture
        int x = margin + rankW;
        if (picSize > 0) {
            const qreal dpr = p.device() ? p.device()->devicePixelRatioF() : 1.0;
            const QPixmap pm = pictureFor(r.entry, picSize, dpr);
            p.drawPixmap(QRect(x, row.top() + (rowH - picSize) / 2, picSize, picSize), pm);
            x += picSize + 8;
        }

        // name and club
        const QString club = r.entry.club.trimmed().isEmpty() ? r.entry.city : r.entry.club;
        const int nameH = fmBold.height() + (club.isEmpty() ? 0 : fmSmall.height());
        int y = row.top() + (rowH - nameH) / 2;
        p.setFont(r.entry.active ? bold : base);
        p.setPen(c.text);
        const QString name = fmBold.elidedText(r.entry.name, Qt::ElideRight, nameW - 4);
        p.drawText(QRect(x, y, nameW, fmBold.height()), Qt::AlignLeft | Qt::AlignVCenter, name);
        if (!club.isEmpty()) {
            p.setFont(small);
            p.setPen(c.dim);
            p.drawText(QRect(x, y + fmBold.height(), nameW, fmSmall.height()), Qt::AlignLeft | Qt::AlignVCenter,
                       fmSmall.elidedText(club, Qt::ElideRight, nameW - 4));
        }

        // the bar
        const int barH = qMax(10, rowH * 5 / 11);
        const int barTop = row.top() + (rowH - barH) / 2;
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        if (!r.ranked) {
            p.setFont(small);
            p.setPen(c.dim);
            p.drawText(QRect(barLeft + 4, row.top(), barW, rowH), Qt::AlignLeft | Qt::AlignVCenter, missingText(r));
            continue;
        }
        double valueEnd = xOf(r.value);
        if (stacked) {
            const ranking::Results res = ranking::resultsFor(r.entry, m_criterion);
            const bool points = m_criterion == Criterion::Points;
            struct Part
            {
                double amount;
                QColor color;
            };
            const Part parts[] = { { double(res.wins), c.win },
                                   { points ? res.draws * 0.5 : double(res.draws), c.draw },
                                   { points ? 0.0 : double(res.losses), c.loss } };
            double from = 0;
            for (const Part &part : parts) {
                if (part.amount <= 0)
                    continue;
                const double x0 = xOf(from), x1 = xOf(from + part.amount);
                p.setBrush(part.color);
                p.drawRect(QRectF(x0, barTop, qMax(1.0, x1 - x0 - 1), barH));
                from += part.amount;
            }
            valueEnd = xOf(from);
        } else {
            const double zero = m_criterion == Criterion::Progress ? xOf(0) : barLeft;
            const double x0 = qMin(zero, valueEnd), x1 = qMax(zero, valueEnd);
            QColor col = m_criterion == Criterion::Progress && r.value < 0 ? c.negative
                : m_criterion == Criterion::Progress                       ? c.win
                                                                           : c.bar;
            if (r.entry.active && m_criterion != Criterion::Progress)
                col = col.darker(115);
            QPainterPath path;
            path.addRoundedRect(QRectF(x0, barTop, qMax(2.0, x1 - x0), barH), 3, 3);
            p.fillPath(path, col);
        }
        p.setRenderHint(QPainter::Antialiasing, false);

        // the value right of the bar (left of it for a loss of rating)
        p.setFont(bold);
        p.setPen(c.text);
        const QString text = ranking::valueText(m_criterion, r.value);
        const int tw = fmBold.horizontalAdvance(text);
        if (m_criterion == Criterion::Progress && r.value < 0) {
            const int tx = qMax(barLeft, int(valueEnd) - tw - 6);
            p.drawText(QRect(tx, row.top(), tw + 2, rowH), Qt::AlignVCenter | Qt::AlignLeft, text);
        } else {
            const int tx = qMin(int(valueEnd) + 6, width - margin - tw);
            p.drawText(QRect(tx, row.top(), tw + 2, rowH), Qt::AlignVCenter | Qt::AlignLeft, text);
        }
    }
}

void RankingChart::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const Colors c = colors(false);
    p.fillRect(rect(), c.background);
    p.setFont(font());
    paintChart(p, width(), 0, c, true);
    if (hasFocus() && m_current >= 0) {
        const QRect row(2, headerHeight() + m_current * rowHeight() + 1, width() - 4, rowHeight() - 2);
        QPen pen(palette().color(QPalette::Highlight), 1, Qt::DotLine);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawRect(row.adjusted(0, 0, -1, -1));
    }
}

QImage RankingChart::renderImage(const QString &title, const QString &subtitle, int width, qreal dpr) const
{
    QFont base = font();
    QFont titleFont = base;
    fontutil::scale(titleFont, 1.5);
    titleFont.setBold(true);
    const QFontMetrics fmTitle(titleFont);
    const QFontMetrics fm(base);
    const int titleH = fmTitle.height() + fm.height() + 24;
    const int rowH = qMax(36, qRound(fm.height() * 2.6));
    const int height = titleH + fm.height() + 10 + qMax(1, int(m_rows.size())) * rowH + fm.height() * 2 + 16;

    QImage img(QSize(width, height) * dpr, QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(dpr);
    img.fill(Qt::white);
    QPainter p(&img);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    const Colors c = colors(true);
    p.setFont(titleFont);
    p.setPen(c.text);
    p.drawText(QRect(12, 8, width - 24, fmTitle.height()), Qt::AlignLeft | Qt::AlignVCenter, title);
    p.setFont(base);
    p.setPen(c.dim);
    p.drawText(QRect(12, 8 + fmTitle.height() + 2, width - 24, fm.height()), Qt::AlignLeft | Qt::AlignVCenter, subtitle);
    paintChart(p, width, titleH, c, false);

    // legend and footer
    const int footerTop = height - fm.height() * 2 - 8;
    QFont small = base;
    fontutil::scale(small, 0.85);
    p.setFont(small);
    int x = 12;
    if (ranking::isStacked(m_criterion)) {
        const QFontMetrics fms(small);
        const struct
        {
            QColor color;
            QString text;
        } legend[] = { { c.win, tr("won") }, { c.draw, tr("drawn") }, { c.loss, tr("lost") } };
        const int n = m_criterion == Criterion::Points ? 2 : 3;
        for (int i = 0; i < n; ++i) {
            p.fillRect(QRect(x, footerTop + 3, 12, fms.height() - 6), legend[i].color);
            x += 16;
            p.setPen(c.text);
            p.drawText(QRect(x, footerTop, 200, fms.height()), Qt::AlignLeft | Qt::AlignVCenter, legend[i].text);
            x += fms.horizontalAdvance(legend[i].text) + 14;
        }
    }
    p.setPen(c.dim);
    p.drawText(QRect(12, footerTop, width - 24, fm.height() * 2), Qt::AlignRight | Qt::AlignTop,
               QStringLiteral("mbChess · %1").arg(uiLocale().toString(QDate::currentDate(), QLocale::ShortFormat)));
    p.end();
    return img;
}

void RankingChart::mousePressEvent(QMouseEvent *event)
{
    setFocus(Qt::MouseFocusReason);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const int y = qRound(event->position().y());
#else
    const int y = event->pos().y();
#endif
    const int r = rowAt(y);
    if (r >= 0)
        setCurrentKey(m_rows.at(r).entry.key());
    QWidget::mousePressEvent(event);
}

void RankingChart::keyPressEvent(QKeyEvent *event)
{
    int r = m_current;
    switch (event->key()) {
    case Qt::Key_Up:
        r = qMax(0, r - 1);
        break;
    case Qt::Key_Down:
        r = qMin(int(m_rows.size()) - 1, r + 1);
        break;
    case Qt::Key_Home:
        r = 0;
        break;
    case Qt::Key_End:
        r = int(m_rows.size()) - 1;
        break;
    default:
        QWidget::keyPressEvent(event);
        return;
    }
    if (r >= 0 && r < m_rows.size())
        setCurrentKey(m_rows.at(r).entry.key());
}

QString RankingChart::toolTipFor(int row) const
{
    const ranking::Row &r = m_rows.at(row);
    const ranking::Entry &e = r.entry;
    QStringList lines;
    lines << QStringLiteral("<b>%1</b>").arg(e.name.toHtmlEscaped());
    if (!e.club.trimmed().isEmpty())
        lines << e.club.toHtmlEscaped();
    lines << tr("mbChess rating: %1").arg(e.rating);
    if (e.officialElo > 0)
        lines << tr("Elo/DWZ: %1").arg(e.officialElo);
    const ranking::Results &vp = e.vsPlayers;
    if (vp.games() > 0)
        lines << tr("Against players: %1 of %2 points (%3 won, %4 drawn, %5 lost)")
                     .arg(pointsText(vp.points()))
                     .arg(vp.games())
                     .arg(vp.wins)
                     .arg(vp.draws)
                     .arg(vp.losses);
    const ranking::Results &vc = e.vsComputer;
    if (vc.games() > 0)
        lines << tr("Against the computer: %1 of %2 points").arg(pointsText(vc.points())).arg(vc.games());
    return lines.join(QStringLiteral("<br>"));
}

bool RankingChart::event(QEvent *event)
{
    if (event->type() == QEvent::ToolTip) {
        auto *help = static_cast<QHelpEvent *>(event);
        const int r = rowAt(help->pos().y());
        if (r >= 0)
            QToolTip::showText(help->globalPos(), toolTipFor(r), this);
        else
            QToolTip::hideText();
        return true;
    }
    return QWidget::event(event);
}

void RankingChart::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::FontChange) {
        m_pictures.clear();
        updateGeometry();
        update();
    }
    QWidget::changeEvent(event);
}

// ---------------------------------------------------------------------------
// RatingHistoryChart

RatingHistoryChart::RatingHistoryChart(QWidget *parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

void RatingHistoryChart::setEntry(const ranking::Entry &entry)
{
    m_entry = entry;
    update();
}

QSize RatingHistoryChart::sizeHint() const
{
    return QSize(320, fontMetrics().height() * 7);
}

QSize RatingHistoryChart::minimumSizeHint() const
{
    return QSize(160, fontMetrics().height() * 5);
}

void RatingHistoryChart::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const QPalette &pal = palette();
    const bool dark = guitheme::isDark();
    p.fillRect(rect(), pal.color(QPalette::Base));
    p.setPen(QPen(pal.color(QPalette::Mid), 1));
    p.drawRect(rect().adjusted(0, 0, -1, -1));
    QFont small = font();
    fontutil::scale(small, 0.85);
    p.setFont(small);
    const QFontMetrics fm(small);

    const QVector<ranking::RatingPoint> &h = m_entry.history;
    if (h.size() < 2) {
        p.setPen(pal.color(QPalette::PlaceholderText));
        p.drawText(rect().adjusted(6, 4, -6, -4), Qt::AlignCenter | Qt::TextWordWrap,
                   m_entry.id.isEmpty() ? QString()
                   : h.isEmpty()        ? tr("No rated game yet: the history of the rating starts with the first one.")
                                        : tr("One rated game: %1").arg(h.first().rating));
        return;
    }
    int mn = h.first().rating, mx = mn;
    for (const ranking::RatingPoint &pt : h) {
        mn = qMin(mn, pt.rating);
        mx = qMax(mx, pt.rating);
    }
    const double step = niceStep(qMax(40, mx - mn), 3);
    const double lo = qFloor(mn / step) * step;
    double hi = qCeil(mx / step) * step;
    if (hi <= lo)
        hi = lo + step;

    const int labelW = fm.horizontalAdvance(QStringLiteral("8888")) + 8;
    const QRectF plot(labelW, fm.height() / 2.0 + 4, width() - labelW - 10, height() - fm.height() * 2 - 6);
    auto yOf = [&](double v) { return plot.bottom() - (v - lo) / (hi - lo) * plot.height(); };
    auto xOf = [&](int i) { return plot.left() + plot.width() * i / double(h.size() - 1); };

    // grid
    for (double v = lo; v <= hi + step / 1000; v += step) {
        const double y = yOf(v);
        p.setPen(QPen(dark ? QColor(255, 255, 255, 30) : QColor(0, 0, 0, 26), 1));
        p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        p.setPen(pal.color(QPalette::PlaceholderText));
        p.drawText(QRectF(0, y - fm.height() / 2.0, labelW - 6, fm.height()), Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(qRound(v)));
    }
    // dates of the first and the last game
    p.setPen(pal.color(QPalette::PlaceholderText));
    const QRectF dates(plot.left(), plot.bottom() + 3, plot.width(), fm.height());
    if (h.first().date.isValid())
        p.drawText(dates, Qt::AlignLeft | Qt::AlignVCenter, uiLocale().toString(h.first().date, QLocale::ShortFormat));
    if (h.last().date.isValid())
        p.drawText(dates, Qt::AlignRight | Qt::AlignVCenter, uiLocale().toString(h.last().date, QLocale::ShortFormat));

    // the line with a light area below
    p.setRenderHint(QPainter::Antialiasing, true);
    const QColor line = dark ? QColor(86, 156, 214) : QColor(44, 110, 190);
    QPainterPath path;
    for (int i = 0; i < h.size(); ++i) {
        const QPointF pt(xOf(i), yOf(h.at(i).rating));
        if (i == 0)
            path.moveTo(pt);
        else
            path.lineTo(pt);
    }
    QPainterPath area = path;
    area.lineTo(QPointF(plot.right(), plot.bottom()));
    area.lineTo(QPointF(plot.left(), plot.bottom()));
    area.closeSubpath();
    QColor fill = line;
    fill.setAlpha(45);
    p.fillPath(area, fill);
    p.setPen(QPen(line, 2));
    p.drawPath(path);
    if (h.size() <= 30) {
        p.setBrush(line);
        for (int i = 0; i < h.size(); ++i)
            p.drawEllipse(QPointF(xOf(i), yOf(h.at(i).rating)), 2.5, 2.5);
    }
}

// ---------------------------------------------------------------------------
// RankingDialog

RankingDialog::RankingDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Ranking list of the players"));
    QSettings s;

    m_criterion = new QComboBox(this);
    for (int i = 0; i < ranking::kCriterionCount; ++i)
        m_criterion->addItem(ranking::criterionName(Criterion(i)), i);
    m_criterion->setCurrentIndex(qBound(0, s.value(QStringLiteral("ranking/criterion"), 0).toInt(),
                                        ranking::kCriterionCount - 1));
    m_club = new QComboBox(this);
    m_club->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_minGames = new QSpinBox(this);
    m_minGames->setRange(1, 100);
    m_minGames->setValue(qBound(1, s.value(QStringLiteral("ranking/minGames"), 1).toInt(), 100));
    m_minGames->setToolTip(tr("Players with fewer games are listed at the end, without a rank"));

    auto *byLabel = new QLabel(tr("&Rank by:"), this);
    byLabel->setBuddy(m_criterion);
    auto *clubLabel = new QLabel(tr("C&lub:"), this);
    clubLabel->setBuddy(m_club);
    m_minLabel = new QLabel(tr("&At least:"), this);
    m_minLabel->setBuddy(m_minGames);
    auto updateSuffix = [this] { m_minGames->setSuffix(tr(" game(s)", nullptr, m_minGames->value())); };
    updateSuffix();
    connect(m_minGames, QOverload<int>::of(&QSpinBox::valueChanged), this, updateSuffix);

    auto *top = new QVBoxLayout;
    auto *row1 = new QHBoxLayout;
    row1->addWidget(byLabel);
    row1->addWidget(m_criterion, 1);
    auto *row2 = mobile::isPhone() ? new QHBoxLayout : row1;
    if (!mobile::isPhone())
        row1->addSpacing(12);
    row2->addWidget(clubLabel);
    row2->addWidget(m_club, mobile::isPhone() ? 1 : 0);
    row2->addSpacing(12);
    row2->addWidget(m_minLabel);
    row2->addWidget(m_minGames);
    top->addLayout(row1);
    if (row2 != row1)
        top->addLayout(row2);

    m_description = new QLabel(this);
    m_description->setWordWrap(true);
    QFont df = m_description->font();
    fontutil::scale(df, 0.92);
    m_description->setFont(df);
    { // a dimmer text colour (PlaceholderText as foreground role is not drawn by every Qt 5 style)
        QPalette pal = m_description->palette();
        const QColor t = pal.color(QPalette::WindowText), w = pal.color(QPalette::Window);
        pal.setColor(QPalette::WindowText, QColor((t.red() * 3 + w.red() * 2) / 5, (t.green() * 3 + w.green() * 2) / 5,
                                                  (t.blue() * 3 + w.blue() * 2) / 5));
        m_description->setPalette(pal);
    }
    top->addWidget(m_description);

    m_chart = new RankingChart(this);
    auto *scroll = new QScrollArea(this);
    scroll->setWidget(m_chart);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFrameShape(QFrame::StyledPanel);

    // the selected player
    auto *detailBox = new QGroupBox(tr("Player"), this);
    m_picture = new QLabel(detailBox);
    m_picture->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
    m_details = new QLabel(detailBox);
    m_details->setWordWrap(true);
    m_details->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_details->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_history = new RatingHistoryChart(detailBox);
    auto *historyLabel = new QLabel(tr("History of the mbChess rating:"), detailBox);
    auto *historyColumn = new QVBoxLayout;
    historyColumn->addWidget(historyLabel);
    historyColumn->addWidget(m_history, 1);
    auto *detailLayout = new QBoxLayout(mobile::isPhone() ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight, detailBox);
    auto *cardRow = new QHBoxLayout;
    cardRow->addWidget(m_picture);
    cardRow->addWidget(m_details, 1);
    detailLayout->addLayout(cardRow, 1);
    detailLayout->addLayout(historyColumn, 1);

    auto *splitter = new QSplitter(Qt::Vertical, this);
    splitter->setChildrenCollapsible(false);
    splitter->addWidget(scroll);
    splitter->addWidget(detailBox);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 1);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    auto *saveButton = buttons->addButton(tr("&Save as picture or PDF..."), QDialogButtonBox::ActionRole);
    auto *playersButton = buttons->addButton(tr("&Players..."), QDialogButtonBox::ActionRole);
    playersButton->setToolTip(tr("Players and business card: add players, edit club and Elo/DWZ"));
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(saveButton, &QPushButton::clicked, this, &RankingDialog::save);
    connect(playersButton, &QPushButton::clicked, this, [this] {
        emit managePlayersRequested();
        reload();
    });

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(splitter, 1);
    layout->addWidget(buttons);

    connect(m_criterion, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &RankingDialog::updateChart);
    connect(m_club, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &RankingDialog::updateChart);
    connect(m_minGames, QOverload<int>::of(&QSpinBox::valueChanged), this, &RankingDialog::updateChart);
    connect(m_chart, &RankingChart::currentChanged, this, &RankingDialog::showDetails);
    connect(players::notifier(), &players::Notifier::profilesChanged, this, &RankingDialog::reload);

    reload();
    for (const ranking::Entry &e : std::as_const(m_entries))
        if (e.active)
            m_chart->setCurrentKey(e.key()); // the player logged in first
    m_chart->setFocus();
    if (!mobile::isMobile())
        resize(qMax(760, sizeHint().width()), 640);
}

Criterion RankingDialog::criterion() const
{
    return Criterion(m_criterion->currentData().toInt());
}

QString RankingDialog::club() const
{
    return m_club->currentData().toString();
}

void RankingDialog::reload()
{
    m_entries = ranking::collect();
    const QString before = m_club->count() > 0 ? club() : QSettings().value(QStringLiteral("ranking/club")).toString();
    const QSignalBlocker block(m_club);
    m_club->clear();
    m_club->addItem(tr("All players"), QString());
    const QStringList list = ranking::clubs(m_entries);
    for (const QString &c : list)
        m_club->addItem(c, c);
    bool withoutClub = false;
    for (const ranking::Entry &e : std::as_const(m_entries))
        withoutClub = withoutClub || e.club.trimmed().isEmpty();
    if (withoutClub && !list.isEmpty())
        m_club->addItem(tr("Without a club"), ranking::noClubKey());
    const int index = m_club->findData(before);
    m_club->setCurrentIndex(index >= 0 ? index : 0);
    m_club->setEnabled(m_club->count() > 1);
    updateChart();
}

void RankingDialog::updateChart()
{
    const Criterion c = criterion();
    m_minGames->setEnabled(ranking::needsGames(c));
    m_minLabel->setEnabled(ranking::needsGames(c));
    m_description->setText(ranking::criterionDescription(c));
    m_chart->setRows(ranking::rank(ranking::filterClub(m_entries, club()), c, m_minGames->value()), c,
                     m_minGames->value());
    if (m_chart->currentKey().isEmpty())
        showDetails(QString());
    else
        showDetails(m_chart->currentKey());
    QSettings s;
    s.setValue(QStringLiteral("ranking/criterion"), int(c));
    s.setValue(QStringLiteral("ranking/club"), club());
    s.setValue(QStringLiteral("ranking/minGames"), m_minGames->value());
}

void RankingDialog::showDetails(const QString &key)
{
    const ranking::Row *row = nullptr;
    for (const ranking::Row &r : m_chart->rows())
        if (r.entry.key() == key)
            row = &r;
    if (!row) {
        m_picture->clear();
        m_details->setText(m_entries.isEmpty() ? tr("No players yet.") : QString());
        m_history->setEntry(ranking::Entry());
        return;
    }
    const ranking::Entry &e = row->entry;
    const int size = mobile::isPhone() ? 64 : 96;
    const players::Profile p = e.origin.isEmpty() ? players::get(e.id) : players::Profile();
    m_picture->setPixmap(p.isValid() ? players::picture(p, size, devicePixelRatioF())
                                     : players::defaultPicture(size, devicePixelRatioF()));

    QStringList lines;
    QString head = QStringLiteral("<b>%1</b>").arg(e.name.toHtmlEscaped());
    if (e.active)
        head += QStringLiteral(" &nbsp;<i>%1</i>").arg(tr("(logged in)"));
    lines << head;
    QStringList place;
    if (!e.club.trimmed().isEmpty())
        place << e.club.toHtmlEscaped();
    if (!e.city.trimmed().isEmpty())
        place << e.city.toHtmlEscaped();
    if (!place.isEmpty())
        lines << place.join(QStringLiteral(", "));
    lines << players::levelName(players::Level(e.level));
    lines << (row->ranked ? tr("Rank %1 by %2 (%3)")
                                .arg(row->rank)
                                .arg(ranking::criterionName(criterion()), ranking::valueText(criterion(), row->value))
                          : tr("Not ranked by %1").arg(ranking::criterionName(criterion())));
    lines << tr("mbChess rating: %1 (start %2, %n rated game(s))", nullptr, e.ratedGames).arg(e.rating).arg(e.startRating);
    lines << tr("Elo/DWZ: %1").arg(e.officialElo > 0 ? QString::number(e.officialElo) : tr("none"));
    const ranking::Results &vp = e.vsPlayers;
    lines << (vp.games() > 0 ? tr("Against players: %1 of %2 points (%3 %), %4 won, %5 drawn, %6 lost")
                                   .arg(pointsText(vp.points()))
                                   .arg(vp.games())
                                   .arg(qRound(vp.percent()))
                                   .arg(vp.wins)
                                   .arg(vp.draws)
                                   .arg(vp.losses)
                             : tr("Against players: no games yet"));
    const ranking::Results &vc = e.vsComputer;
    lines << (vc.games() > 0 ? tr("Against the computer: %1 of %2 points (%3 %)")
                                   .arg(pointsText(vc.points()))
                                   .arg(vc.games())
                                   .arg(qRound(vc.percent()))
                             : tr("Against the computer: no games yet"));
    m_details->setText(lines.join(QStringLiteral("<br>")));
    m_history->setEntry(e);
}

QString RankingDialog::title() const
{
    QString t = tr("Ranking list: %1").arg(ranking::criterionName(criterion()));
    return t;
}

QString RankingDialog::subtitle() const
{
    QStringList parts;
    parts << (club().isEmpty() ? tr("All players") : club() == ranking::noClubKey() ? tr("Without a club") : club());
    if (ranking::needsGames(criterion()) && m_minGames->value() > 1)
        parts << tr("at least %n game(s)", nullptr, m_minGames->value());
    parts << uiLocale().toString(QDate::currentDate(), QLocale::LongFormat);
    return parts.join(QStringLiteral(" · "));
}

void RankingDialog::save()
{
    QSettings s;
    const QString dir = s.value(QStringLiteral("files/lastDir"), QDir::homePath()).toString();
    const QString pngFilter = tr("PNG pictures (*.png)");
    const QString pdfFilter = tr("PDF documents (*.pdf)");
    QString filter = s.value(QStringLiteral("ranking/saveFormat")).toString() == QLatin1String("pdf") ? pdfFilter : pngFilter;
    const QString base = tr("ranking") + QLatin1Char('-') + QDate::currentDate().toString(Qt::ISODate);
    QString file = QFileDialog::getSaveFileName(this, tr("Save the ranking list"),
                                                QDir(dir).filePath(base + (filter == pdfFilter ? QStringLiteral(".pdf")
                                                                                               : QStringLiteral(".png"))),
                                                pngFilter + QStringLiteral(";;") + pdfFilter, &filter);
    if (file.isEmpty())
        return;
    const bool pdf = file.endsWith(QLatin1String(".pdf"), Qt::CaseInsensitive)
        || (filter == pdfFilter && !file.endsWith(QLatin1String(".png"), Qt::CaseInsensitive));
    if (pdf && !file.endsWith(QLatin1String(".pdf"), Qt::CaseInsensitive))
        file += QLatin1String(".pdf");
    if (!pdf && !file.endsWith(QLatin1String(".png"), Qt::CaseInsensitive))
        file += QLatin1String(".png");
    s.setValue(QStringLiteral("files/lastDir"), QFileInfo(file).absolutePath());
    s.setValue(QStringLiteral("ranking/saveFormat"), pdf ? QStringLiteral("pdf") : QStringLiteral("png"));

    const QImage img = m_chart->renderImage(title(), subtitle(), 900, 2.0);
    bool ok = false;
    if (pdf) {
        QPdfWriter writer(file);
        writer.setCreator(QStringLiteral("mbChess"));
        writer.setTitle(title());
        writer.setPageLayout(QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Portrait, QMarginsF(15, 15, 15, 15),
                                         QPageLayout::Millimeter));
        writer.setResolution(300);
        QPainter p;
        if (p.begin(&writer)) {
            const QRect page(QPoint(0, 0), writer.pageLayout().paintRectPixels(writer.resolution()).size());
            // the picture over the width of the page; a long list goes on to further pages
            const double scale = double(page.width()) / img.width();
            const int sliceH = int(page.height() / scale);
            for (int y = 0; y < img.height(); y += sliceH) {
                if (y > 0)
                    writer.newPage();
                const QImage slice = img.copy(0, y, img.width(), qMin(sliceH, img.height() - y));
                p.drawImage(QRectF(0, 0, page.width(), slice.height() * scale), slice);
            }
            ok = p.end();
        }
    } else {
        ok = img.save(file, "PNG");
    }
    if (!ok)
        QMessageBox::warning(this, tr("Save the ranking list"),
                             tr("Could not write %1.").arg(QDir::toNativeSeparators(file)));
}
