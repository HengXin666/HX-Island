// NotifyMonitor: a read-only eye on org.freedesktop.Notifications. Its own private libdbus connection to the session
// bus turns into a monitor (org.freedesktop.DBus.Monitoring.BecomeMonitor) that sees every Notify call, the
// notification server's replies (the ids it gave) and its NotificationClosed / ActionInvoked signals. After
// BecomeMonitor it never sends anything and it owns no name: KDE's notification server keeps doing its job.
// Wakes only when the bus delivers one of those messages (a QSocketNotifier on the connection's fd).
//   auto *m = new NotifyMonitor(qgetenv("DBUS_SESSION_BUS_ADDRESS"), ":1.42", this); // :1.42 owns the server name
//   connect(m, &NotifyMonitor::notifyCalled, ...);
#pragma once

#include <QObject>
#include <QSocketNotifier>
#include <QStringList>
#include <QVariantMap>

struct DBusConnection;
struct DBusMessage;

namespace island {

struct NotifyCall {
    QString sender;   // the caller's unique name
    quint32 serial = 0;
    QString appName;
    quint32 replacesId = 0;
    QString appIcon;
    QString summary;
    QString body;
    QStringList actions; // key, label, key, label ...
    QVariantMap hints;   // basic values (strings, numbers, booleans); "image-data" (and its old names) as the map
                         // {width, height, rowstride, alpha, bits, channels, data} when at most 8 MiB
    int timeout = -1;    // expire_timeout ms: -1 the server decides, 0 never
};

class NotifyMonitor : public QObject {
    Q_OBJECT
public:
    // server: the unique name owning org.freedesktop.Notifications, so only its replies and signals are matched;
    // empty: no server yet, only Notify calls are seen
    NotifyMonitor(const QByteArray &address, const QString &server, QObject *parent = nullptr);
    ~NotifyMonitor() override;
    // the bus accepted BecomeMonitor
    bool isActive() const { return m_conn != nullptr; }
    QString error() const { return m_error; }

signals:
    void notifyCalled(const island::NotifyCall &call);
    void notifyReplied(const QString &caller, quint32 serial, quint32 id);
    void closed(quint32 id, quint32 reason);
    void invoked(quint32 id, const QString &action);
    void lost(); // the bus went away

private:
    void onReadable();
    void handle(DBusMessage *msg);
    void close();

    DBusConnection *m_conn = nullptr;
    QSocketNotifier *m_notifier = nullptr;
    QString m_server;
    QString m_error;
};

} // namespace island
