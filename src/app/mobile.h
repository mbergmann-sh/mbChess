// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - touch screens (Android phones and tablets): what differs from the desktop.
// On Android these are always on. On the desktop they can be tried out with the
// environment variable MBCHESS_MOBILE=phone or MBCHESS_MOBILE=tablet (no touch gestures
// there, only the layout).
#pragma once

class QApplication;

namespace mobile {

// Touch layout: docks that cannot be dragged around, board on top in portrait.
bool isMobile();
// A small screen (shorter side under 600 dp): the menus go behind one menu button.
bool isPhone();
// Touch helpers for the whole program: kinetic scrolling in lists and texts, dialogs
// that fit on the screen, a larger drag distance (a tap is not a drag).
void setupApplication(QApplication &app);

} // namespace mobile
