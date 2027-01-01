// mpris provider: every org.mpris.MediaPlayer2.* on the session bus, driven by PropertiesChanged and Seeked
#pragma once

#include <QDBusConnection>
#include <QDBusMessage>
#include <QHash>
#include <QPointer>
#include <QVariantMap>
#include <optional>

#include "../core/provider.h"
#include "studio_lyrics.h"

namespace island {

class MprisWatch;

struct MprisPlayer {
    QString service;
    QString identity;
    QString desktopEntry;
    bool canRaise = false;
    QString status; // Playing, Paused, Stopped
    QString title;
    QString artist;
    QString artUrl;
    QString url; // xesam:url, what tells a video from a song (media_kind.h)
    qint64 lengthUs = -1;
    qint64 positionUs = 0;
    qint64 positionAt = 0;
    double rate = 1.0;
    bool canNext = false;
    bool canPrev = false;
    bool canSeek = false;
    QString trackId; // mpris:trackid, what SetPosition names
    qint64 updatedAt = 0;
    QString launch; // cached open command
    qint64 pid = 0; // the bus name's owner process (GetConnectionUnixProcessID), 0 until known
    // Metadata hxloli:lyricsShown: whether HXLoLi Studio's desktop lyrics are on; only Studio sends it, unset elsewhere
    std::optional<bool> lyricsShown;
    // Player Volume 0..1 when the player has the property, and whether it may be set (CanControl)
    std::optional<double> volume;
    bool canControl = true;
    double audibleVolume = 0; // the last volume above zero, what a click on the muted button goes back to
};

// The app an MPRIS player belongs to, to match it with the window in front: its DesktopEntry, else the bus name's
// first part ("org.mpris.MediaPlayer2.firefox.instance_1_23" -> "firefox")
QString mprisApp(const MprisPlayer &p);

// Applies one a{sv} of org.mpris.MediaPlayer2.Player or org.mpris.MediaPlayer2 properties; true when something changed
bool applyMprisProperties(MprisPlayer &p, const QVariantMap &props, qint64 now);
// The call that moves the player to targetMs: SetPosition on the current track, else a relative Seek from where the
// player is now (position extrapolated from positionAt and rate)
QDBusMessage mprisSeekMessage(const MprisPlayer &p, qint64 targetMs, qint64 now);
// Whether the player is HXLoLi Studio, the one whose lyric lines the island reads
bool isStudio(const QString &service);
// The card a player shows; lyrics are the lines Studio is singing, given only for the card they belong to
Card mprisCard(const MprisPlayer &p, const StudioLyricLines *lyrics);
// The volume a volume action asks for: "volume" mutes or goes back to the last audible level, "volume:+5" /
// "volume:-5" step in percent, "volume:40" sets it; nullopt when the player has no settable volume
std::optional<double> mprisVolumeTarget(const MprisPlayer &p, const QString &actionId);
// Properties.Set of Player.Volume
QDBusMessage mprisVolumeMessage(const MprisPlayer &p, double volume);
// HXLoLi Studio's single-instance socket (QLocalServer "hxloli-studio-$USER"), which takes "lyrics on" / "lyrics off"
QString studioSocketName();
// Writes one command line to a local socket without blocking and drops the connection once the peer answers or
// closes; a socket nobody listens on is logged and dropped
void sendLocalCommand(const QString &server, const QByteArray &line, QObject *parent);
// Exec= of <entry>.desktop from the XDG applications dirs with field codes removed, empty when not found
QString desktopExec(const QString &entry);

class MprisProvider : public Provider {
    Q_OBJECT
public:
    explicit MprisProvider(QObject *parent = nullptr);
    MprisProvider(QDBusConnection bus, QObject *parent);

    QString id() const override { return QStringLiteral("mpris"); }
    QList<Card> cards() const override;
    void activate(const QString &cardId, const QString &actionId) override;
    void openApp(const QString &cardId) override;
    // where the desktop lyrics switch sends its command (tests point it at their own server)
    void setStudioSocket(const QString &name) {
        m_studioSocket = name;
        m_lyrics.setServer(name);
    }

private:
    friend class MprisWatch;
    Q_SLOT void onNameOwnerChanged(const QString &name, const QString &oldOwner, const QString &newOwner);
    void addPlayer(const QString &service);
    void removePlayer(const QString &service);
    void fetchAll(const QString &service, const QString &iface);
    void fetchPosition(const QString &service);
    void apply(const QString &service, const QVariantMap &props);
    void seeked(const QString &service, qint64 positionUs);
    QString serviceFor(const QString &cardId) const;
    QString openCommand(const MprisPlayer &p) const;

    QDBusConnection m_bus;
    QHash<QString, MprisPlayer> m_players;
    QHash<QString, QPointer<MprisWatch>> m_watches;
    QString m_studioSocket = studioSocketName();
    StudioLyrics m_lyrics{m_studioSocket};
};

class MprisWatch : public QObject {
    Q_OBJECT
public:
    MprisWatch(MprisProvider *owner, QString service) : QObject(owner), m_owner(owner), m_service(std::move(service)) {}
public slots:
    void onPropertiesChanged(const QString &iface, const QVariantMap &changed, const QStringList &invalidated);
    void onSeeked(qlonglong positionUs);

private:
    MprisProvider *m_owner;
    QString m_service;
};

} // namespace island
