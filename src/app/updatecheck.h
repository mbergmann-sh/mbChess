// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - looks on the download page (MBCHESS_BETA_URL in common.pri) whether there is a
// newer version: at most once a day at start (if switched on) and on request from the
// Help menu. The page's version.php reports the newest version per system.
#pragma once

#include <QString>

class QWidget;

namespace updatecheck {

bool isAvailable();                 // false: this build has no download address
bool checkAtStartup();              // setting "update/check" (default on)
void setCheckAtStartup(bool on);

// At start: silent unless a newer version is there (each version is reported once).
void checkQuietly(QWidget *parent);
// From the menu: always says what came out.
void checkNow(QWidget *parent);

// "0.1.51" newer than "0.1.50"? (for the tests)
bool isNewer(const QString &remote, const QString &local);

} // namespace updatecheck
