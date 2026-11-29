// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - switches the UI language (German / English) at runtime.
#pragma once

#include <QObject>
#include <QTranslator>

class LanguageManager : public QObject
{
    Q_OBJECT
public:
    explicit LanguageManager(QObject *parent = nullptr);

    // "de" or "en". An empty string picks the system language (German if it is German, else English).
    void setLanguage(const QString &code);
    QString language() const { return m_language; }

    // Piece letters K, Q, R, B, N in the current language ("KDTLS" in German).
    QString pieceLetters() const;

    // The language chosen in the menu ("de", "en"), empty for "system language".
    static QString savedLanguage();
    // The language the program actually shows: the saved one, otherwise the system's
    // ("de" if the first preferred UI language of the system is German, else "en").
    static QString activeLanguage();
    static QString systemLanguage();

private:
    QTranslator m_appTranslator;
    QTranslator m_qtTranslator;
    QString m_language;
};
