// SPDX-License-Identifier: GPL-3.0-or-later
#include "guitheme.h"
#include "mobile.h"

#include <QApplication>
#include <QFile>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QProxyStyle>
#include <QStyleOption>
#include <QStyle>
#include <QStyleFactory>
#include <QSvgRenderer>

namespace guitheme {

namespace {

QString g_current = defaultId();

// Width of the bars between the panels (dock separators, splitter handles). On a touch
// screen a finger must hit them: much wider there.
int separatorExtent(int styleValue)
{
    return qMax(mobile::isMobile() ? 14 : 6, styleValue);
}

// System design on a touch screen: the native style with finger-sized separators
class TouchStyle : public QProxyStyle
{
public:
    explicit TouchStyle(QStyle *base) : QProxyStyle(base) {}
    int pixelMetric(PixelMetric pm, const QStyleOption *opt, const QWidget *w) const override
    {
        if (pm == PM_SplitterWidth || pm == PM_DockWidgetSeparatorExtent)
            return separatorExtent(QProxyStyle::pixelMetric(pm, opt, w));
        return QProxyStyle::pixelMetric(pm, opt, w);
    }
};
QString g_nativeStyle;   // the style Qt chose at start-up

// The dark design, taken from AmigaED 4 ("Visual Studio Code Dark"): the colours of
// VS Code's "Dark+".
QPalette darkPalette()
{
    QPalette p;
    p.setColor(QPalette::Window, QColor(0x25, 0x25, 0x26));
    p.setColor(QPalette::WindowText, QColor(0xcc, 0xcc, 0xcc));
    p.setColor(QPalette::Base, QColor(0x1e, 0x1e, 0x1e));
    p.setColor(QPalette::AlternateBase, QColor(0x2d, 0x2d, 0x2d));
    p.setColor(QPalette::ToolTipBase, QColor(0x25, 0x25, 0x26));
    p.setColor(QPalette::ToolTipText, QColor(0xcc, 0xcc, 0xcc));
    p.setColor(QPalette::Text, QColor(0xd4, 0xd4, 0xd4));
    p.setColor(QPalette::Button, QColor(0x3c, 0x3c, 0x3c));
    p.setColor(QPalette::ButtonText, QColor(0xcc, 0xcc, 0xcc));
    p.setColor(QPalette::BrightText, QColor(0xf4, 0x84, 0x71));
    p.setColor(QPalette::Link, QColor(0x37, 0x94, 0xff));
    p.setColor(QPalette::LinkVisited, QColor(0xb1, 0x80, 0xd7));
    p.setColor(QPalette::Highlight, QColor(0x09, 0x47, 0x71));
    p.setColor(QPalette::HighlightedText, QColor(0xff, 0xff, 0xff));
    p.setColor(QPalette::PlaceholderText, QColor(0x80, 0x80, 0x80));
    p.setColor(QPalette::Mid, QColor(0x3c, 0x3c, 0x3c));
    p.setColor(QPalette::Disabled, QPalette::WindowText, QColor(0x6a, 0x6a, 0x6a));
    p.setColor(QPalette::Disabled, QPalette::Text, QColor(0x6a, 0x6a, 0x6a));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x6a, 0x6a, 0x6a));
    p.setColor(QPalette::Disabled, QPalette::Highlight, QColor(0x3c, 0x3c, 0x3c));
    p.setColor(QPalette::Disabled, QPalette::HighlightedText, QColor(0x6a, 0x6a, 0x6a));
    return p;
}

const char *const kDarkStyleSheet =
    "QStatusBar { background-color: #2f2f30; color: #cccccc; border-top: 1px solid #3c3c3c; }"
    "QStatusBar::item { border: none; }"
    "QStatusBar QLabel { color: #cccccc; }"
    "QMenuBar { background-color: #3c3c3c; color: #cccccc; }"
    "QMenuBar::item { background-color: #3c3c3c; color: #cccccc; }"
    "QMenuBar::item:selected, QMenuBar::item:pressed { background-color: #094771; color: #ffffff; }"
    "QMenu { background-color: #252526; color: #cccccc; border: 1px solid #454545; }"
    "QMenu::item:selected { background-color: #094771; color: #ffffff; }"
    "QMenu::item:disabled { color: #6a6a6a; }"
    "QToolBar { background-color: #333333; border: none; spacing: 2px; }"
    "QDockWidget::title { background-color: #333333; padding: 3px; }";


// Fusion draws the boxes of check boxes and radio buttons and the grips of splitters
// with colours derived from the window colour; on the dark palette they almost
// disappear. This style paints them with clearly visible borders (VS Code colours).
class DarkStyle : public QProxyStyle
{
public:
    DarkStyle() : QProxyStyle(QStyleFactory::create(QStringLiteral("Fusion"))) {}

    void drawPrimitive(PrimitiveElement pe, const QStyleOption *opt, QPainter *p,
                       const QWidget *w) const override
    {
        switch (pe) {
        case PE_IndicatorCheckBox:
        case PE_IndicatorItemViewItemCheck:
            drawCheckBox(opt, p);
            return;
        case PE_IndicatorRadioButton:
            drawRadioButton(opt, p);
            return;
        case PE_IndicatorDockWidgetResizeHandle:
            drawGrip(opt, p, !(opt->state & State_Horizontal));
            return;
        default:
            break;
        }
        QProxyStyle::drawPrimitive(pe, opt, p, w);
    }

    void drawControl(ControlElement ce, const QStyleOption *opt, QPainter *p,
                     const QWidget *w) const override
    {
        if (ce == CE_Splitter) {
            // State_Horizontal: the handle of a horizontal splitter (a vertical bar).
            drawGrip(opt, p, opt->state & State_Horizontal);
            return;
        }
        QProxyStyle::drawControl(ce, opt, p, w);
    }

    int pixelMetric(PixelMetric pm, const QStyleOption *opt, const QWidget *w) const override
    {
        if (pm == PM_SplitterWidth || pm == PM_DockWidgetSeparatorExtent)
            return separatorExtent(QProxyStyle::pixelMetric(pm, opt, w));
        return QProxyStyle::pixelMetric(pm, opt, w);
    }

private:
    static QColor borderColor(const QStyleOption *opt)
    {
        if (!(opt->state & State_Enabled))
            return QColor(0x5a, 0x5a, 0x5a);
        if (opt->state & (State_MouseOver | State_HasFocus))
            return QColor(0x37, 0x94, 0xff);
        return QColor(0xa0, 0xa0, 0xa0);
    }

    static QRectF indicatorRect(const QStyleOption *opt)
    {
        const QRect r = opt->rect;
        const int side = qMin(r.width(), r.height());
        QRectF box(0, 0, side, side);
        box.moveCenter(QRectF(r).center());
        return box.adjusted(0.5, 0.5, -0.5, -0.5);
    }

    static void drawCheckBox(const QStyleOption *opt, QPainter *p)
    {
        const bool enabled = opt->state & State_Enabled;
        const bool on = opt->state & State_On;
        const bool partial = opt->state & State_NoChange;
        const QRectF box = indicatorRect(opt);
        p->save();
        p->setRenderHint(QPainter::Antialiasing, true);
        QColor fill = QColor(0x31, 0x31, 0x31);
        if ((on || partial) && enabled)
            fill = QColor(0x0e, 0x63, 0x9c);
        if (opt->state & State_Sunken)
            fill = fill.lighter(130);
        p->setPen(QPen(borderColor(opt), 1.2));
        p->setBrush(fill);
        p->drawRoundedRect(box, 2, 2);
        const QColor mark = enabled ? QColor(0xff, 0xff, 0xff) : QColor(0x8a, 0x8a, 0x8a);
        const qreal s = box.width();
        if (on) {
            QPen pen(mark, qMax<qreal>(1.6, s / 7.0));
            pen.setCapStyle(Qt::RoundCap);
            pen.setJoinStyle(Qt::RoundJoin);
            p->setPen(pen);
            p->setBrush(Qt::NoBrush);
            const QPointF o = box.topLeft();
            QPolygonF tick;
            tick << o + QPointF(s * 0.22, s * 0.52) << o + QPointF(s * 0.42, s * 0.72)
                 << o + QPointF(s * 0.78, s * 0.30);
            p->drawPolyline(tick);
        } else if (partial) {
            p->setPen(Qt::NoPen);
            p->setBrush(mark);
            p->drawRect(QRectF(box.left() + s * 0.25, box.center().y() - s * 0.08,
                               s * 0.5, s * 0.16));
        }
        p->restore();
    }

    static void drawRadioButton(const QStyleOption *opt, QPainter *p)
    {
        const bool enabled = opt->state & State_Enabled;
        const QRectF box = indicatorRect(opt);
        p->save();
        p->setRenderHint(QPainter::Antialiasing, true);
        QColor fill = QColor(0x31, 0x31, 0x31);
        if (opt->state & State_Sunken)
            fill = fill.lighter(130);
        p->setPen(QPen(borderColor(opt), 1.2));
        p->setBrush(fill);
        p->drawEllipse(box);
        if (opt->state & State_On) {
            const qreal d = box.width() * 0.5;
            QRectF dot(0, 0, d, d);
            dot.moveCenter(box.center());
            p->setPen(Qt::NoPen);
            p->setBrush(enabled ? QColor(0x37, 0x94, 0xff) : QColor(0x8a, 0x8a, 0x8a));
            p->drawEllipse(dot);
        }
        p->restore();
    }

    // A splitter or dock separator: a slightly lighter bar with a row of dots in the
    // middle; blue while the mouse is over it. verticalBar: the bar runs top to bottom.
    static void drawGrip(const QStyleOption *opt, QPainter *p, bool verticalBar)
    {
        const QRect r = opt->rect;
        const bool hover = opt->state & (State_MouseOver | State_Sunken);
        p->save();
        p->fillRect(r, hover ? QColor(0x00, 0x7a, 0xcc) : QColor(0x3a, 0x3a, 0x3c));
        p->setRenderHint(QPainter::Antialiasing, true);
        p->setPen(Qt::NoPen);
        p->setBrush(hover ? QColor(0xff, 0xff, 0xff) : QColor(0xb0, 0xb0, 0xb0));
        const QPointF c = QRectF(r).center();
        const qreal dot = qMin<qreal>(3.0, (verticalBar ? r.width() : r.height()) * 0.6);
        for (int i = -2; i <= 2; ++i) {
            const QPointF at = verticalBar ? QPointF(c.x(), c.y() + i * 6) : QPointF(c.x() + i * 6, c.y());
            p->drawEllipse(at, dot / 2, dot / 2);
        }
        p->restore();
    }
};

} // namespace

QStringList ids()
{
    return { QStringLiteral("system"), QStringLiteral("dark") };
}

QString current()
{
    return g_current;
}

void apply(const QString &id)
{
    if (g_nativeStyle.isEmpty() && QApplication::style())
        g_nativeStyle = QApplication::style()->objectName();
    g_current = id == QLatin1String("vscode-dark") ? QStringLiteral("dark") // name of a test version
                                                    : ids().contains(id) ? id : defaultId();

    if (g_current == QLatin1String("system")) {
        QStyle *native = QStyleFactory::create(g_nativeStyle);
        if (mobile::isMobile() && native)
            QApplication::setStyle(new TouchStyle(native));
        else
            QApplication::setStyle(native);
        if (QApplication::style())
            QApplication::setPalette(QApplication::style()->standardPalette());
        qApp->setStyleSheet(QString());
        return;
    }
    // Fusion is the only style that follows a custom palette on every platform;
    // DarkStyle makes its check boxes, radio buttons and splitter grips visible.
    QApplication::setStyle(new DarkStyle);
    QApplication::setPalette(darkPalette());
    qApp->setStyleSheet(QLatin1String(kDarkStyleSheet));
}

bool isDark()
{
    return QApplication::palette().color(QPalette::Window).lightness() < 110;
}

QIcon toolbarIcon(const QString &name)
{
    QFile f(QStringLiteral(":/icons/toolbar/%1.svg").arg(name));
    if (!f.open(QIODevice::ReadOnly))
        return QIcon();
    QByteArray svg = f.readAll();
    if (isDark())
        svg.replace("#34495e", "#d6dde4"); // the dark slate of the icons, light on dark themes
    QSvgRenderer renderer(svg);
    QIcon icon;
    for (int size : { 16, 24, 32, 48, 64 }) {
        QPixmap pm(size, size);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        renderer.render(&p, QRectF(0, 0, size, size));
        p.end();
        icon.addPixmap(pm);
    }
    return icon;
}

} // namespace guitheme
