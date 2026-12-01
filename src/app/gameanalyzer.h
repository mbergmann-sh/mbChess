// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - game analysis at the push of a button: an engine looks at every position of
// the main line for a fixed time, mbChess compares the move played with the engine's best
// move and marks inaccuracies (?!), mistakes (?) and blunders (??) by the drop in winning
// chances (as lichess does), adds the better move as comment and variation, stores the
// scores for the evaluation graph and sums up both sides (errors, average loss, accuracy).
// Positions in the Syzygy tables are judged by the tables (exact).
// As Fritz does, the remarks explain the mistake (mate allowed or missed, material lost or
// missed, how the position changed), show the better move and the refutation as coloured
// arrows, and strong only-moves get a "!". The remarks are marked (analysiscomment.h), so
// the move list colours them and a new analysis replaces them.
#pragma once

#include "enginemanager.h"

#include <chesscore/game.h>
#include <engine/uciengine.h>

#include <QDialog>
#include <QObject>
#include <QPointer>
#include <QVector>

class QCheckBox;
class QComboBox;
class QSpinBox;

struct GameAnalysisSettings
{
    QString enginePath;
    int msPerMove = 1000;
    int threads = 1;
    int hashMb = 128;
    bool white = true;            // annotate White's moves
    bool black = true;            // annotate Black's moves
    bool variations = true;       // the better move (engine line) as a variation
    bool replaceMarks = true;     // remove old ?, ?!, ?? marks and analysis comments first
    bool explain = true;          // explanations, refutation and arrows (else only "Better was ...")
    bool goodMoves = true;        // mark strong only-moves with "!" (needs a second engine line)

    static GameAnalysisSettings load();
    void save() const;
};

class GameAnalyzer : public QObject
{
    Q_OBJECT
public:
    struct PositionResult
    {
        bool done = false;
        mbc::Evaluation eval;     // White's view, invalid for game end positions
        double chances = 0;       // White's winning chances -1 .. +1
        QStringList pv;           // engine line (UCI), first move = best move
        mbc::Evaluation eval2;    // second best line (MultiPV 2), White's view
        QStringList pv2;
        int tbWdl = 99;           // Syzygy result for the side to move (99: not in the tables)
    };

    struct SideSummary
    {
        int moves = 0;
        int inaccuracies = 0;
        int mistakes = 0;
        int blunders = 0;
        double averageLoss = 0;   // centipawns per move
        double accuracy = 0;      // percent
    };

    // A marked move, for the report after the analysis.
    struct Finding
    {
        mbc::Game::NodeId node = -1;        // the move
        mbc::Game::NodeId variation = -1;   // first move of the better line, -1: none
        int nag = 0;                        // 1 !, 6 ?!, 2 ?, 4 ??
        mbc::Color side = mbc::White;
        QString move;                       // "16...Lg4??"
        QString text;                       // the remark, without commands
    };

    explicit GameAnalyzer(QObject *parent = nullptr);
    ~GameAnalyzer() override;

    // Analyses the main line of this game. The game must stay alive until finished().
    void start(const mbc::Game &game, const GameAnalysisSettings &settings);
    void cancel();
    bool isRunning() const { return m_running; }
    int positionCount() const { return m_positions.size(); }

    // Writes scores, marks, comments and variations into the game (main line nodes as in
    // start()). Returns the summary per colour (0 White, 1 Black).
    // The marked moves go to *findings (if given), in the order of the game.
    void apply(mbc::Game *game, const QString &pieceLetters, SideSummary summary[2],
               QVector<Finding> *findings = nullptr) const;
    QString engineName() const { return m_entry.name; }
    const GameAnalysisSettings &settings() const { return m_settings; }

    // Winning chances -1 .. +1 for centipawns (lichess formula) or a mate score.
    static double chances(const mbc::Evaluation &e);

signals:
    void progress(int index, int total, mbc::Game::NodeId node); // position index being analysed
    void finished(bool cancelled);
    void errorOccurred(const QString &message);

private:
    void onOptionsKnown();
    void onReady();
    void onInfo(const mbc::engine::SearchInfo &info);
    void onBestMove(const QString &move);
    void next();
    void finish(bool cancelled);
    QString explainError(const mbc::Position &pos, mbc::Move played, const PositionResult &before,
                         const PositionResult &after, int nag, const QString &verdict, const QString &letters,
                         QString *arrows) const;
    QString explainGood(const mbc::Position &pos, const PositionResult &before, const QString &letters) const;

    GameAnalysisSettings m_settings;
    EngineEntry m_entry;
    QPointer<mbc::engine::UciEngine> m_engine;
    mbc::Position m_start;
    QStringList m_moves;                 // main line, UCI
    QVector<mbc::Game::NodeId> m_nodes;  // node of each position: root, after move 1, ...
    QVector<mbc::Position> m_positions;
    QVector<PositionResult> m_results;
    int m_index = -1;
    bool m_running = false;
    bool m_ready = false;
    mbc::engine::SearchInfo m_lastInfo;
    bool m_haveInfo = false;
    mbc::engine::SearchInfo m_lastInfo2;  // second line
    bool m_haveInfo2 = false;
};

// Settings before the analysis starts.
class GameAnalysisDialog : public QDialog
{
    Q_OBJECT
public:
    GameAnalysisDialog(const QString &defaultEngine, int plies, QWidget *parent = nullptr);
    GameAnalysisSettings settings() const;

private:
    void updateEstimate();

    QVector<EngineEntry> m_engines;
    QComboBox *m_engine = nullptr;
    QSpinBox *m_seconds = nullptr;
    QComboBox *m_sides = nullptr;
    QCheckBox *m_variations = nullptr;
    QCheckBox *m_replace = nullptr;
    QCheckBox *m_explain = nullptr;
    QCheckBox *m_good = nullptr;
    QSpinBox *m_threads = nullptr;
    class QLabel *m_estimate = nullptr;
    int m_plies = 0;
};

// After the analysis: the summary per side and the marked moves with their explanations,
// in the colours of the move list. A click on a move shows it in the main window,
// "Replay" opens the alternative on a board of its own.
class GameAnalysisReport : public QDialog
{
    Q_OBJECT
public:
    GameAnalysisReport(const QString &title, const QString &summaryHtml,
                       const QVector<GameAnalyzer::Finding> &findings, QWidget *parent = nullptr);

signals:
    void nodeRequested(mbc::Game::NodeId node);
    void replayRequested(mbc::Game::NodeId node);

private:
    void fill();

    QVector<GameAnalyzer::Finding> m_findings;
    class QTextBrowser *m_list = nullptr;
    QComboBox *m_filter = nullptr;
};
