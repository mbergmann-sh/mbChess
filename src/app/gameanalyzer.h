// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - game analysis at the push of a button: an engine looks at every position of
// the main line for a fixed time, mbChess compares the move played with the engine's best
// move and marks inaccuracies (?!), mistakes (?) and blunders (??) by the drop in winning
// chances (as lichess does), adds the better move as comment and variation, stores the
// scores for the evaluation graph and sums up both sides (errors, average loss, accuracy).
// Positions in the Syzygy tables are judged by the tables (exact).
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

    explicit GameAnalyzer(QObject *parent = nullptr);
    ~GameAnalyzer() override;

    // Analyses the main line of this game. The game must stay alive until finished().
    void start(const mbc::Game &game, const GameAnalysisSettings &settings);
    void cancel();
    bool isRunning() const { return m_running; }
    int positionCount() const { return m_positions.size(); }

    // Writes scores, marks, comments and variations into the game (main line nodes as in
    // start()). Returns the summary per colour (0 White, 1 Black).
    void apply(mbc::Game *game, const QString &pieceLetters, SideSummary summary[2]) const;

    // Winning chances -1 .. +1 for centipawns (lichess formula) or a mate score.
    static double chances(const mbc::Evaluation &e);
    static bool isAnalysisComment(const QString &comment);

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
    QSpinBox *m_threads = nullptr;
    class QLabel *m_estimate = nullptr;
    int m_plies = 0;
};
