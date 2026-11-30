// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - the window "Explanation" (Training > Openings > Explain and play through):
// the comment of the current move of a repertoire, shown large while the player steps
// through the opening on the board, with a button to practise it right away.
#pragma once

#include <QWidget>

class QLabel;
class QPushButton;
class QTextBrowser;

class OpeningExplainer : public QWidget
{
    Q_OBJECT
public:
    explicit OpeningExplainer(QWidget *parent = nullptr);

    void setOpening(const QString &name);
    // the moves up to here (e.g. "1. e4 e5 2. Nc3") and the explanation of the last one
    void setPosition(const QString &moves, const QString &text, bool atStart, bool atEnd);
    void setEnded(); // another game is on the board
    void retranslate();

signals:
    void practiseRequested();
    void backRequested();
    void forwardRequested();

private:
    QLabel *m_title;
    QLabel *m_moves;
    QTextBrowser *m_text;
    QPushButton *m_back;
    QPushButton *m_forward;
    QPushButton *m_practise;
    QString m_name;
};
