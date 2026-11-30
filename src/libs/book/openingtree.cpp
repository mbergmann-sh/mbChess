// SPDX-License-Identifier: GPL-3.0-or-later
#include "openingtree.h"

#include <chesscore/notation.h>

#include <QFile>

#include <algorithm>
#include <cctype>

namespace mbc::book {

quint16 OpeningTree::encode(Move m)
{
    return quint16(m.from() | m.to() << 6 | (m.isPromotion() ? int(m.promotion()) : 0) << 12);
}

quint64 OpeningTree::key(quint64 positionHash, quint16 move)
{
    quint64 z = positionHash + (quint64(move) + 1) * 0x9E3779B97F4A7C15ULL; // splitmix64 step
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

void OpeningTree::clear()
{
    m_tree.clear();
    m_games = 0;
}

bool OpeningTree::addPgnFile(const QString &path, QString *error, const std::function<bool(qint64, qint64)> &progress)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = f.errorString();
        return false;
    }
    const qint64 size = f.size();
    int lines = 0;
    while (!f.atEnd()) {
        addLine(f.readLine());
        if (progress && ++lines % 4096 == 0 && !progress(f.pos(), size))
            return false;
    }
    finishGame();
    if (progress)
        progress(size, size);
    return true;
}

void OpeningTree::addPgnText(const QByteArray &text)
{
    for (const QByteArray &line : text.split('\n'))
        addLine(line);
    finishGame();
}

void OpeningTree::finishGame()
{
    if ((m_inMoves || !m_moves.isEmpty()) && !m_fen && !m_moves.isEmpty()) {
        int result = -1; // 0 white, 1 draw, 2 black, -1 unknown (e.g. repertoire files with "*")
        if (m_result == "1-0")
            result = 0;
        else if (m_result == "1/2-1/2")
            result = 1;
        else if (m_result == "0-1")
            result = 2;
        {
            ++m_games;
            for (int i = 0; i < m_moves.size(); ++i) {
                Stat *s = &m_tree[key(m_moves.at(i).first, m_moves.at(i).second)];
                ++s->games;
                if (result == 0)
                    ++s->white;
                else if (result == 1)
                    ++s->draws;
                else if (result == 2)
                    ++s->black;
                const int elo = i % 2 == 0 ? m_whiteElo : m_blackElo;
                if (elo > 0) {
                    s->eloSum += quint32(elo);
                    ++s->eloCount;
                }
                s->lastYear = quint16(qMax(int(s->lastYear), m_year));
            }
        }
    }
    m_inMoves = false;
    m_inComment = false;
    m_variationDepth = 0;
    m_fen = false;
    m_result.clear();
    m_whiteElo = m_blackElo = m_year = 0;
    m_moves.clear();
    m_pos = Position::startPosition();
    m_broken = false;
}

void OpeningTree::addLine(const QByteArray &raw)
{
    const QByteArray line = raw.trimmed();
    if (!m_inComment && line.startsWith('[')) {
        if (m_inMoves)
            finishGame(); // a game without result token
        auto value = [&line] {
            const int a = line.indexOf('"'), b = line.lastIndexOf('"');
            return a >= 0 && b > a ? line.mid(a + 1, b - a - 1) : QByteArray();
        };
        if (line.startsWith("[Result "))
            m_result = value();
        else if (line.startsWith("[FEN "))
            m_fen = true;
        else if (line.startsWith("[WhiteElo "))
            m_whiteElo = value().toInt();
        else if (line.startsWith("[BlackElo "))
            m_blackElo = value().toInt();
        else if (line.startsWith("[Date "))
            m_year = value().left(4).toInt();
        return;
    }
    if (line.isEmpty() || line.startsWith('%'))
        return;
    m_inMoves = true;
    if (m_moves.size() >= m_maxPly && !m_inComment && m_variationDepth == 0) {
        if (line.endsWith("1-0") || line.endsWith("0-1") || line.endsWith("1/2-1/2") || line.endsWith('*')) {
            const int sp = line.lastIndexOf(' ');
            if (m_result.isEmpty())
                m_result = line.mid(sp + 1);
            finishGame();
        }
        return;
    }
    int i = 0;
    const int n = line.size();
    while (i < n) {
        const char c = line.at(i);
        if (m_inComment) {
            if (c == '}')
                m_inComment = false;
            ++i;
            continue;
        }
        if (c == '{') { m_inComment = true; ++i; continue; }
        if (c == ';') break;
        if (c == '(') { ++m_variationDepth; ++i; continue; }
        if (c == ')') { if (m_variationDepth > 0) --m_variationDepth; ++i; continue; }
        if (c == ' ' || c == '\t' || c == '\r') { ++i; continue; }
        int j = i;
        while (j < n && line.at(j) != ' ' && line.at(j) != '{' && line.at(j) != '(' && line.at(j) != ')'
               && line.at(j) != ';' && line.at(j) != '\t')
            ++j;
        QByteArray token = line.mid(i, j - i);
        i = j;
        if (m_variationDepth > 0)
            continue;
        if (token == "1-0" || token == "0-1" || token == "1/2-1/2" || token == "*") {
            if (m_result.isEmpty())
                m_result = token;
            finishGame();
            continue;
        }
        if (token.startsWith('$'))
            continue;
        int k = 0;
        while (k < token.size() && (std::isdigit(uchar(token.at(k))) || token.at(k) == '.'))
            ++k;
        if (k > 0 && k < token.size() && token.at(k - 1) == '.')
            token = token.mid(k);
        else if (k == token.size())
            continue;
        if (m_broken || m_fen || m_moves.size() >= m_maxPly)
            continue;
        const Move m = parseSan(m_pos, QString::fromLatin1(token));
        if (m.isNull()) {
            m_broken = true;
            continue;
        }
        m_moves.append({ m_pos.hash(), encode(m) });
        m_pos.makeMove(m);
    }
}

QVector<TreeMove> OpeningTree::moves(const Position &pos) const
{
    QVector<TreeMove> out;
    if (m_tree.isEmpty())
        return out;
    const quint64 h = pos.hash();
    for (const Move m : pos.legalMoves()) {
        const auto it = m_tree.constFind(key(h, encode(m)));
        if (it == m_tree.constEnd())
            continue;
        const Stat &s = it.value();
        TreeMove t;
        t.move = m;
        t.games = s.games;
        t.whiteWins = s.white;
        t.draws = s.draws;
        t.blackWins = s.black;
        t.averageElo = s.eloCount ? int(s.eloSum / s.eloCount) : 0;
        t.lastYear = s.lastYear;
        out.append(t);
    }
    std::stable_sort(out.begin(), out.end(), [](const TreeMove &a, const TreeMove &b) { return a.games > b.games; });
    return out;
}

int OpeningTree::gamesThrough(const Position &pos) const
{
    int n = 0;
    for (const TreeMove &t : moves(pos))
        n += t.games;
    return n;
}

} // namespace mbc::book
