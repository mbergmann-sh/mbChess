// SPDX-License-Identifier: GPL-3.0-or-later
#include "fics.h"

#include <chesscore/notation.h>

#include <QRegularExpression>
#include <QTcpSocket>
#include <QTimer>

namespace mbc::net {

namespace {

bool samePlacement(const Position &a, const Position &b)
{
    if (a.sideToMove() != b.sideToMove())
        return false;
    for (int sq = 0; sq < 64; ++sq)
        if (a.pieceAt(sq) != b.pieceAt(sq))
            return false;
    return true;
}

// half moves played, from move number and side to move
int plyOf(const Style12 &s)
{
    return (qMax(1, s.moveNumber) - 1) * 2 + (s.position.sideToMove() == Black ? 1 : 0);
}

QString stripPrompt(QString line)
{
    static const QString prompt = QStringLiteral("fics% ");
    while (line.startsWith(prompt))
        line = line.mid(prompt.size());
    return line;
}

} // namespace

bool parseStyle12(const QString &line, Style12 *out, bool msTimes)
{
    if (!line.startsWith(QLatin1String("<12> ")))
        return false;
    const QStringList f = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (f.size() < 31)
        return false;
    // ranks 8 .. 1, '-' empty
    QString fen;
    for (int r = 0; r < 8; ++r) {
        const QString &row = f.at(1 + r);
        if (row.size() != 8)
            return false;
        int empty = 0;
        for (const QChar c : row) {
            if (c == QLatin1Char('-')) {
                ++empty;
                continue;
            }
            if (!QStringLiteral("pnbrqkPNBRQK").contains(c))
                return false;
            if (empty)
                fen += QString::number(empty);
            empty = 0;
            fen += c;
        }
        if (empty)
            fen += QString::number(empty);
        if (r < 7)
            fen += QLatin1Char('/');
    }
    const bool whiteToMove = f.at(9) == QLatin1String("W");
    fen += whiteToMove ? QStringLiteral(" w ") : QStringLiteral(" b ");
    QString castling;
    if (f.at(11) == QLatin1String("1")) castling += QLatin1Char('K');
    if (f.at(12) == QLatin1String("1")) castling += QLatin1Char('Q');
    if (f.at(13) == QLatin1String("1")) castling += QLatin1Char('k');
    if (f.at(14) == QLatin1String("1")) castling += QLatin1Char('q');
    fen += castling.isEmpty() ? QStringLiteral("-") : castling;
    const int epFile = f.at(10).toInt();
    if (epFile >= 0 && epFile < 8)
        fen += QStringLiteral(" %1%2").arg(QChar('a' + epFile)).arg(whiteToMove ? 6 : 3);
    else
        fen += QStringLiteral(" -");
    fen += QStringLiteral(" %1 %2").arg(f.at(15).toInt()).arg(qMax(1, f.at(26).toInt()));
    Position pos;
    if (!pos.setFromFen(fen)) {
        // FICS keeps the e.p. file even if no capture is possible: try without it
        QStringList parts = fen.split(QLatin1Char(' '));
        parts[3] = QStringLiteral("-");
        if (!pos.setFromFen(parts.join(QLatin1Char(' '))))
            return false;
    }
    out->position = pos;
    out->gameNumber = f.at(16).toInt();
    out->white = f.at(17);
    out->black = f.at(18);
    out->relation = f.at(19).toInt();
    out->initialMinutes = f.at(20).toInt();
    out->incrementSec = f.at(21).toInt();
    const qint64 unit = msTimes ? 1 : 1000;
    out->whiteMs = f.at(24).toLongLong() * unit;
    out->blackMs = f.at(25).toLongLong() * unit;
    out->moveNumber = f.at(26).toInt();
    out->verboseMove = f.at(27);
    out->prettyMove = f.at(29);
    out->clockTicking = f.size() > 31 ? f.at(31) != QLatin1String("0") : true;
    return true;
}

bool parseSeekInfo(const QString &line, Offer *out)
{
    if (!line.startsWith(QLatin1String("<s> ")))
        return false;
    const QStringList f = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (f.size() < 3)
        return false;
    Offer o;
    o.id = f.at(1);
    QString type;
    for (int i = 2; i < f.size(); ++i) {
        const int eq = f.at(i).indexOf(QLatin1Char('='));
        if (eq < 0)
            continue;
        const QString key = f.at(i).left(eq);
        const QString value = f.at(i).mid(eq + 1);
        if (key == QLatin1String("w"))
            o.player = value;
        else if (key == QLatin1String("rt"))
            o.rating = value.left(value.size() - (value.size() && !value.back().isDigit() ? 1 : 0)).toInt();
        else if (key == QLatin1String("t"))
            o.baseMs = value.toLongLong() * 60000;
        else if (key == QLatin1String("i"))
            o.incrementMs = value.toLongLong() * 1000;
        else if (key == QLatin1String("r"))
            o.rated = value == QLatin1String("r");
        else if (key == QLatin1String("tp"))
            type = value;
        else if (key == QLatin1String("c"))
            o.color = value == QLatin1String("W") ? QStringLiteral("white")
                : value == QLatin1String("B")     ? QStringLiteral("black")
                                                  : QString();
    }
    if (type != QLatin1String("blitz") && type != QLatin1String("lightning") && type != QLatin1String("standard"))
        return false; // variants (wild, suicide, crazyhouse ...) are not for mbChess
    o.kind = type;
    *out = o;
    return true;
}

FicsClient::FicsClient(QObject *parent)
    : Session(parent)
    , m_socket(new QTcpSocket(this))
    , m_keepAlive(new QTimer(this))
{
    connect(m_socket, &QTcpSocket::readyRead, this, &FicsClient::onReadyRead);
    connect(m_socket, &QTcpSocket::connected, this, [this] {
        setState(State::LoggingIn);
        emit message(tr("Connected to %1, logging in ...").arg(m_host), Info);
    });
    connect(m_socket, &QTcpSocket::disconnected, this, [this] {
        m_keepAlive->stop();
        if (inGame())
            finishGame(Result::Unknown, tr("Connection to FICS lost."));
        setState(State::Disconnected);
        emit message(tr("Disconnected from FICS."), Info);
    });
    connect(m_socket, &QAbstractSocket::errorOccurred, this, &FicsClient::onSocketError);
    // FICS logs out after 60 minutes without input: a harmless command now and then
    m_keepAlive->setInterval(50 * 60 * 1000);
    connect(m_keepAlive, &QTimer::timeout, this, [this] { send(QStringLiteral("date")); });
}

FicsClient::~FicsClient()
{
    if (m_socket->state() == QAbstractSocket::ConnectedState) {
        m_socket->write("quit\n");
        m_socket->flush();
    }
}

void FicsClient::connectToServer(const QString &host, quint16 port, const QString &user, const QString &password)
{
    m_host = host;
    m_user = user.trimmed();
    m_password = password;
    m_guest = m_user.isEmpty() || m_user.compare(QLatin1String("guest"), Qt::CaseInsensitive) == 0;
    if (m_guest)
        m_user = QStringLiteral("guest");
    m_loginSent = m_passwordSent = false;
    m_buffer.clear();
    m_telnetRest.clear();
    m_gameNumber = 0;
    m_seeks.clear();
    m_challenges.clear();
    setState(State::Connecting);
    emit message(tr("Connecting to %1:%2 ...").arg(host).arg(port), Info);
    m_socket->connectToHost(host, port);
}

void FicsClient::onSocketError(QAbstractSocket::SocketError error)
{
    if (error == QAbstractSocket::RemoteHostClosedError)
        return; // "disconnected" says it
    emit errorOccurred(tr("FICS: %1").arg(m_socket->errorString()));
    if (m_socket->state() != QAbstractSocket::ConnectedState)
        setState(State::Disconnected);
}

void FicsClient::send(const QString &command)
{
    if (m_socket->state() != QAbstractSocket::ConnectedState)
        return;
    m_socket->write(command.toLatin1() + '\n');
}

void FicsClient::onReadyRead()
{
    QByteArray data = m_socket->readAll();
    // telnet commands (IAC ...): the server switches echo off for the password
    QByteArray clean;
    clean.reserve(data.size());
    data.prepend(m_telnetRest);
    m_telnetRest.clear();
    for (int i = 0; i < data.size(); ++i) {
        const auto c = static_cast<unsigned char>(data.at(i));
        if (c == 0xFF) {
            const auto cmd = i + 1 < data.size() ? static_cast<unsigned char>(data.at(i + 1)) : 0;
            const int len = cmd >= 0xFB && cmd <= 0xFE ? 3 : 2;
            if (i + len > data.size() || cmd == 0) { // the rest comes with the next data
                m_telnetRest = data.mid(i);
                break;
            }
            i += len - 1;
            continue;
        }
        if (c == '\r' || c == 0x07) // bell
            continue;
        clean.append(char(c));
    }
    m_buffer += clean;
    int nl;
    while ((nl = m_buffer.indexOf('\n')) >= 0) {
        const QString line = QString::fromLatin1(m_buffer.left(nl));
        m_buffer.remove(0, nl + 1);
        processLine(line);
    }
    handlePrompt();
}

void FicsClient::handlePrompt()
{
    // prompts without a line end
    const QString rest = stripPrompt(QString::fromLatin1(m_buffer));
    if (state() == State::LoggingIn) {
        if (rest.endsWith(QLatin1String("login: ")) && !m_loginSent) {
            m_loginSent = true;
            m_buffer.clear();
            send(m_user);
        } else if (rest.endsWith(QLatin1String("password: ")) && !m_passwordSent) {
            m_passwordSent = true;
            m_buffer.clear();
            if (m_guest || m_password.isEmpty()) {
                emit errorOccurred(tr("FICS asks for a password for \"%1\".").arg(m_user));
                disconnectFromServer();
                return;
            }
            send(m_password);
        } else if (rest.contains(QLatin1String("Press return to enter")) && rest.trimmed().endsWith(QLatin1Char(':'))) {
            emit message(rest.trimmed(), ServerText);
            m_buffer.clear();
            send(QString());
        }
    }
}

void FicsClient::processLine(const QString &raw)
{
    const QString line = stripPrompt(raw);
    if (line.isEmpty())
        return;

    if (state() == State::LoggingIn || state() == State::Connecting) {
        static const QRegularExpression started(QStringLiteral("Starting FICS session as ([A-Za-z]+)"));
        const QRegularExpressionMatch m = started.match(line);
        if (m.hasMatch()) {
            emit message(line, ServerText);
            afterLogin(m.captured(1));
            return;
        }
        if (line.contains(QLatin1String("Invalid password"))) {
            emit errorOccurred(tr("FICS: wrong password."));
        } else if (line.contains(QLatin1String("login: "))) {
            // a second login prompt: the name was refused
            if (m_loginSent)
                emit errorOccurred(tr("FICS did not accept the name \"%1\".").arg(m_user));
        }
    }

    Style12 s;
    if (line.startsWith(QLatin1String("<12> "))) {
        if (parseStyle12(line, &s))
            handleStyle12(s);
        return;
    }
    if (line.startsWith(QLatin1String("<sc>"))) {
        m_seeks.clear();
        publishOffers();
        return;
    }
    if (line.startsWith(QLatin1String("<sr> "))) {
        const QStringList ids = line.mid(5).split(QLatin1Char(' '), Qt::SkipEmptyParts);
        for (int i = m_seeks.size() - 1; i >= 0; --i)
            if (ids.contains(m_seeks.at(i).id))
                m_seeks.remove(i);
        publishOffers();
        return;
    }
    if (line.startsWith(QLatin1String("<s> "))) {
        Offer o;
        if (parseSeekInfo(line, &o) && o.player != userName()) {
            m_seeks.append(o);
            publishOffers();
        }
        return;
    }
    if (line.startsWith(QLatin1String("<"))
        && (line.startsWith(QLatin1String("<b1>")) || line.startsWith(QLatin1String("<d1>"))))
        return; // other machine lines

    if (line.startsWith(QLatin1Char('{')) && line.contains(QLatin1String("Game "))) {
        emit message(line, ServerText);
        handleGameLine(line);
        return;
    }
    // "Challenge: GuestABCD (----) GuestEFGH (----) unrated blitz 5 0."
    static const QRegularExpression challenge(
        QStringLiteral("^Challenge: (\\w+) \\(\\s*([0-9+\\-]+)[A-Z]?\\)(?: \\[(\\w+)\\])? (\\w+) \\(\\s*[0-9+\\-]+[A-Z]?\\) (rated|unrated) (\\w+) (\\d+) (\\d+)"));
    const QRegularExpressionMatch cm = challenge.match(line);
    if (cm.hasMatch() && cm.captured(1) != userName()) {
        Offer o;
        o.id = cm.captured(1);
        o.player = cm.captured(1);
        o.rating = cm.captured(2).toInt();
        o.color = cm.captured(3);
        o.rated = cm.captured(5) == QLatin1String("rated");
        o.kind = cm.captured(6);
        o.baseMs = cm.captured(7).toLongLong() * 60000;
        o.incrementMs = cm.captured(8).toLongLong() * 1000;
        o.challenge = true;
        for (int i = m_challenges.size() - 1; i >= 0; --i)
            if (m_challenges.at(i).id == o.id)
                m_challenges.remove(i);
        m_challenges.append(o);
        publishOffers();
    }
    static const QRegularExpression withdrawn(QStringLiteral("^(\\w+) (?:withdraws|withdrew) the (?:match offer|challenge)"));
    const QRegularExpressionMatch wm = withdrawn.match(line);
    if (wm.hasMatch()) {
        for (int i = m_challenges.size() - 1; i >= 0; --i)
            if (m_challenges.at(i).id == wm.captured(1))
                m_challenges.remove(i);
        publishOffers();
    }
    if (inGame() && m_pendingOwn && (line.startsWith(QLatin1String("Illegal move")) || line.startsWith(QLatin1String("It is not your move")))
        && m_positions.size() > 1) {
        m_pendingOwn = false;
        m_positions.removeLast();
        QStringList list = moves();
        list.removeLast();
        setMoves(list); // the program takes the move back from the board
    }
    if (inGame() && line.endsWith(QLatin1String(" offers you a draw.")))
        emit drawOffered();
    if (line.startsWith(QLatin1String("Your seek has been posted")))
        emit seeking(true);
    if (line.startsWith(QLatin1String("Your seeks have been removed")) || line.startsWith(QLatin1String("You have no active seeks")))
        emit seeking(false);

    const bool chat = line.contains(QLatin1String(" tells you: ")) || line.contains(QLatin1String(" says: "))
        || line.contains(QLatin1String(" whispers: ")) || line.contains(QLatin1String(" kibitzes: "));
    emit message(line, chat ? Chat : ServerText);
}

void FicsClient::afterLogin(const QString &name)
{
    setUserName(name);
    m_guest = name.startsWith(QLatin1String("Guest")) || m_guest;
    // machine-readable output for mbChess
    for (const char *cmd : { "iset nowrap 1", "iset ms 1", "iset seekinfo 1", "iset seekremove 1",
                             "set style 12", "set bell 0", "set autoflag 1", "set open 1", "set seek 0",
                             "set shout 0", "set cshout 0", "set ptime 0", "set interface mbChess" })
        send(QLatin1String(cmd));
    m_keepAlive->start();
    setState(State::Online);
    emit message(tr("Logged in as %1.").arg(name), Info);
}

void FicsClient::handleGameLine(const QString &line)
{
    // {Game 412 (GuestA vs. GuestB) Creating unrated blitz match.}
    // {Game 412 (GuestA vs. GuestB) GuestB resigns} 1-0
    static const QRegularExpression re(QStringLiteral("^\\{Game (\\d+) \\((\\w+) vs\\. (\\w+)\\) ([^}]*)\\}\\s*(\\S*)"));
    const QRegularExpressionMatch m = re.match(line);
    if (!m.hasMatch())
        return;
    const int number = m.captured(1).toInt();
    const QString text = m.captured(4);
    const bool ours = m.captured(2) == userName() || m.captured(3) == userName();
    if (!ours)
        return;
    if (text.startsWith(QLatin1String("Creating ")) || text.startsWith(QLatin1String("Continuing "))) {
        m_gameNumber = number;
        m_gameRated = text.contains(QLatin1String(" rated "));
        static const QRegularExpression type(QStringLiteral("(?:rated|unrated) (\\w+) match"));
        m_gameType = type.match(text).captured(1);
        m_positions.clear(); // the first style 12 line starts the game
        m_seeks.clear();
        m_challenges.clear();
        publishOffers();
        emit seeking(false);
        return;
    }
    if (number != m_gameNumber || !inGame())
        return;
    const Result r = resultFromString(m.captured(5));
    m_gameNumber = 0;
    finishGame(r, text + QLatin1Char('.'));
}

void FicsClient::handleStyle12(const Style12 &s)
{
    if (s.relation != 1 && s.relation != -1)
        return; // observed or examined games are not played here
    if (m_gameNumber == 0)
        m_gameNumber = s.gameNumber; // a game that was already running at the login
    if (s.gameNumber != m_gameNumber)
        return;
    const bool started = inGame() && !m_positions.isEmpty();
    if (!started) {
        GameStart g;
        g.id = QString::number(s.gameNumber);
        g.white = s.white;
        g.black = s.black;
        const Color toMove = s.position.sideToMove();
        g.localColor = s.relation == 1 ? toMove : ~toMove;
        const QString fen = s.position.toFen();
        g.startFen = fen == QLatin1String(Position::StartFen) ? QString() : fen;
        g.baseMs = qint64(s.initialMinutes) * 60000;
        g.incrementMs = qint64(s.incrementSec) * 1000;
        g.whiteMs = s.whiteMs;
        g.blackMs = s.blackMs;
        g.rated = m_gameRated;
        g.event = QStringLiteral("FICS %1 %2 game").arg(m_gameRated ? QStringLiteral("rated") : QStringLiteral("unrated"),
                                                        m_gameType.isEmpty() ? QStringLiteral("blitz") : m_gameType);
        g.site = m_host;
        m_lastOpponent = g.localColor == White ? s.black : s.white;
        m_positions = { s.position };
        m_startPly = plyOf(s);
        m_pendingOwn = false;
        beginGame(g);
        emit clocksChanged(s.whiteMs, s.blackMs, false);
        return;
    }
    // Our move is on its way and the server sends the board before it once more (refresh,
    // draw offer ...): no takeback, our move stays.
    const int ply = plyOf(s) - m_startPly;
    if (m_pendingOwn && m_positions.size() > 1 && ply == m_positions.size() - 2
        && samePlacement(m_positions.at(m_positions.size() - 2), s.position))
        return;
    m_pendingOwn = false;
    QStringList moves = this->moves();
    if (samePlacement(m_positions.last(), s.position)) {
        // the same position again (refresh)
    } else {
        const Move mv = moveBetween(m_positions.last(), s.position);
        if (!mv.isNull()) {
            m_positions.append(m_positions.last().after(mv));
            moves.append(toUci(mv));
        } else {
            // taken back? Look for the position further back.
            int back = -1;
            if (ply >= 0 && ply < m_positions.size() - 1 && samePlacement(m_positions.at(ply), s.position))
                back = ply; // the same position can occur more than once
            for (int i = int(m_positions.size()) - 2; i >= 0 && back < 0; --i)
                if (samePlacement(m_positions.at(i), s.position)) {
                    back = i;
                }
            if (back < 0) {
                emit message(tr("The game on the server does not fit the moves here any more: starting from "
                                "the server's position."), Error);
                GameStart g = game();
                g.startFen = s.position.toFen();
                g.moves.clear();
                m_positions = { s.position };
                m_startPly = plyOf(s);
                beginGame(g);
                emit clocksChanged(s.whiteMs, s.blackMs, false);
                return;
            }
            m_positions.resize(back + 1);
            moves = moves.mid(0, back);
        }
    }
    setMoves(moves);
    emit clocksChanged(s.whiteMs, s.blackMs, s.clockTicking && moves.size() >= 1);
}

void FicsClient::sendMove(const QString &uci)
{
    if (!inGame() || m_positions.isEmpty())
        return;
    const Position &pos = m_positions.last();
    const Move m = parseUci(pos, uci);
    if (m.isNull())
        return;
    // FICS understands SAN (also for castling and promotions)
    QString san = toSan(pos, m);
    san.remove(QLatin1Char('+'));
    san.remove(QLatin1Char('#'));
    send(san);
    // counted at once; the server's board line confirms it (or "Illegal move" takes it back)
    m_positions.append(pos.after(m));
    m_pendingOwn = true;
    QStringList list = moves();
    list.append(toUci(m));
    setMoves(list);
}

void FicsClient::resign() { send(QStringLiteral("resign")); }
void FicsClient::abort() { send(QStringLiteral("abort")); }
void FicsClient::offerDraw() { send(QStringLiteral("draw")); }
void FicsClient::declineDraw() { send(QStringLiteral("decline draw")); }
void FicsClient::rematch() { send(QStringLiteral("rematch")); }

void FicsClient::flagFell(Color side)
{
    // with "autoflag" the server does it itself; "flag" claims the opponent's time
    if (inGame() && side != game().localColor)
        send(QStringLiteral("flag"));
}

void FicsClient::seek(const SeekParams &p)
{
    const bool rated = p.rated && !m_guest; // guests play unrated only
    QString colorArg;
    if (p.color == QLatin1String("white") || p.color == QLatin1String("black"))
        colorArg = QLatin1Char(' ') + p.color;
    const QString base = QStringLiteral("%1 %2 %3%4").arg(p.minutes).arg(p.incrementSec)
                             .arg(rated ? QStringLiteral("rated") : QStringLiteral("unrated"), colorArg);
    if (!p.opponent.isEmpty()) {
        send(QStringLiteral("match %1 %2").arg(p.opponent.trimmed(), base));
        emit message(tr("Challenge sent to %1.").arg(p.opponent.trimmed()), Info);
    } else {
        send(QStringLiteral("seek ") + base);
    }
}

void FicsClient::cancelSeek()
{
    send(QStringLiteral("unseek"));
    send(QStringLiteral("withdraw all")); // also direct challenges
    emit seeking(false);
}

void FicsClient::acceptOffer(const QString &id)
{
    for (const Offer &o : m_challenges)
        if (o.id == id) {
            send(QStringLiteral("accept ") + id);
            return;
        }
    send(QStringLiteral("play ") + id);
}

void FicsClient::declineOffer(const QString &id)
{
    send(QStringLiteral("decline ") + id);
    for (int i = m_challenges.size() - 1; i >= 0; --i)
        if (m_challenges.at(i).id == id)
            m_challenges.remove(i);
    publishOffers();
}

void FicsClient::publishOffers()
{
    QVector<Offer> all = m_challenges;
    all += m_seeks;
    setOffers(all);
}

void FicsClient::sendText(const QString &text)
{
    const QString t = text.trimmed();
    if (t.isEmpty())
        return;
    emit message(QStringLiteral("> ") + t, Own);
    send(t);
}

void FicsClient::disconnectFromServer()
{
    if (m_socket->state() == QAbstractSocket::ConnectedState) {
        send(QStringLiteral("quit"));
        m_socket->flush();
        m_socket->disconnectFromHost();
    } else {
        m_socket->abort();
        setState(State::Disconnected);
    }
}

} // namespace mbc::net
