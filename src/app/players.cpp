// SPDX-License-Identifier: GPL-3.0-or-later
#include "players.h"

#include "tutor.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QHostInfo>
#include <QImage>
#include <QImageReader>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QSettings>
#include <QStandardPaths>
#include <QStringList>
#include <QSvgRenderer>
#include <QSysInfo>

namespace players {

namespace {

const QString kGroup = QStringLiteral("players");

QString tr(const char *text)
{
    return QCoreApplication::translate("players", text);
}

// Settings that each player has for themselves: swapped when the active player changes
const char *const kOwnSettings[] = { "tutor/enabled", "tutor/level", "engine/elo", "game/timeBaseMs",
                                     "game/timeIncMs" };

QStringList idList()
{
    return QSettings().value(kGroup + QStringLiteral("/list")).toStringList();
}

Profile read(const QString &id)
{
    QSettings s;
    Profile p;
    if (!idList().contains(id))
        return p;
    s.beginGroup(kGroup + QLatin1Char('/') + id);
    p.id = id;
    p.firstName = s.value(QStringLiteral("firstName")).toString();
    p.lastName = s.value(QStringLiteral("lastName")).toString();
    p.city = s.value(QStringLiteral("city")).toString();
    p.club = s.value(QStringLiteral("club")).toString();
    p.email = s.value(QStringLiteral("email")).toString();
    p.computer = s.value(QStringLiteral("computer")).toString();
    p.officialElo = s.value(QStringLiteral("officialElo"), 0).toInt();
    p.level = Level(qBound(0, s.value(QStringLiteral("level"), int(Casual)).toInt(), 2));
    p.salutation = Salutation(qBound(0, s.value(QStringLiteral("salutation"), 0).toInt(), 2));
    s.endGroup();
    p.hasPicture = QFileInfo::exists(picturePath(id));
    return p;
}

QString defaultComputerName()
{
    QString name = QHostInfo::localHostName();
    if (name.isEmpty())
        name = QSysInfo::machineHostName();
    return name;
}

void saveOwnSettings(const QString &id)
{
    QSettings s;
    for (const char *k : kOwnSettings) {
        const QString name = QLatin1String(k);
        const QString own = key(id, QStringLiteral("settings/") + name);
        if (s.contains(name))
            s.setValue(own, s.value(name));
        else
            s.remove(own);
    }
}

void loadOwnSettings(const QString &id)
{
    QSettings s;
    for (const char *k : kOwnSettings) {
        const QString name = QLatin1String(k);
        const QString own = key(id, QStringLiteral("settings/") + name);
        if (s.contains(own))
            s.setValue(name, s.value(own));
        else
            s.remove(name);
    }
}

} // namespace

// ---------------------------------------------------------------------------
// Profile

QString Profile::displayName() const
{
    const QString name = QStringLiteral("%1 %2").arg(firstName.trimmed(), lastName.trimmed()).trimmed();
    return name.isEmpty() ? QCoreApplication::translate("players", "Player") : name;
}

QString Profile::pgnName() const
{
    const QString f = firstName.trimmed(), l = lastName.trimmed();
    if (!f.isEmpty() && !l.isEmpty())
        return QStringLiteral("%1, %2").arg(l, f);
    if (f.isEmpty() && l.isEmpty())
        return QCoreApplication::translate("players", "Player");
    return f.isEmpty() ? l : f;
}

QString Profile::greetingName() const
{
    const QString l = lastName.trimmed();
    if (salutation == Mr && !l.isEmpty())
        return QCoreApplication::translate("players", "Mr %1").arg(l);
    if (salutation == Mrs && !l.isEmpty())
        return QCoreApplication::translate("players", "Ms %1").arg(l);
    return firstName.trimmed().isEmpty() ? displayName() : firstName.trimmed();
}

QString Profile::initials() const
{
    QString s;
    if (!firstName.trimmed().isEmpty())
        s += firstName.trimmed().at(0).toUpper();
    if (!lastName.trimmed().isEmpty())
        s += lastName.trimmed().at(0).toUpper();
    return s.isEmpty() ? QStringLiteral("?") : s;
}

// ---------------------------------------------------------------------------
// Profiles

void init()
{
    if (!idList().isEmpty() && get(activeId()).isValid())
        return;
    QSettings s;
    if (idList().isEmpty()) {
        Profile p;
        // the name of "New game" of older versions
        const QString old = s.value(QStringLiteral("game/playerName")).toString().trimmed();
        const int space = old.lastIndexOf(QLatin1Char(' '));
        if (space > 0) {
            p.firstName = old.left(space);
            p.lastName = old.mid(space + 1);
        } else {
            p.firstName = old;
        }
        p.computer = defaultComputerName();
        const QString id = save(p);
        // the rating of older versions (group "rated") belongs to this player now;
        // colour and time control of the dialog stay for all players
        s.beginGroup(QStringLiteral("rated"));
        const QStringList keys = s.childKeys();
        s.endGroup();
        for (const QString &k : keys) {
            if (k == QLatin1String("color") || k == QLatin1String("time"))
                continue;
            s.setValue(key(id, QStringLiteral("rated/") + k), s.value(QStringLiteral("rated/") + k));
            s.remove(QStringLiteral("rated/") + k);
        }
        saveOwnSettings(id);
    }
    s.setValue(kGroup + QStringLiteral("/active"), idList().constFirst());
}

QVector<Profile> all()
{
    QVector<Profile> list;
    for (const QString &id : idList())
        list << read(id);
    return list;
}

Profile get(const QString &id)
{
    return read(id);
}

QString activeId()
{
    return QSettings().value(kGroup + QStringLiteral("/active")).toString();
}

Profile active()
{
    Profile p = read(activeId());
    if (!p.isValid()) {
        init();
        p = read(activeId());
    }
    return p;
}

int count()
{
    return idList().size();
}

void setActive(const QString &id)
{
    const QString old = activeId();
    if (!idList().contains(id))
        return;
    if (old != id) {
        if (!old.isEmpty())
            saveOwnSettings(old);
        QSettings().setValue(kGroup + QStringLiteral("/active"), id);
        loadOwnSettings(id);
    }
    emit notifier()->activeChanged();
}

QString save(Profile p)
{
    QSettings s;
    QStringList list = idList();
    if (p.id.isEmpty() || !list.contains(p.id)) {
        if (p.id.isEmpty()) {
            int next = s.value(kGroup + QStringLiteral("/nextId"), 1).toInt();
            while (list.contains(QStringLiteral("p%1").arg(next)))
                ++next;
            p.id = QStringLiteral("p%1").arg(next);
            s.setValue(kGroup + QStringLiteral("/nextId"), next + 1);
        }
        list << p.id;
        s.setValue(kGroup + QStringLiteral("/list"), list);
    }
    s.beginGroup(kGroup + QLatin1Char('/') + p.id);
    s.setValue(QStringLiteral("firstName"), p.firstName.trimmed());
    s.setValue(QStringLiteral("lastName"), p.lastName.trimmed());
    s.setValue(QStringLiteral("city"), p.city.trimmed());
    s.setValue(QStringLiteral("club"), p.club.trimmed());
    s.setValue(QStringLiteral("email"), p.email.trimmed());
    s.setValue(QStringLiteral("computer"), p.computer.trimmed());
    s.setValue(QStringLiteral("officialElo"), p.officialElo);
    s.setValue(QStringLiteral("level"), int(p.level));
    s.setValue(QStringLiteral("salutation"), int(p.salutation));
    s.endGroup();
    emit notifier()->profilesChanged();
    if (p.id == activeId())
        emit notifier()->activeChanged();
    return p.id;
}

bool remove(const QString &id)
{
    QStringList list = idList();
    if (list.size() <= 1 || !list.contains(id))
        return false;
    list.removeAll(id);
    QSettings s;
    s.setValue(kGroup + QStringLiteral("/list"), list);
    s.remove(kGroup + QLatin1Char('/') + id);
    removePicture(id);
    if (activeId() == id) {
        // the settings of the removed player are not kept: take the next player's
        s.setValue(kGroup + QStringLiteral("/active"), list.constFirst());
        loadOwnSettings(list.constFirst());
        emit notifier()->activeChanged();
    }
    emit notifier()->profilesChanged();
    return true;
}

QString key(const QString &id, const QString &name)
{
    return kGroup + QLatin1Char('/') + id + QLatin1Char('/') + name;
}

bool showAtStart()
{
    return QSettings().value(kGroup + QStringLiteral("/showAtStart"), true).toBool();
}

void setShowAtStart(bool on)
{
    QSettings().setValue(kGroup + QStringLiteral("/showAtStart"), on);
}

// ---------------------------------------------------------------------------
// Pictures

QString picturePath(const QString &id)
{
    if (id.isEmpty())
        return QString();
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/players/") + id
        + QStringLiteral(".png");
}

bool setPictureFromFile(const QString &id, const QString &file, QString *error)
{
    QImageReader reader(file);
    reader.setAutoTransform(true); // photos of phones: EXIF orientation
    QImage image = reader.read();
    if (image.isNull()) {
        if (error)
            *error = reader.errorString();
        return false;
    }
    const int side = qMin(image.width(), image.height());
    image = image.copy((image.width() - side) / 2, (image.height() - side) / 2, side, side);
    if (side > 512)
        image = image.scaled(512, 512, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    const QString path = picturePath(id);
    QDir().mkpath(QFileInfo(path).absolutePath());
    if (!image.save(path, "PNG")) {
        if (error)
            *error = tr("The picture could not be stored in \"%1\".").arg(QDir::toNativeSeparators(path));
        return false;
    }
    emit notifier()->profilesChanged();
    return true;
}

void removePicture(const QString &id)
{
    const QString path = picturePath(id);
    if (!path.isEmpty() && QFile::exists(path))
        QFile::remove(path);
}

QPixmap defaultPicture(int size, qreal dpr)
{
    // mbChess' own picture: a white king and a black knight on a board seen at an angle,
    // in the blue of the program icon.
    const int px = qRound(size * dpr);
    QImage image(px, px, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.scale(px / 100.0, px / 100.0);

    QRadialGradient sky(50, 30, 85);
    sky.setColorAt(0, QColor(70, 120, 190));
    sky.setColorAt(0.6, QColor(28, 52, 98));
    sky.setColorAt(1, QColor(10, 18, 38));
    p.fillRect(QRectF(0, 0, 100, 100), sky);

    // board: 6 x 4 squares in perspective
    const QPolygonF flat({ QPointF(0, 0), QPointF(6, 0), QPointF(6, 4), QPointF(0, 4) });
    const QPolygonF seen({ QPointF(12, 44), QPointF(88, 44), QPointF(120, 104), QPointF(-20, 104) });
    QTransform t;
    QTransform::quadToQuad(flat, seen, t);
    for (int r = 0; r < 4; ++r)
        for (int f = 0; f < 6; ++f) {
            const bool light = (r + f) % 2 == 0;
            QPainterPath sq;
            sq.addRect(f, r, 1, 1);
            p.fillPath(t.map(sq), light ? QColor(232, 214, 176) : QColor(150, 102, 60));
        }
    // the board fades into the dark at the back
    QLinearGradient fade(0, 43, 0, 60);
    fade.setColorAt(0, QColor(10, 18, 38, 230));
    fade.setColorAt(1, QColor(10, 18, 38, 0));
    p.fillRect(QRectF(0, 43, 100, 17), fade);

    auto piece = [&p](const QString &name, const QRectF &r) {
        QSvgRenderer svg(QStringLiteral(":/pieces/cburnett/%1.svg").arg(name));
        // shadow
        p.save();
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 90));
        p.drawEllipse(QRectF(r.left() + r.width() * 0.18, r.bottom() - r.height() * 0.1, r.width() * 0.72,
                             r.height() * 0.13));
        p.restore();
        svg.render(&p, r);
    };
    piece(QStringLiteral("bP"), QRectF(36, 34, 16, 16));
    piece(QStringLiteral("wP"), QRectF(70, 44, 18, 18));
    piece(QStringLiteral("bN"), QRectF(46, 30, 38, 38));
    piece(QStringLiteral("wK"), QRectF(2, 26, 52, 52));
    p.end();
    QPixmap pm = QPixmap::fromImage(image);
    pm.setDevicePixelRatio(dpr);
    return pm;
}

QPixmap picture(const Profile &profile, int size, qreal dpr)
{
    const int px = qRound(size * dpr);
    QImage photo;
    if (profile.hasPicture)
        photo.load(picturePath(profile.id));
    if (!photo.isNull()) {
        QPixmap pm = QPixmap::fromImage(photo.scaled(px, px, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
        pm.setDevicePixelRatio(dpr);
        return pm;
    }
    // mbChess' picture with the initials in a disc at the bottom right
    QPixmap pm = defaultPicture(size, dpr);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal d = size * 0.25;
    const QRectF disc(size - d - size * 0.04, size - d - size * 0.04, d, d);
    p.setPen(QPen(QColor(255, 255, 255, 220), size * 0.012));
    p.setBrush(QColor(196, 120, 40));
    p.drawEllipse(disc);
    QFont f = p.font();
    f.setBold(true);
    f.setPixelSize(qMax(6, qRound(d * 0.42)));
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(disc, Qt::AlignCenter, profile.initials());
    return pm;
}

// ---------------------------------------------------------------------------
// Levels

QString levelName(Level l)
{
    switch (l) {
    case Beginner: return tr("Beginner");
    case Casual: return tr("Casual player");
    case Club: return tr("Club player");
    }
    return QString();
}

QString levelDescription(Level l)
{
    switch (l) {
    case Beginner:
        return tr("The tutor is on and speaks up from an inaccuracy on; opponents of \"New game\" play at about "
                  "1000 Elo; rated games start at 800.");
    case Casual:
        return tr("The tutor is on and speaks up from a mistake on; opponents play at about 1500 Elo; rated games "
                  "start at 1200.");
    case Club:
        return tr("The tutor is off (it only speaks up at blunders when switched on); opponents play at about "
                  "2000 Elo; rated games start at 1600.");
    }
    return QString();
}

QString salutationName(Salutation s)
{
    switch (s) {
    case NoSalutation: return tr("(none)");
    case Mr: return tr("Mr");
    case Mrs: return tr("Ms");
    }
    return QString();
}

void applyLevelDefaults(const QString &id, Level l)
{
    struct Preset
    {
        bool tutor;
        Tutor::Severity tutorLevel;
        int engineElo;
    };
    const Preset presets[] = { { true, Tutor::Inaccuracy, 1000 },
                               { true, Tutor::Mistake, 1500 },
                               { false, Tutor::Blunder, 2000 } };
    const Preset &pr = presets[qBound(0, int(l), 2)];
    QSettings s;
    const bool isActive = id == activeId();
    auto set = [&](const char *name, const QVariant &v) {
        s.setValue(key(id, QStringLiteral("settings/") + QLatin1String(name)), v);
        if (isActive)
            s.setValue(QLatin1String(name), v);
    };
    set("tutor/enabled", pr.tutor);
    set("tutor/level", int(pr.tutorLevel));
    set("engine/elo", pr.engineElo);
    if (isActive)
        emit notifier()->activeChanged();
}

// ---------------------------------------------------------------------------
// Statistic

namespace {
QString statsKey(const QString &id, Against against, const char *name)
{
    return key(id, (against == Against::Computer ? QStringLiteral("stats/computer/") : QStringLiteral("stats/player/"))
                       + QLatin1String(name));
}
} // namespace

Stats stats(const QString &id, Against against)
{
    QSettings s;
    Stats st;
    st.wins = s.value(statsKey(id, against, "wins"), 0).toInt();
    st.draws = s.value(statsKey(id, against, "draws"), 0).toInt();
    st.losses = s.value(statsKey(id, against, "losses"), 0).toInt();
    st.games = st.wins + st.draws + st.losses;
    return st;
}

void addResult(const QString &id, Against against, double score)
{
    if (id.isEmpty())
        return;
    QSettings s;
    const char *name = score > 0.75 ? "wins" : score > 0.25 ? "draws" : "losses";
    s.setValue(statsKey(id, against, name), s.value(statsKey(id, against, name), 0).toInt() + 1);
}

QString statsText(const Stats &st)
{
    if (st.games == 0)
        return tr("no games yet");
    return QCoreApplication::translate("players", "%n game(s): %1 won, %2 drawn, %3 lost", nullptr, st.games)
        .arg(st.wins)
        .arg(st.draws)
        .arg(st.losses);
}

Notifier *notifier()
{
    static Notifier *n = new Notifier;
    return n;
}

} // namespace players
