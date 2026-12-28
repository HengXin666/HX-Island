// dbus provider: the org.hx.Island1 service (Register, Push) and every org.hx.Island1.Provider.* app on the bus
#pragma once

#include <QDBusConnection>
#include <QHash>
#include <QPointer>
#include <QTimer>

#include "../core/provider.h"

namespace island {

class DbusProvider;

// Object at /org/hx/Island1, interface org.hx.Island1
class IslandService : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.hx.Island1")
public:
    explicit IslandService(DbusProvider *owner);
public slots:
    Q_SCRIPTABLE void Register(const QString &busName, const QString &objectPath);
    Q_SCRIPTABLE QString Push(const QString &cardJson);
    // the output of the focused window, from the hx-island KWin script (kwin/hx-island): live activities show on
    // that screen's island only
    Q_SCRIPTABLE void SetActiveOutput(const QString &name);
    // what this island does beyond the base contract: "input" (approval cards' input field, Provider.Answer)
    Q_SCRIPTABLE QStringList Features();
    // the outputs showing a fullscreen window, comma separated, from the same script: the island hides there
    Q_SCRIPTABLE void SetFullscreenOutputs(const QString &names);
    // the windows in front, a JSON array [{ "pid": 12, "app": "mpv", "cls": "mpv" }], from the same script
    Q_SCRIPTABLE void SetFrontApps(const QString &json);
signals:
    Q_SCRIPTABLE void Activated(const QString &cardId, const QString &actionId);

private:
    DbusProvider *m_owner;
};

// Turns one remote Cards() reply into island cards: provider dbus:<name>, id dbus:<name>/<remote id>
QList<Card> remoteCards(const QString &name, const QByteArray &json);
// SetFrontApps' JSON: [{ pid, app, cls }], entries with nothing to match on are dropped
QVariantList frontAppsFromJson(const QByteArray &json);
// Card for Push(): defaults to urgency 1 and a dismiss action when it brings none
Card pushedCard(const QByteArray &json, const QString &fallbackId, qint64 now);

class DbusProvider : public Provider {
    Q_OBJECT
public:
    static constexpr const char *kService = "org.hx.Island1";
    static constexpr const char *kProviderPrefix = "org.hx.Island1.Provider.";
    static constexpr const char *kProviderPath = "/org/hx/Island1/Provider";

    explicit DbusProvider(QObject *parent = nullptr);
    DbusProvider(QDBusConnection bus, QObject *parent);

    QString id() const override { return QStringLiteral("dbus"); }
    QList<Card> cards() const override;
    void activate(const QString &cardId, const QString &actionId) override;
    void answer(const QString &cardId, const QString &text) override;

    void registerRemote(const QString &busName, const QString &objectPath);
    QString push(const QByteArray &json);

signals:
    // SetActiveOutput from the KWin script, or KWin's own activeOutputName() read once at start
    void activeOutputRequested(const QString &name);
    void fullscreenOutputsRequested(const QStringList &names);
    void frontAppsRequested(const QVariantList &apps);

private:
    friend class RemoteWatch;
    struct Remote {
        QString name;
        QString service;
        QString path;
        QList<Card> cards;
        QObject *watch = nullptr;
    };
    Q_SLOT void onNameOwnerChanged(const QString &name, const QString &oldOwner, const QString &newOwner);
    void addRemote(const QString &service, const QString &path, const QString &name);
    void removeRemote(const QString &service);
    void fetchCards(const QString &service);
    void dropPushed(const QString &cardId);

    QDBusConnection m_bus;
    IslandService *m_service = nullptr;
    QHash<QString, Remote> m_remotes; // by bus name
    QList<Card> m_pushed;
    QHash<QString, QTimer *> m_expiry;
    int m_pushSeq = 0;
};

} // namespace island
