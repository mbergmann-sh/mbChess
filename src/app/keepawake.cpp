// SPDX-License-Identifier: GPL-3.0-or-later
#include "keepawake.h"

#include <QSettings>

#if defined(Q_OS_ANDROID)
#include <QJniObject>
#include <QtCore/qcoreapplication_platform.h>
#elif defined(Q_OS_WIN)
#include <windows.h>
#elif defined(Q_OS_MACOS)
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/pwr_mgt/IOPMLib.h>
#elif defined(MBCHESS_HAVE_DBUS)
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#endif

namespace keepawake {

namespace {

bool g_on = false;

#if defined(Q_OS_MACOS)
IOPMAssertionID g_assertion = 0;
#elif defined(MBCHESS_HAVE_DBUS) && !defined(Q_OS_ANDROID)
uint g_screenSaverCookie = 0;
uint g_gnomeCookie = 0;
#endif

void platformSet(bool on, const QString &reason)
{
#if defined(Q_OS_ANDROID)
    Q_UNUSED(reason)
    // window flags may only be changed on Android's UI thread
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([on] {
        QJniObject activity = QNativeInterface::QAndroidApplication::context();
        if (!activity.isValid())
            return;
        QJniObject window = activity.callObjectMethod("getWindow", "()Landroid/view/Window;");
        if (!window.isValid())
            return;
        const jint keepScreenOn = 0x00000080; // WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON
        if (on)
            window.callMethod<void>("addFlags", "(I)V", keepScreenOn);
        else
            window.callMethod<void>("clearFlags", "(I)V", keepScreenOn);
    });
#elif defined(Q_OS_WIN)
    Q_UNUSED(reason)
    SetThreadExecutionState(on ? (ES_CONTINUOUS | ES_SYSTEM_REQUIRED | ES_DISPLAY_REQUIRED) : ES_CONTINUOUS);
#elif defined(Q_OS_MACOS)
    if (on && !g_assertion) {
        const CFStringRef name = CFStringCreateWithCharacters(
            kCFAllocatorDefault, reinterpret_cast<const UniChar *>(reason.utf16()), reason.size());
        IOPMAssertionCreateWithName(kIOPMAssertionTypePreventUserIdleDisplaySleep, kIOPMAssertionLevelOn, name,
                                    &g_assertion);
        CFRelease(name);
    } else if (!on && g_assertion) {
        IOPMAssertionRelease(g_assertion);
        g_assertion = 0;
    }
#elif defined(MBCHESS_HAVE_DBUS)
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return;
    QDBusInterface screenSaver(QStringLiteral("org.freedesktop.ScreenSaver"), QStringLiteral("/org/freedesktop/ScreenSaver"),
                               QStringLiteral("org.freedesktop.ScreenSaver"), bus);
    QDBusInterface gnome(QStringLiteral("org.gnome.SessionManager"), QStringLiteral("/org/gnome/SessionManager"),
                         QStringLiteral("org.gnome.SessionManager"), bus);
    if (on) {
        if (!g_screenSaverCookie && screenSaver.isValid()) {
            const QDBusReply<uint> r = screenSaver.call(QStringLiteral("Inhibit"), QStringLiteral("mbChess"), reason);
            if (r.isValid())
                g_screenSaverCookie = r.value();
        }
        if (!g_gnomeCookie && gnome.isValid()) {
            // flags 4 | 8: no suspend, no idle (screen blanking)
            const QDBusReply<uint> r = gnome.call(QStringLiteral("Inhibit"), QStringLiteral("mbChess"), uint(0), reason, uint(4 | 8));
            if (r.isValid())
                g_gnomeCookie = r.value();
        }
    } else {
        if (g_screenSaverCookie && screenSaver.isValid())
            screenSaver.call(QStringLiteral("UnInhibit"), g_screenSaverCookie);
        if (g_gnomeCookie && gnome.isValid())
            gnome.call(QStringLiteral("Uninhibit"), g_gnomeCookie);
        g_screenSaverCookie = g_gnomeCookie = 0;
    }
#else
    Q_UNUSED(on)
    Q_UNUSED(reason)
#endif
}

} // namespace

void set(bool on, const QString &reason)
{
    if (on == g_on)
        return;
    g_on = on;
    platformSet(on, reason);
}

bool isOn() { return g_on; }

bool enabled() { return QSettings().value(QStringLiteral("ui/keepAwake"), true).toBool(); }

void setEnabled(bool on) { QSettings().setValue(QStringLiteral("ui/keepAwake"), on); }

} // namespace keepawake
