// mpris provider: every org.mpris.MediaPlayer2.* on the session bus, driven by PropertiesChanged and Seeked
#pragma once

#include <QDBusConnection>
#include <QDBusMessage>
#include <QHash>
#include <QPointer>
#include <QVariantMap>

#include "../core/provider.h"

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
};

// The app an MPRIS player belongs to, to match it with the window in front: its DesktopEntry, else the bus name's
// first part ("org.mpris.MediaPlayer2.firefox.instance_1_23" -> "firefox")
QString mprisApp(const MprisPlayer &p);

// Applies one a{sv} of org.mpris.MediaPlayer2.Player or org.mpris.MediaPlayer2 properties; true when something changed
bool applyMprisProperties(MprisPlayer &p, const QVariantMap &props, qint64 now);
// The call that moves the player to targetMs: SetPosition on the current track, else a relative Seek from where the
// player is now (position extrapolated from positionAt and rate)
QDBusMessage mprisSeekMessage(const MprisPlayer &p, qint64 targetMs, qint64 now);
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
