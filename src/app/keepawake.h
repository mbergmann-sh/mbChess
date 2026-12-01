// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

// Keeps the device awake while mbChess plays (a game against the computer or over the
// network, a benchmark): the screen does not switch off, the computer does not go to sleep.
//   Android: FLAG_KEEP_SCREEN_ON on the window (no extra permission)
//   Windows: SetThreadExecutionState
//   macOS:   an IOKit power assertion
//   Linux:   org.freedesktop.ScreenSaver / org.gnome.SessionManager Inhibit over D-Bus
namespace keepawake {

// Turns it on or off; calling it again with the same value does nothing.
void set(bool on, const QString &reason);
bool isOn();

// The user's option (menu View), default on.
bool enabled();
void setEnabled(bool on);

} // namespace keepawake
