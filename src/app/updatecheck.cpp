// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - looks on the download page whether there is a newer version.
#include "updatecheck.h"

#include "betaexpiry.h"
#include "languagemanager.h"

#include <QApplication>
#include <QDate>
#include <QDesktopServices>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QUrl>
#include <QVersionNumber>

#ifndef MBCHESS_VERSION
#define MBCHESS_VERSION "0.0.0"
#endif

namespace updatecheck {

namespace {

const char *platformName()
{
#if defined(Q_OS_ANDROID)
    return "android";
#elif defined(Q_OS_WIN)
    return "windows";
#elif defined(Q_OS_MACOS)
    return "macos";
#elif defined(Q_PROCESSOR_ARM_64)
    return "raspberry";   // Linux on 64-bit ARM: the page's own Raspberry Pi section
#else
    return "linux";
#endif
}

// The page itself (for the browser) and its version.php
QString pageUrl()
{
    QString url = beta::downloadUrl().trimmed();
    if (url.endsWith(QLatin1String("/index.php")))
        url.chop(int(qstrlen("index.php")));
    return url;
}

QUrl versionUrl()
{
    QString url = pageUrl();
    if (!url.endsWith(QLatin1Char('/')))
        url += QLatin1Char('/');
    return QUrl(url + QLatin1String("version.php"));
}

void showNewer(QWidget *parent, const QString &version, const QString &date)
{
    QMessageBox box(QMessageBox::Information, QApplication::translate("UpdateCheck", "New version"),
                    QApplication::translate("UpdateCheck", "mbChess %1 is available (you have %2).")
                        .arg(version, QStringLiteral(MBCHESS_VERSION)),
                    QMessageBox::NoButton, parent);
    if (!date.isEmpty()) {
        const QDate d = QDate::fromString(date, Qt::ISODate);
        box.setInformativeText(QApplication::translate("UpdateCheck", "Published on %1.")
                                   .arg(QLocale(LanguageManager::activeLanguage() == QLatin1String("de") ? QLocale::German : QLocale::English).toString(d, QLocale::ShortFormat)));
    }
    QPushButton *open = box.addButton(QApplication::translate("UpdateCheck", "Open the download page"),
                                      QMessageBox::AcceptRole);
    box.addButton(QApplication::translate("UpdateCheck", "Later"), QMessageBox::RejectRole);
    box.exec();
    if (box.clickedButton() == open)
        QDesktopServices::openUrl(QUrl(pageUrl()));
}

void run(QWidget *parent, bool quiet)
{
    auto *nam = new QNetworkAccessManager(parent);
    QNetworkRequest request(versionUrl());
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("mbChess/" MBCHESS_VERSION));
    request.setTransferTimeout(15000);
    QNetworkReply *reply = nam->get(request);
    QPointer<QWidget> guard(parent);
    QObject::connect(reply, &QNetworkReply::finished, nam, [=] {
        reply->deleteLater();
        nam->deleteLater();
        if (!guard)
            return;
        const QString title = QApplication::translate("UpdateCheck", "Check for updates");
        if (reply->error() != QNetworkReply::NoError) {
            if (!quiet)
                QMessageBox::warning(parent, title,
                                     QApplication::translate("UpdateCheck", "The download page could not be reached:\n%1")
                                         .arg(reply->errorString()));
            return;
        }
        const QJsonObject platforms = QJsonDocument::fromJson(reply->readAll())
                                          .object().value(QLatin1String("platforms")).toObject();
        QJsonObject p = platforms.value(QLatin1String(platformName())).toObject();
        // pages from before the Raspberry Pi section had the Pi packages under "linux"
        if (p.value(QLatin1String("version")).toString().isEmpty() && qstrcmp(platformName(), "raspberry") == 0)
            p = platforms.value(QLatin1String("linux")).toObject();
        const QString version = p.value(QLatin1String("version")).toString();
        const QString date = p.value(QLatin1String("date")).toString();
        QSettings s;
        s.setValue(QStringLiteral("update/lastCheck"), QDate::currentDate());
        if (version.isEmpty()) {
            if (!quiet)
                QMessageBox::information(parent, title,
                                         QApplication::translate("UpdateCheck", "The download page has no version "
                                                                                "for this system yet."));
            return;
        }
        if (!isNewer(version, QStringLiteral(MBCHESS_VERSION))) {
            if (!quiet)
                QMessageBox::information(parent, title,
                                         QApplication::translate("UpdateCheck", "mbChess %1 is the newest version.")
                                             .arg(QStringLiteral(MBCHESS_VERSION)));
            return;
        }
        if (quiet && s.value(QStringLiteral("update/reported")).toString() == version)
            return; // already said at an earlier start
        s.setValue(QStringLiteral("update/reported"), version);
        showNewer(parent, version, date);
    });
}

} // namespace

bool isAvailable() { return !beta::downloadUrl().trimmed().isEmpty(); }

bool checkAtStartup() { return QSettings().value(QStringLiteral("update/check"), true).toBool(); }

void setCheckAtStartup(bool on) { QSettings().setValue(QStringLiteral("update/check"), on); }

void checkQuietly(QWidget *parent)
{
    if (!isAvailable() || !checkAtStartup())
        return;
    if (QSettings().value(QStringLiteral("update/lastCheck")).toDate() == QDate::currentDate())
        return; // once a day is enough
    run(parent, true);
}

void checkNow(QWidget *parent)
{
    if (!isAvailable()) {
        QMessageBox::information(parent, QApplication::translate("UpdateCheck", "Check for updates"),
                                 QApplication::translate("UpdateCheck", "This build has no download address "
                                                                        "(MBCHESS_BETA_URL in common.pri)."));
        return;
    }
    run(parent, false);
}

bool isNewer(const QString &remote, const QString &local)
{
    // x.y.z, test versions with a suffix: 1.0.0-beta1 < 1.0.0-beta2 < 1.0.0-rc1 < 1.0.0-rc2 < 1.0.0
    const auto number = [](const QString &v) { return QVersionNumber::fromString(v.section(QLatin1Char('-'), 0, 0)); };
    if (const int c = QVersionNumber::compare(number(remote), number(local)))
        return c > 0;
    const auto suffixRank = [](const QString &v) -> qint64 {
        const QString s = v.section(QLatin1Char('-'), 1).trimmed();
        if (s.isEmpty())
            return Q_INT64_C(1) << 40; // the final version is newer than all its betas
        QString digits;
        for (QChar ch : s)
            if (ch.isDigit())
                digits += ch;
        // a release candidate comes after every beta of the same x.y.z
        const qint64 rc = s.startsWith(QLatin1String("rc"), Qt::CaseInsensitive) ? Q_INT64_C(1) << 30 : 0;
        return rc + digits.toLongLong();
    };
    return suffixRank(remote) > suffixRank(local);
}

} // namespace updatecheck
