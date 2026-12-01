// SPDX-License-Identifier: GPL-3.0-or-later
#include "mobile.h"

#include <QAbstractScrollArea>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLayout>
#include <QScrollArea>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGuiApplication>
#include <QMessageBox>
#include <QScreen>
#include <QScroller>
#include <QStyleHints>
#include <QTimer>

namespace mobile {

namespace {

QByteArray mode()
{
    return qgetenv("MBCHESS_MOBILE").toLower();
}

// Dialogs larger than the screen get the screen; on a phone every bigger dialog does.
class TouchFilter : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::Show && watched->isWidgetType()) {
            auto *w = static_cast<QWidget *>(watched);
#ifdef Q_OS_ANDROID
            if (auto *area = qobject_cast<QAbstractScrollArea *>(w)) {
                if (!area->property("mbcScroller").toBool()) {
                    area->setProperty("mbcScroller", true);
                    QScroller::grabGesture(area->viewport(), QScroller::TouchGesture);
                }
            }
#endif
            if (w->isWindow() && qobject_cast<QDialog *>(w))
                QTimer::singleShot(0, w, [w] { fit(w); });
        }
        return QObject::eventFilter(watched, event);
    }

private:
    // Phone in portrait: a dialog wider than the screen first gets its long labels
    // wrapped; if it still does not fit, its content goes into a scroll area.
    static void narrow(QWidget *w, const QRect &avail)
    {
        if (w->property("mbcNarrowed").toBool() || !w->layout())
            return;
        w->setProperty("mbcNarrowed", true);
        const auto fits = [w, &avail] {
            const QSize m = w->minimumSizeHint();
            return m.width() <= avail.width() && m.height() <= avail.height();
        };
        if (fits())
            return;
        const auto labels = w->findChildren<QLabel *>();
        for (QLabel *l : labels) {
            if (!l->wordWrap() && l->text().size() > 30)
                l->setWordWrap(true);
        }
        w->layout()->activate();
        if (fits())
            return;
        QLayout *content = w->layout();
        // OK/Cancel stay below the scroll area, always reachable
        QDialogButtonBox *buttons = w->findChild<QDialogButtonBox *>(QString(), Qt::FindDirectChildrenOnly);
        if (buttons && content->indexOf(buttons) >= 0)
            content->removeWidget(buttons);
        else
            buttons = nullptr;
        auto *inner = new QWidget;
        inner->setLayout(content); // takes the layout and its widgets from the dialog
        auto *area = new QScrollArea(w);
        area->setFrameShape(QFrame::NoFrame);
        area->setWidgetResizable(true);
        area->setWidget(inner);
        QScroller::grabGesture(area->viewport(), QScroller::TouchGesture);
        auto *outer = new QVBoxLayout(w);
        outer->setContentsMargins(0, 0, 0, 0);
        outer->addWidget(area, 1);
        if (buttons) {
            auto *row = new QHBoxLayout;
            row->setContentsMargins(8, 4, 8, 8);
            row->addWidget(buttons);
            outer->addLayout(row);
        }
        w->setMinimumSize(0, 0);
        w->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
    }

    static void fit(QWidget *w)
    {
        QScreen *screen = w->screen() ? w->screen() : QGuiApplication::primaryScreen();
        if (!screen)
            return;
        const QRect avail = screen->availableGeometry();
        const bool box = qobject_cast<QMessageBox *>(w) != nullptr;
        if (!box && isPhone())
            narrow(w, avail);
        // Big dialogs take the whole screen (there are no window frames to move them);
        // on a phone already from three quarters, on a tablet from half the screen.
        const int num = isPhone() ? 3 : 2, den = isPhone() ? 4 : 2;
        if (!box && (w->width() > avail.width() * num / den || w->height() > avail.height() * num / den)) {
            w->setGeometry(avail);
            return;
        }
        QSize s = w->size().boundedTo(avail.size());
        if (s != w->size())
            w->resize(s);
        const QRect frame = w->frameGeometry();
        if (!avail.contains(frame)) {
            QRect r(QPoint(), s);
            r.moveCenter(avail.center());
            w->move(r.topLeft());
        }
    }
};

} // namespace

bool isMobile()
{
#ifdef Q_OS_ANDROID
    return true;
#else
    return !mode().isEmpty();
#endif
}

bool isPhone()
{
#ifndef Q_OS_ANDROID
    if (!mode().isEmpty())
        return mode() == "phone";
#endif
    if (!isMobile())
        return false;
    const QScreen *screen = QGuiApplication::primaryScreen();
    if (!screen)
        return true;
    const QSize s = screen->size(); // logical pixels = dp on Android
    return qMin(s.width(), s.height()) < 600;
}

void setupApplication(QApplication &app)
{
    if (!isMobile())
        return;
    // fingers wobble: a tap on the board must not become a drag
    app.styleHints()->setStartDragDistance(qMax(app.styleHints()->startDragDistance(), 18));
    app.installEventFilter(new TouchFilter(&app));
#ifdef Q_OS_ANDROID
    // Closing a popup or a full-screen dialog must never end the app; the main window
    // quits by itself when it is closed (MainWindow::closeEvent).
    app.setQuitOnLastWindowClosed(false);
    QObject::connect(&app, &QCoreApplication::aboutToQuit, [] { qWarning("mbChess: aboutToQuit"); });
#endif
}

} // namespace mobile
