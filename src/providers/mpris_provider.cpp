// mpris provider: async D-Bus reads, no position ticking (QML extrapolates from positionMs, positionAt and rate)
#include "mpris_provider.h"
#include "../core/icons.h"
#include "media_kind.h"

#include <QDBusArgument>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QFile>
#include <QLocalSocket>
#include <QRegularExpression>
#include <QStandardPaths>

#include "../core/config.h"

namespace island {

namespace {

const QString kPrefix = QStringLiteral("org.mpris.MediaPlayer2.");
const QString kPath = QStringLiteral("/org/mpris/MediaPlayer2");
const QString kRoot = QStringLiteral("org.mpris.MediaPlayer2");
const QString kPlayer = QStringLiteral("org.mpris.MediaPlayer2.Player");
const QString kProps = QStringLiteral("org.freedesktop.DBus.Properties");

QVariant unwrap(const QVariant &v) {
    if (v.canConvert<QDBusVariant>() && v.userType() == qMetaTypeId<QDBusVariant>())
        return v.value<QDBusVariant>().variant();
    return v;
}

QVariantMap toMap(const QVariant &v) {
    if (v.userType() == qMetaTypeId<QDBusArgument>())
        return qdbus_cast<QVariantMap>(v.value<QDBusArgument>());
    return v.toMap();
}

QStringList toStringList(const QVariant &v) {
    if (v.userType() == qMetaTypeId<QDBusArgument>())
        return qdbus_cast<QStringList>(v.value<QDBusArgument>());
    if (v.typeId() == QMetaType::QString)
        return {v.toString()};
    return v.toStringList();
}

template <typename T> bool assign(T &field, const T &value) {
    if (field == value)
        return false;
    field = value;
    return true;
}

} // namespace

bool applyMprisProperties(MprisPlayer &p, const QVariantMap &props, qint64 now) {
    bool changed = false;
    for (auto it = props.begin(); it != props.end(); ++it) {
        const QString &k = it.key();
        const QVariant v = unwrap(it.value());
        if (k == QLatin1String("PlaybackStatus")) {
            changed |= assign(p.status, v.toString());
        } else if (k == QLatin1String("Metadata")) {
            const QVariantMap m = toMap(v);
            changed |= assign(p.title, unwrap(m.value(QStringLiteral("xesam:title"))).toString());
            changed |= assign(p.artist, toStringList(unwrap(m.value(QStringLiteral("xesam:artist")))).join(QStringLiteral(", ")));
            changed |= assign(p.artUrl, unwrap(m.value(QStringLiteral("mpris:artUrl"))).toString());
            changed |= assign(p.url, unwrap(m.value(QStringLiteral("xesam:url"))).toString());
            const QVariant track = unwrap(m.value(QStringLiteral("mpris:trackid")));
            changed |= assign(p.trackId, track.userType() == qMetaTypeId<QDBusObjectPath>()
                                             ? track.value<QDBusObjectPath>().path() : track.toString());
            const QVariant len = unwrap(m.value(QStringLiteral("mpris:length")));
            changed |= assign(p.lengthUs, len.isValid() ? len.toLongLong() : qint64(-1));
            const QVariant lyrics = unwrap(m.value(QStringLiteral("hxloli:lyricsShown")));
            changed |= assign(p.lyricsShown, lyrics.isValid() ? std::optional<bool>(lyrics.toBool()) : std::nullopt);
        } else if (k == QLatin1String("Position")) {
            p.positionUs = v.toLongLong();
            p.positionAt = now;
            changed = true;
        } else if (k == QLatin1String("Rate")) {
            changed |= assign(p.rate, v.toDouble());
        } else if (k == QLatin1String("CanGoNext")) {
            changed |= assign(p.canNext, v.toBool());
        } else if (k == QLatin1String("CanGoPrevious")) {
            changed |= assign(p.canPrev, v.toBool());
        } else if (k == QLatin1String("CanSeek")) {
            changed |= assign(p.canSeek, v.toBool());
        } else if (k == QLatin1String("Identity")) {
            changed |= assign(p.identity, v.toString());
        } else if (k == QLatin1String("DesktopEntry")) {
            changed |= assign(p.desktopEntry, v.toString());
        } else if (k == QLatin1String("CanRaise")) {
            changed |= assign(p.canRaise, v.toBool());
        } else if (k == QLatin1String("Volume")) {
            const double vol = qBound(0.0, v.toDouble(), 1.0);
            changed |= assign(p.volume, std::optional<double>(vol));
            if (vol > 0.005)
                p.audibleVolume = vol;
        } else if (k == QLatin1String("CanControl")) {
            changed |= assign(p.canControl, v.toBool());
        }
    }
    if (changed)
        p.updatedAt = now;
    return changed;
}

QString mprisApp(const MprisPlayer &p) {
    if (!p.desktopEntry.isEmpty())
        return p.desktopEntry;
    return p.service.mid(kPrefix.size()).section(QLatin1Char('.'), 0, 0);
}

QDBusMessage mprisSeekMessage(const MprisPlayer &p, qint64 targetMs, qint64 now) {
    const qint64 targetUs = qMax<qint64>(0, p.lengthUs >= 0 ? qMin(targetMs * 1000, p.lengthUs) : targetMs * 1000);
    if (!p.trackId.isEmpty() && p.trackId != QLatin1String("/org/mpris/MediaPlayer2/TrackList/NoTrack")) {
        QDBusMessage m = QDBusMessage::createMethodCall(p.service, kPath, kPlayer, QStringLiteral("SetPosition"));
        m << QVariant::fromValue(QDBusObjectPath(p.trackId)) << targetUs;
        return m;
    }
    const bool playing = p.status == QLatin1String("Playing");
    const qint64 nowUs = p.positionUs + (playing && p.positionAt > 0 ? qint64((now - p.positionAt) * 1000 * p.rate) : 0);
    QDBusMessage m = QDBusMessage::createMethodCall(p.service, kPath, kPlayer, QStringLiteral("Seek"));
    m << qint64(targetUs - nowUs);
    return m;
}

bool isStudio(const QString &service) { return service.startsWith(kPrefix + QStringLiteral("hxloli_studio")); }

std::optional<double> mprisVolumeTarget(const MprisPlayer &p, const QString &actionId) {
    if (!p.volume || !p.canControl)
        return std::nullopt;
    const QString arg = actionId.section(QLatin1Char(':'), 1);
    if (arg.isEmpty())
        return *p.volume > 0.005 ? 0.0 : (p.audibleVolume > 0.005 ? p.audibleVolume : 0.5);
    bool ok = false;
    const double n = arg.toDouble(&ok);
    if (!ok)
        return std::nullopt;
    const bool step = arg.startsWith(QLatin1Char('+')) || arg.startsWith(QLatin1Char('-'));
    return qBound(0.0, step ? *p.volume + n / 100.0 : n / 100.0, 1.0);
}

QDBusMessage mprisVolumeMessage(const MprisPlayer &p, double volume) {
    QDBusMessage m = QDBusMessage::createMethodCall(p.service, kPath, kProps, QStringLiteral("Set"));
    m << kPlayer << QStringLiteral("Volume") << QVariant::fromValue(QDBusVariant(volume));
    return m;
}

QString studioSocketName() {
    return QStringLiteral("hxloli-studio-") + qEnvironmentVariable("USER", QStringLiteral("user"));
}

void sendLocalCommand(const QString &server, const QByteArray &line, QObject *parent) {
    auto *s = new QLocalSocket(parent);
    QObject::connect(s, &QLocalSocket::connected, s, [s, line] { s->write(line + '\n'); });
    // Studio answers "on" / "off" and hangs up; waiting for that keeps it from writing to a closed socket
    QObject::connect(s, &QLocalSocket::readyRead, s, [s] { s->readAll(); s->disconnectFromServer(); });
    QObject::connect(s, &QLocalSocket::disconnected, s, &QObject::deleteLater);
    QObject::connect(s, &QLocalSocket::errorOccurred, s, [s, server](QLocalSocket::LocalSocketError e) {
        if (e != QLocalSocket::PeerClosedError)
            qWarning("[mpris] %s: %s", qPrintable(server), qPrintable(s->errorString()));
        s->deleteLater();
    });
    s->connectToServer(server);
}

QString desktopExec(const QString &entry) {
    if (entry.isEmpty())
        return {};
    const QString path = QStandardPaths::locate(QStandardPaths::ApplicationsLocation, entry + QStringLiteral(".desktop"));
    QFile f(path);
    if (path.isEmpty() || !f.open(QIODevice::ReadOnly))
        return {};
    bool inEntry = false;
    while (!f.atEnd()) {
        const QString line = QString::fromUtf8(f.readLine()).trimmed();
        if (line.startsWith(QLatin1Char('[')))
            inEntry = line == QLatin1String("[Desktop Entry]");
        else if (inEntry && line.startsWith(QLatin1String("Exec=")))
            return line.mid(5).remove(QRegularExpression(QStringLiteral("\\s*%[a-zA-Z]"))).trimmed();
    }
    return {};
}

MprisProvider::MprisProvider(QObject *parent) : MprisProvider(QDBusConnection::sessionBus(), parent) {}

MprisProvider::MprisProvider(QDBusConnection bus, QObject *parent) : Provider(parent), m_bus(std::move(bus)) {
    connect(&m_lyrics, &StudioLyrics::changed, this, &Provider::cardsChanged);
    if (!m_bus.isConnected())
        return;
    m_bus.connect(QStringLiteral("org.freedesktop.DBus"), QStringLiteral("/org/freedesktop/DBus"),
                  QStringLiteral("org.freedesktop.DBus"), QStringLiteral("NameOwnerChanged"), this,
                  SLOT(onNameOwnerChanged(QString, QString, QString)));
    auto *w = new QDBusPendingCallWatcher(m_bus.interface()->asyncCall(QStringLiteral("ListNames")), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusPendingReply<QStringList> reply = *call;
        if (reply.isError())
            return;
        for (const auto &name : reply.value())
            if (name.startsWith(kPrefix))
                addPlayer(name);
    });
}

void MprisProvider::onNameOwnerChanged(const QString &name, const QString &oldOwner, const QString &newOwner) {
    if (!name.startsWith(kPrefix))
        return;
    if (!oldOwner.isEmpty())
        removePlayer(name);
    if (!newOwner.isEmpty())
        addPlayer(name);
}

void MprisProvider::addPlayer(const QString &service) {
    if (m_players.contains(service))
        return;
    MprisPlayer p;
    p.service = service;
    m_players.insert(service, p);
    auto *watch = new MprisWatch(this, service);
    m_watches.insert(service, watch);
    m_bus.connect(service, kPath, kProps, QStringLiteral("PropertiesChanged"), watch,
                  SLOT(onPropertiesChanged(QString, QVariantMap, QStringList)));
    m_bus.connect(service, kPath, kPlayer, QStringLiteral("Seeked"), watch, SLOT(onSeeked(qlonglong)));
    fetchAll(service, kRoot);
    fetchAll(service, kPlayer);
    // a Studio on the bus: subscribe to its lyric lines (a new process may know lyrics watch even if the last did not)
    if (isStudio(service)) {
        m_lyrics.forget();
        m_lyrics.watch();
    }
    auto *call = new QDBusPendingCallWatcher(m_bus.interface()->asyncCall(QStringLiteral("GetConnectionUnixProcessID"), service), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, service](QDBusPendingCallWatcher *w) {
        w->deleteLater();
        const QDBusPendingReply<uint> reply = *w;
        auto it = m_players.find(service);
        if (reply.isError() || it == m_players.end() || it->pid == qint64(reply.value()))
            return;
        it->pid = reply.value();
        emit cardsChanged();
    });
}

void MprisProvider::removePlayer(const QString &service) {
    if (auto watch = m_watches.take(service)) {
        m_bus.disconnect(service, kPath, kProps, QStringLiteral("PropertiesChanged"), watch,
                         SLOT(onPropertiesChanged(QString, QVariantMap, QStringList)));
        m_bus.disconnect(service, kPath, kPlayer, QStringLiteral("Seeked"), watch, SLOT(onSeeked(qlonglong)));
        watch->deleteLater();
    }
    if (isStudio(service))
        m_lyrics.forget();
    if (m_players.remove(service))
        emit cardsChanged();
}

void MprisProvider::fetchAll(const QString &service, const QString &iface) {
    QDBusMessage msg = QDBusMessage::createMethodCall(service, kPath, kProps, QStringLiteral("GetAll"));
    msg << iface;
    auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(msg), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, service](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusPendingReply<QVariantMap> reply = *call;
        if (!reply.isError())
            apply(service, reply.value());
    });
}

void MprisProvider::fetchPosition(const QString &service) {
    QDBusMessage msg = QDBusMessage::createMethodCall(service, kPath, kProps, QStringLiteral("Get"));
    msg << kPlayer << QStringLiteral("Position");
    auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(msg), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, service](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusPendingReply<QDBusVariant> reply = *call;
        if (!reply.isError())
            apply(service, {{QStringLiteral("Position"), reply.value().variant()}});
    });
}

void MprisProvider::apply(const QString &service, const QVariantMap &props) {
    auto it = m_players.find(service);
    if (it == m_players.end())
        return;
    const QString before = it->status;
    if (!applyMprisProperties(*it, props, nowMs()))
        return;
    if (it->status != before && !before.isEmpty())
        qInfo("[mpris] %s %s -> %s", qPrintable(service.mid(kPrefix.size())), qPrintable(before), qPrintable(it->status));
    if (props.contains(QStringLiteral("DesktopEntry")) || it->launch.isEmpty())
        it->launch = openCommand(*it);
    // Studio's socket may not have been up when its name appeared: try again when it starts or changes a song
    if (isStudio(service) && (it->status != before || props.contains(QStringLiteral("Metadata"))))
        m_lyrics.watch();
    // Players do not announce Position; re-read it whenever play state or track changes
    if (!props.contains(QStringLiteral("Position")) &&
        (it->status != before || props.contains(QStringLiteral("Metadata"))))
        fetchPosition(service);
    emit cardsChanged();
}

void MprisProvider::seeked(const QString &service, qint64 positionUs) {
    apply(service, {{QStringLiteral("Position"), positionUs}});
}

void MprisWatch::onPropertiesChanged(const QString &iface, const QVariantMap &changed, const QStringList &invalidated) {
    if (iface != kPlayer && iface != kRoot)
        return;
    m_owner->apply(m_service, changed);
    if (!invalidated.isEmpty())
        m_owner->fetchAll(m_service, iface);
}

void MprisWatch::onSeeked(qlonglong positionUs) { m_owner->seeked(m_service, positionUs); }

QString MprisProvider::serviceFor(const QString &cardId) const {
    const QString local = cardId.section(QLatin1Char('/'), 1);
    return local.isEmpty() ? QString() : kPrefix + local;
}

QString MprisProvider::openCommand(const MprisPlayer &p) const {
    if (p.service.contains(QLatin1String("hxloli_studio"))) {
        const QString app = newestMatch(QStringLiteral("~/Apps"), QStringLiteral("HXLoLi_Studio*.AppImage"));
        if (!app.isEmpty())
            return app;
    }
    return desktopExec(p.desktopEntry);
}

Card mprisCard(const MprisPlayer &p, const StudioLyricLines *lyrics) {
    const bool playing = p.status == QLatin1String("Playing");
    Card c;
    c.id = QStringLiteral("mpris") + QLatin1Char('/') + p.service.mid(kPrefix.size());
    c.provider = QStringLiteral("mpris");
    const bool video = isVideo({p.service.mid(kPrefix.size()), p.identity, p.desktopEntry, p.url});
    c.kind = video ? QStringLiteral("video") : QStringLiteral("media");
    c.title = p.title.isEmpty() ? p.identity : p.title;
    c.subtitle = p.artist;
    c.icon = !p.artUrl.isEmpty() ? p.artUrl : video ? icon::video : icon::media;
    c.active = playing;
    c.urgency = playing ? 1 : 0;
    c.positionMs = p.positionUs / 1000;
    c.positionAt = p.positionAt;
    c.durationMs = p.lengthUs >= 0 ? p.lengthUs / 1000 : -1;
    c.rate = playing ? p.rate : 0.0;
    c.openApp = p.launch;
    c.app = mprisApp(p);
    c.pid = p.pid;
    c.updatedAt = p.updatedAt;
    if (p.canPrev)
        c.actions.append({QStringLiteral("previous"), video ? QStringLiteral("上一个") : QStringLiteral("上一首"), QStringLiteral("skip-back"), QStringLiteral("plain")});
    c.actions.append({QStringLiteral("play-pause"), playing ? QStringLiteral("暂停") : QStringLiteral("播放"),
                      playing ? QStringLiteral("pause") : QStringLiteral("play"), QStringLiteral("primary")});
    if (p.canNext)
        c.actions.append({QStringLiteral("next"), video ? QStringLiteral("下一个") : QStringLiteral("下一首"), QStringLiteral("skip-forward"), QStringLiteral("plain")});
    // the progress line takes a click or a drag: activate("seek:<ms>")
    if (p.canSeek && p.lengthUs > 0)
        c.actions.append({QStringLiteral("seek"), QStringLiteral("跳转"), QString(), QStringLiteral("plain")});
    // HXLoLi Studio's desktop lyrics: the id is the command a click sends, the style says whether they are on
    if (p.lyricsShown)
        c.actions.append({*p.lyricsShown ? QStringLiteral("lyrics-off") : QStringLiteral("lyrics-on"), QStringLiteral("桌面歌词"),
                          QStringLiteral("captions"), *p.lyricsShown ? QStringLiteral("primary") : QStringLiteral("plain")});
    // the volume button: a click mutes or unmutes, the wheel steps (activate "volume", "volume:+5" / "volume:-5")
    if (p.volume && p.canControl) {
        const int pct = qRound(*p.volume * 100);
        c.actions.append({QStringLiteral("volume"), QStringLiteral("音量 %1%").arg(pct),
                          pct == 0 ? QStringLiteral("volume-x") : pct < 50 ? QStringLiteral("volume-1") : QStringLiteral("volume-2"),
                          QStringLiteral("plain")});
        c.detail.insert(QStringLiteral("volume"), *p.volume);
    }
    if (lyrics && !lyrics->empty())
        c.detail.insert(QStringLiteral("lyrics"), lyrics->toVariantMap());
    return c;
}

QList<Card> MprisProvider::cards() const {
    QList<Card> out;
    const StudioLyricLines &lyrics = m_lyrics.lines();
    for (const auto &p : m_players) {
        if (p.status != QLatin1String("Playing") && p.status != QLatin1String("Paused"))
            continue;
        // Studio's own card, or the browser's when Studio sings for the blog page playing there (same song title)
        const bool sung = isStudio(p.service) || (!lyrics.title.isEmpty() && lyrics.title == p.title);
        out.append(mprisCard(p, sung ? &lyrics : nullptr));
    }
    return out;
}

void MprisProvider::activate(const QString &cardId, const QString &actionId) {
    const QString service = serviceFor(cardId);
    if (actionId.startsWith(QLatin1String("seek:"))) {
        const auto it = m_players.constFind(service);
        bool ok = false;
        const qint64 targetMs = actionId.mid(5).toLongLong(&ok);
        if (it != m_players.constEnd() && it->canSeek && ok) {
            qInfo("[mpris] %s seek to %lld ms", qPrintable(service.mid(kPrefix.size())), static_cast<long long>(targetMs));
            m_bus.asyncCall(mprisSeekMessage(*it, targetMs, nowMs()));
        }
        return;
    }
    if (actionId == QLatin1String("volume") || actionId.startsWith(QLatin1String("volume:"))) {
        const auto it = m_players.constFind(service);
        const auto target = it != m_players.constEnd() ? mprisVolumeTarget(*it, actionId) : std::nullopt;
        if (target)
            m_bus.asyncCall(mprisVolumeMessage(*it, *target));
        return;
    }
    if (actionId == QLatin1String("lyrics-on") || actionId == QLatin1String("lyrics-off")) {
        const auto it = m_players.constFind(service);
        if (it == m_players.constEnd() || !it->lyricsShown)
            return;
        // the switch flips when Studio's PropertiesChanged says so, not on the click
        qInfo("[mpris] %s desktop lyrics %s", qPrintable(service.mid(kPrefix.size())), actionId == QLatin1String("lyrics-on") ? "on" : "off");
        sendLocalCommand(m_studioSocket, actionId == QLatin1String("lyrics-on") ? QByteArrayLiteral("lyrics on") : QByteArrayLiteral("lyrics off"), this);
        return;
    }
    static const QHash<QString, QString> methods{{QStringLiteral("previous"), QStringLiteral("Previous")},
                                                 {QStringLiteral("play-pause"), QStringLiteral("PlayPause")},
                                                 {QStringLiteral("next"), QStringLiteral("Next")}};
    const QString method = methods.value(actionId);
    const auto it = m_players.constFind(service);
    if (it == m_players.constEnd() || method.isEmpty())
        return;
    // logged both ways so a click that seems to do nothing shows whether it reached the player and what it answered
    qInfo("[mpris] %s %s while %s", qPrintable(service.mid(kPrefix.size())), qPrintable(method), qPrintable(it->status));
    auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(QDBusMessage::createMethodCall(service, kPath, kPlayer, method)), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [service, method](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        if (call->isError())
            qWarning("[mpris] %s %s failed: %s", qPrintable(service.mid(kPrefix.size())), qPrintable(method),
                     qPrintable(call->error().message()));
    });
}

void MprisProvider::openApp(const QString &cardId) {
    const QString service = serviceFor(cardId);
    const auto it = m_players.constFind(service);
    if (it == m_players.constEnd())
        return;
    // The player is running by definition, so Raise beats cold-starting another AppImage
    if (it->canRaise) {
        m_bus.asyncCall(QDBusMessage::createMethodCall(service, kPath, kRoot, QStringLiteral("Raise")));
        return;
    }
    launchDetached(it->launch);
}

} // namespace island
