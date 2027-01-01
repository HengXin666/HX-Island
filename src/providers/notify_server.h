// NotifyServer: HX-Island as the desktop's notification server, only when the owner turns on 「接管系统通知」
// (providers.notify.takeover) AND org.freedesktop.Notifications is free. It never queues for the name and never
// replaces an owner: with Plasma's notifications running, the island stays a read-only mirror (NotifyMonitor).
// Each Notify becomes `called`; the island answers with ActionInvoked / NotificationClosed like any server would.
//   auto *s = new NotifyServer(QDBusConnection::sessionBus(), this);
//   s->onCalled = [](const NotifyCall &call, quint32 id) { ... }; s->tryRegister();
#pragma once

#include <QDBusConnection>
#include <QDBusContext>
#include <QObject>
#include <QSet>
#include <functional>

#include "notify_monitor.h"

namespace island {

class NotifyServer : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Notifications")
public:
    explicit NotifyServer(QDBusConnection bus, QObject *parent = nullptr);
    ~NotifyServer() override;
    // exports the object and takes the name when nobody owns it; false (and nothing held) otherwise
    bool tryRegister();
    void release();
    bool registered() const { return m_registered; }
    static constexpr int kMaxOpen = 256;
    int openCount() const { return int(m_open.size()); }
    bool isOpen(quint32 id) const { return m_open.contains(id); }
    // the user pressed an action on the island: ActionInvoked to the app, then the notification is closed (2)
    // unless it is resident
    void invoke(quint32 id, const QString &key);
    // expired (1), dismissed by the user (2)
    void close(quint32 id, quint32 reason);
    // not on the bus (plain callbacks, so QtDBus never tries to relay them): a notification the island now owns,
    // with the id it got; the app closed one (CloseNotification)
    std::function<void(const NotifyCall &call, quint32 id)> onCalled;
    std::function<void(quint32 id)> onWithdrawn;

public slots: // on the bus (scriptable ones only)
    Q_SCRIPTABLE QStringList GetCapabilities();
    Q_SCRIPTABLE QString GetServerInformation(QString &vendor, QString &version, QString &specVersion);
    Q_SCRIPTABLE uint Notify(const QString &appName, uint replacesId, const QString &appIcon, const QString &summary,
                             const QString &body, const QStringList &actions, const QVariantMap &hints, int timeout);
    Q_SCRIPTABLE void CloseNotification(uint id);

signals:
    Q_SCRIPTABLE void NotificationClosed(uint id, uint reason);
    Q_SCRIPTABLE void ActionInvoked(uint id, const QString &actionKey);

private:
    QDBusConnection m_bus;
    bool m_registered = false;
    quint32 m_next = 0;
    QSet<quint32> m_open;     // shown and not closed (at most kMaxOpen)
    QSet<quint32> m_resident; // the "resident" hint: stays after an action
};

// a hint value as received through QtDBus (image-data arrives as a QDBusArgument (iiibiiay)) in NotifyCall's form
QVariantMap normalizeHints(const QVariantMap &hints);

} // namespace island
