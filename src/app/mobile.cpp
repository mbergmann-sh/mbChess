// SPDX-License-Identifier: GPL-3.0-or-later
#include "mobile.h"

#include <QAbstractScrollArea>
#include <QApplication>
#include <QDialog>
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
    static void fit(QWidget *w)
    {
        QScreen *screen = w->screen() ? w->screen() : QGuiApplication::primaryScreen();
        if (!screen)
            return;
        const QRect avail = screen->availableGeometry();
        const bool box = qobject_cast<QMessageBox *>(w) != nullptr;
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
