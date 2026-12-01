// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - "Ranking list of the players" (menus File and Play): the players as a bar
// chart, ranked by one criterion (mbChess rating, progress, Elo/DWZ, points and
// percentage against other players, games, percentage against the computer), filtered
// by club. Below the chart the selected player with the history of the rating as a line
// chart. The chart can be saved as PNG picture or PDF page.
// The data comes from ranking.h (collect()), so players of other computers can be added
// there later without changing this window.
#pragma once

#include "ranking.h"

#include <QDialog>
#include <QHash>
#include <QPixmap>
#include <QWidget>

class QComboBox;
class QLabel;
class QSpinBox;

// The bars: one row per player (rank, picture, name and club, bar, value)
class RankingChart : public QWidget
{
    Q_OBJECT
public:
    explicit RankingChart(QWidget *parent = nullptr);

    void setRows(const QVector<ranking::Row> &rows, ranking::Criterion criterion, int minGames);
    const QVector<ranking::Row> &rows() const { return m_rows; }
    QString currentKey() const;
    void setCurrentKey(const QString &key);

    // The chart with a title on a white background (for PNG and PDF); width in pixels
    QImage renderImage(const QString &title, const QString &subtitle, int width, qreal dpr = 2.0) const;

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void currentChanged(const QString &key);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    bool event(QEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    struct Colors
    {
        QColor background, text, dim, grid, bar, negative, win, draw, loss, selection, gold, silver, bronze;
    };
    Colors colors(bool forPrint) const;
    int rowHeight() const;
    int headerHeight() const;
    int rowAt(int y) const;
    QString toolTipFor(int row) const;
    QString missingText(const ranking::Row &row) const;
    void paintChart(QPainter &p, int width, int top, const Colors &c, bool interactive) const;
    QPixmap pictureFor(const ranking::Entry &e, int size, qreal dpr) const;

    QVector<ranking::Row> m_rows;
    ranking::Criterion m_criterion = ranking::Criterion::Rating;
    int m_minGames = 1;
    int m_current = -1;
    mutable QHash<QString, QPixmap> m_pictures;
};

// The history of a player's mbChess rating
class RatingHistoryChart : public QWidget
{
    Q_OBJECT
public:
    explicit RatingHistoryChart(QWidget *parent = nullptr);
    void setEntry(const ranking::Entry &entry);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    ranking::Entry m_entry;
};

class RankingDialog : public QDialog
{
    Q_OBJECT
public:
    explicit RankingDialog(QWidget *parent = nullptr);

signals:
    void managePlayersRequested();

private:
    void reload();          // collect the entries again (players changed)
    void updateChart();     // criterion, club or minimum changed
    void showDetails(const QString &key);
    void save();
    ranking::Criterion criterion() const;
    QString club() const;
    QString title() const;
    QString subtitle() const;

    QVector<ranking::Entry> m_entries;
    QComboBox *m_criterion;
    QComboBox *m_club;
    QSpinBox *m_minGames;
    QLabel *m_minLabel;
    QLabel *m_description;
    RankingChart *m_chart;
    QLabel *m_picture;
    QLabel *m_details;
    RatingHistoryChart *m_history;
};
