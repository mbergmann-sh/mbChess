// SPDX-License-Identifier: GPL-3.0-or-later
#include "openingexplorer.h"
#include "fontutil.h"

#include "datafolders.h"
#include "tablebases.h"

#include <chesscore/notation.h>
#include <syzygy/syzygytb.h>

#include <QComboBox>
#include <QDir>
#include <QEvent>
#include <QFileDialog>
#include <QDateTime>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPainter>
#include <QSettings>
#include <QStyledItemDelegate>
#include <QThread>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>

using namespace mbc;

namespace {

constexpr int StatsRole = Qt::UserRole + 1;   // "white|draws|black" for the bar
constexpr int MoveRole = Qt::UserRole + 2;    // index into the move list

// White / draw / black as a bar with the percentages
class ResultBarDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const QStringList parts = index.data(StatsRole).toString().split(QLatin1Char('|'));
        if (parts.size() != 3) {
            QStyledItemDelegate::paint(p, option, index);
            return;
        }
        const double w = parts.at(0).toDouble(), d = parts.at(1).toDouble(), b = parts.at(2).toDouble();
        const double sum = w + d + b;
        if (sum <= 0)
            return;
        const QRectF r = QRectF(option.rect).adjusted(2, 3, -2, -3);
        const double ww = r.width() * w / sum, dw = r.width() * d / sum;
        const QRectF rw(r.left(), r.top(), ww, r.height());
        const QRectF rd(r.left() + ww, r.top(), dw, r.height());
        const QRectF rb(r.left() + ww + dw, r.top(), r.width() - ww - dw, r.height());
        p->save();
        p->setPen(Qt::NoPen);
        p->fillRect(rw, QColor(238, 238, 238));
        p->fillRect(rd, QColor(150, 150, 150));
        p->fillRect(rb, QColor(40, 40, 40));
        QFont f = option.font;
        fontutil::scale(f, 0.85);
        p->setFont(f);
        auto label = [p](const QRectF &rect, double share, const QColor &color) {
            if (rect.width() < 26)
                return;
            p->setPen(color);
            p->drawText(rect, Qt::AlignCenter, QStringLiteral("%1%").arg(qRound(share * 100)));
        };
        label(rw, w / sum, Qt::black);
        label(rd, d / sum, Qt::white);
        label(rb, b / sum, Qt::white);
        p->setPen(QColor(120, 120, 120));
        p->setBrush(Qt::NoBrush);
        p->drawRect(r);
        p->restore();
    }
};

class NumberItem : public QTreeWidgetItem
{
public:
    using QTreeWidgetItem::QTreeWidgetItem;
    bool operator<(const QTreeWidgetItem &other) const override
    {
        const int col = treeWidget() ? treeWidget()->sortColumn() : 0;
        const QVariant a = data(col, Qt::UserRole), b = other.data(col, Qt::UserRole);
        if (a.isValid() && b.isValid())
            return a.toDouble() < b.toDouble();
        return text(col) < other.text(col);
    }
};

} // namespace

OpeningExplorer::OpeningExplorer(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    auto *row = new QHBoxLayout;
    m_source = new QComboBox(this);
    m_source->addItems({ QString(), QString(), QString() });
    row->addWidget(m_source, 1);
    layout->addLayout(row);
    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    layout->addWidget(m_status);
    m_moves = new QTreeWidget(this);
    m_moves->setRootIsDecorated(false);
    m_moves->setAlternatingRowColors(true);
    m_moves->setUniformRowHeights(true);
    m_moves->setColumnCount(5);
    m_moves->setItemDelegateForColumn(2, new ResultBarDelegate(m_moves));
    m_moves->header()->setStretchLastSection(false);
    m_moves->header()->setSectionResizeMode(2, QHeaderView::Stretch);
    layout->addWidget(m_moves, 1);

    m_ownFile = QSettings().value(QStringLiteral("explorer/file")).toString();
    m_source->setCurrentIndex(qBound(0, QSettings().value(QStringLiteral("explorer/source"), 0).toInt(), 2));
    connect(m_source, qOverload<int>(&QComboBox::activated), this, [this] { sourceChanged(); });
    connect(m_moves, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *item) {
        const QVariant v = item ? item->data(0, MoveRole) : QVariant();
        if (!v.isValid())
            return;
        for (const Move m : m_pos.legalMoves())
            if (toUci(m) == v.toString()) {
                emit moveChosen(m);
                return;
            }
    });
    connect(m_moves, &QTreeWidget::itemClicked, m_moves, &QTreeWidget::itemActivated);

    m_progressTimer = new QTimer(this);
    m_progressTimer->setInterval(300);
    connect(m_progressTimer, &QTimer::timeout, this, [this] {
        if (m_building && m_percent)
            m_status->setText(tr("Building the opening tree... %1 %").arg(m_percent->load()));
    });
    retranslateUi();
}

OpeningExplorer::~OpeningExplorer()
{
    cancelBuild();
}

void OpeningExplorer::retranslateUi()
{
    m_source->setItemText(OpenDatabase, tr("Open game database"));
    m_source->setItemText(ChessbooksFolder, tr("All databases in the folder Chessbooks"));
    m_source->setItemText(OwnFile, m_ownFile.isEmpty() ? tr("Choose a PGN file...")
                                                       : tr("File: %1").arg(QFileInfo(m_ownFile).fileName()));
    m_moves->setHeaderLabels({ tr("Move"), tr("Games"), tr("White / draw / Black"), tr("Avg. Elo"), tr("Last") });
    refresh();
}

void OpeningExplorer::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange)
        retranslateUi();
    QWidget::changeEvent(event);
}

void OpeningExplorer::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    rebuild(); // builds the tree the first time it is shown
    refresh();
}

void OpeningExplorer::setOpenDatabase(const QString &fileName)
{
    m_openDatabase = fileName;
    if (m_source->currentIndex() == OpenDatabase && isVisible())
        rebuild();
    refresh();
}

void OpeningExplorer::setPosition(const Position &pos, const QString &pieceLetters)
{
    m_pos = pos;
    m_letters = pieceLetters;
    if (isVisible())
        refresh();
}

void OpeningExplorer::sourceChanged()
{
    if (m_source->currentIndex() == OwnFile) {
        QSettings s;
        const QString dir = m_ownFile.isEmpty() ? s.value(QStringLiteral("files/lastDir"), QDir::homePath()).toString()
                                                : QFileInfo(m_ownFile).absolutePath();
        const QString file = QFileDialog::getOpenFileName(this, tr("Opening tree from a game database"), dir,
                                                          tr("PGN files (*.pgn)"));
        if (!file.isEmpty()) {
            m_ownFile = file;
            s.setValue(QStringLiteral("explorer/file"), file);
        }
        retranslateUi();
    }
    QSettings().setValue(QStringLiteral("explorer/source"), m_source->currentIndex());
    rebuild();
    refresh();
}

QStringList OpeningExplorer::sourceFiles() const
{
    switch (m_source->currentIndex()) {
    case OpenDatabase:
        return m_openDatabase.isEmpty() ? QStringList() : QStringList{ m_openDatabase };
    case ChessbooksFolder: {
        QStringList files;
        const QDir dir(datafolders::chessbooksFolder());
        for (const QString &f : dir.entryList({ QStringLiteral("*.pgn"), QStringLiteral("*.PGN") }, QDir::Files, QDir::Name))
            files << dir.filePath(f);
        return files;
    }
    default:
        return m_ownFile.isEmpty() ? QStringList() : QStringList{ m_ownFile };
    }
}

void OpeningExplorer::cancelBuild()
{
    if (m_cancel)
        m_cancel->store(true);
    if (m_thread) {
        m_thread->wait();
        delete m_thread;
        m_thread = nullptr;
    }
    m_building = false;
    m_progressTimer->stop();
}

void OpeningExplorer::rebuild()
{
    const QStringList files = sourceFiles();
    QString key;
    for (const QString &f : files) {
        const QFileInfo fi(f);
        key += f + QLatin1Char('|') + QString::number(fi.size()) + QLatin1Char('|')
            + QString::number(fi.lastModified().toMSecsSinceEpoch()) + QLatin1Char(';');
    }
    if (key == m_builtKey)
        return;
    cancelBuild();
    m_builtKey = key;
    m_tree.reset();
    if (files.isEmpty())
        return;
    auto tree = std::make_shared<book::OpeningTree>();
    auto cancel = std::make_shared<std::atomic<bool>>(false);
    auto percent = std::make_shared<std::atomic<int>>(0);
    m_cancel = cancel;
    m_percent = percent;
    m_building = true;
    m_progressTimer->start();
    qint64 total = 0;
    for (const QString &f : files)
        total += QFileInfo(f).size();
    m_thread = QThread::create([tree, cancel, percent, files, total] {
        qint64 done = 0;
        for (const QString &f : files) {
            const qint64 size = QFileInfo(f).size();
            tree->addPgnFile(f, nullptr, [&](qint64 pos, qint64) {
                percent->store(total > 0 ? int((done + pos) * 100 / total) : 0);
                return !cancel->load();
            });
            done += size;
            if (cancel->load())
                return;
        }
    });
    connect(m_thread, &QThread::finished, this, [this, tree, cancel] {
        if (cancel->load())
            return;
        m_building = false;
        m_progressTimer->stop();
        m_tree = tree;
        refresh();
    });
    m_thread->start(QThread::LowPriority);
    refresh();
}

void OpeningExplorer::refresh()
{
    m_moves->clear();
    if (!isVisible())
        return;
    if (m_pos.kingSquare(White) == NoSquare) {
        m_status->setText(tr("No opening tree during a game (as with the engine analysis)."));
        return;
    }
    // Syzygy: exact results of every move
    QVector<syzygy::MoveResult> tb;
    int wdl = 0;
    if (syzygy::canProbe(m_pos) && syzygy::probeRoot(m_pos, &tb, &wdl) && !tb.isEmpty()) {
        m_status->setText(tr("<b>Endgame tablebase:</b> %1").arg(tablebases::syzygyText(m_pos)));
        for (const syzygy::MoveResult &r : tb) {
            auto *item = new NumberItem(m_moves);
            item->setText(0, localizeSan(toSan(m_pos, r.move), m_letters));
            item->setData(0, MoveRole, toUci(r.move));
            QString text;
            switch (r.wdl) {
            case syzygy::Win: text = tr("wins"); break;
            case syzygy::CursedWin: text = tr("wins, but 50-move draw"); break;
            case syzygy::Draw: text = tr("draw"); break;
            case syzygy::BlessedLoss: text = tr("loses, but 50-move draw"); break;
            default: text = tr("loses"); break;
            }
            item->setText(2, text);
            const QColor color = r.wdl >= 2 ? QColor(0, 140, 0) : (r.wdl <= -2 ? QColor(200, 0, 0) : QColor(120, 120, 120));
            item->setForeground(2, color);
            if (r.dtz > 0 && r.wdl != 0)
                item->setText(1, tr("DTZ %1").arg(r.dtz));
        }
        m_moves->resizeColumnToContents(0);
        return;
    }
    const QStringList files = sourceFiles();
    if (files.isEmpty()) {
        m_status->setText(m_source->currentIndex() == OpenDatabase
                              ? tr("No game database is open (File > Open a PGN file with several games).")
                              : m_source->currentIndex() == ChessbooksFolder
                                    ? tr("The folder Chessbooks contains no PGN files.")
                                    : tr("Choose a PGN file above."));
        return;
    }
    if (m_building) {
        m_status->setText(tr("Building the opening tree... %1 %").arg(m_percent ? m_percent->load() : 0));
        return;
    }
    if (!m_tree)
        return;
    if (m_pos.isChess960()) {
        m_status->setText(tr("The opening tree knows only normal chess."));
        return;
    }
    const QVector<book::TreeMove> moves = m_tree->moves(m_pos);
    int games = 0;
    for (const book::TreeMove &t : moves)
        games += t.games;
    if (moves.isEmpty()) {
        m_status->setText(tr("%n game(s) in the tree; this position is not in it (the tree holds the first %1 moves).",
                             nullptr, m_tree->gameCount())
                              .arg(m_tree->maxPly() / 2));
        return;
    }
    m_status->setText(tr("%n game(s) reached this position.", nullptr, games));
    for (const book::TreeMove &t : moves) {
        auto *item = new NumberItem(m_moves);
        item->setText(0, localizeSan(toSan(m_pos, t.move), m_letters));
        item->setData(0, MoveRole, toUci(t.move));
        item->setText(1, QStringLiteral("%1 (%2 %)").arg(t.games).arg(qRound(100.0 * t.games / qMax(1, games))));
        item->setData(1, Qt::UserRole, t.games);
        item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
        item->setData(2, StatsRole, QStringLiteral("%1|%2|%3").arg(t.whiteWins).arg(t.draws).arg(t.blackWins));
        item->setToolTip(2, tr("White won %1, draws %2, Black won %3").arg(t.whiteWins).arg(t.draws).arg(t.blackWins));
        if (t.averageElo > 0)
            item->setText(3, QString::number(t.averageElo));
        item->setTextAlignment(3, Qt::AlignRight | Qt::AlignVCenter);
        if (t.lastYear > 0)
            item->setText(4, QString::number(t.lastYear));
    }
    for (int c : { 0, 1, 3, 4 })
        m_moves->resizeColumnToContents(c);
    m_moves->header()->resizeSection(2, qMax(m_moves->header()->sectionSize(2), 140));
}
