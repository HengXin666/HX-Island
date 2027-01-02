// MessengersProvider (QML context property `messengers`): every message source on the right rail (#54 Round 2) —
// each running WeChat (Linux native 4.x) and LinuxQQ instance, and every other app that posts notifications or whose
// tray item says NeedsAttention (Telegram, Discord, Thunderbird, browsers' web notifications under the browser,
// KDE Connect, ...), one entry per app — whether it has unread messages, and a way to raise exactly its window
// (docs/messengers.md).
//   instances  [{ id, app, index (1-based per app, start order), unread, count (-1 unknown), icon }], newest
//              first (the last message / attention), then WeChat, QQ, the rest in start order. app is "wechat" /
//              "qq" or the other app's desktop entry id ("org.telegram.desktop"); icon is image://appicon/<its
//              theme icon> (WeChat / QQ: image://appicon/wechat | qq, the UI draws the bundled art for those two)
//   exclude    apps never listed (desktop entry id or app_name, case-insensitive): messenger.exclude, the system's
//              notifiers by default (Config::defaultMessengerExclude)
//   anyUnread  one of them has unread messages
//   arrived(id, app)  a message came in (drives the edge light)
//   activate(id)      raise that entry's window: its tray item's Activate, else its newest notification's default
//                     action (org.kde.NotificationManager.InvokeAction), else — WeChat / QQ: the app's only
//                     instance — its program / desktop entry started with an xdg-activation token; a gone id does
//                     nothing (never another instance)
// Other apps' entries last while they have unread messages or the process that posted runs. An app with two
// distinguishable instances (two main processes of one program both running, e.g. Telegram -workdir) gets one entry
// each: app:<key>, then app:<key>#<root pid>, numbered in start order like WeChat's accounts.
// Sources, all asynchronous on the session bus (the GUI thread never waits):
//   instances   main processes from /proc (messengers_proc.h) + the StatusNotifierItems their processes own
//   unread      an item's Status NeedsAttention / an overlay icon / its icon blinking (New*Icon twice within 3 s),
//               or a notification from that instance (org.freedesktop.Notifications, seen by a read-only monitor)
//               not yet closed by the user or the app; cleared when activate() raises it
// Privacy: notification summaries and bodies are never kept or logged, for any app; nothing of WeChat's own data is
// read.
// HX_ISLAND_FAKE_MESSENGERS=1 (or the island's --fixtures) serves tests/fixtures/messengers.json instead
// (HX_ISLAND_FAKE_MESSENGERS_FILE overrides the file): 2 WeChat + 1 QQ (the first two unread) + Telegram.
#pragma once

#include <QDBusConnection>
#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QTimer>
#include <QVariantList>
#include <functional>
#include <memory>

#include "messengers_proc.h"

class QDBusServiceWatcher;

namespace island {

class NotifyMonitor;
struct NotifyCall;

class MessengersProvider : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList instances READ instances NOTIFY instancesChanged)
    Q_PROPERTY(bool anyUnread READ anyUnread NOTIFY instancesChanged)
    Q_PROPERTY(bool fake READ fake CONSTANT)
    Q_PROPERTY(QStringList exclude READ exclude WRITE setExclude NOTIFY excludeChanged)
public:
    using ProcSource = std::function<msg::ProcTable()>;

    // the live provider on bus; busAddress is the address the notification monitor connects to (empty: none)
    MessengersProvider(const QDBusConnection &bus, const QByteArray &busAddress, QObject *parent = nullptr);
    // fixture mode: instances from a JSON file, nothing on the bus
    static MessengersProvider *fromFixture(const QString &file, QObject *parent = nullptr);
    // the one the island uses: fixture when HX_ISLAND_FAKE_MESSENGERS=1 or fixturesDir is set, else the session bus
    static MessengersProvider *create(const QString &fixturesDir, QObject *parent = nullptr);
    ~MessengersProvider() override;

    void setProcSource(ProcSource source) { procSource_ = std::move(source); } // tests; default reads /proc
    void start();

    QVariantList instances() const;
    bool anyUnread() const;
    bool fake() const { return fake_; }
    bool monitoring() const; // the notification monitor is connected (tests)
    QStringList exclude() const { return exclude_; }
    void setExclude(const QStringList &names);

    Q_INVOKABLE void activate(const QString &id);
    // fixture mode only: a message arrives for id (UI tests, shots)
    Q_INVOKABLE void simulateArrival(const QString &id);
    // rescan now (tests; otherwise tray changes, notifications and a slow poll do it)
    void rescan();

public slots:
    void onItemRegistered(const QString &address);
    void onItemUnregistered(const QString &address);
    void onWatcherItems(); // the watcher (re)appeared

signals:
    void instancesChanged();
    void excludeChanged();
    void arrived(const QString &id, const QString &app);
    // activate(id) ended: how ("sni", "action", "launch", "gone", "refused", "fake")
    void activated(const QString &id, const QString &how);

private:
    struct Instance {
        QString id;
        msg::App app = msg::App::None; // None: another app (key is its desktop entry id)
        QString key;                    // "wechat" | "qq" | the desktop entry id (the QML app)
        QString entry;                  // the desktop file id it launches by, may be empty
        QString icon;                   // theme icon name or path
        qint64 lastAt = 0;              // the last message / attention (newest first)
        quint32 defaultNote = 0;        // the newest open notification with a default action
        qint64 pid = 0;
        quint64 start = 0;
        QString exe;
        bool textOnly = false;      // known from a tray item's Id alone (its owner is no process we can read)
        bool ackedAttention = false; // raised by us while the item still said NeedsAttention
        bool blinking = false;
        QList<qint64> iconChanges;  // ms, the last few New*Icon
        QSet<quint32> notes;        // notification ids not yet closed
        bool fakeUnread = false;
        int fakeCount = -1;
        qint64 quietUntil = 0;      // after activate: icon changes are the window raising, not a message
    };
    struct Item {
        QString address;
        QString service;
        qint64 pid = 0;
        QString instance;   // id, empty until matched
        msg::App textApp = msg::App::None; // its Id / Title name one of the apps
        QString appKey;     // another app's: its desktop entry id (else its Id), once read
        QString status;
        bool overlay = false;
        bool read = false;  // GetAll answered once
        QObject *relay = nullptr; // its New* signals (owned by this provider)
    };

    MessengersProvider(QObject *parent, bool fake);
    bool unread(const Instance &in) const;
    bool excluded(const QStringList &names) const;
    bool excluded(const Instance &in) const { return excluded(QStringList{in.key, in.entry}); }
    // another app's entry by its notification's desktop-entry / app_name or its process; "" when excluded / unknown
    QString otherApp(const QString &entryHint, const QString &appName, qint64 pid);
    // pid's topmost ancestor running the same program (the app instance that posted); 0 when pid is unknown
    qint64 appRoot(qint64 pid) const;
    qint64 stamp(); // the time of a message / attention for newest-first, strictly increasing
    void prune(); // other apps' entries with nothing unread whose process is gone
    void publish();
    // runs change, then says arrived(id) when the instance id turned unread
    void track(const QString &id, const std::function<void()> &change);

    // tray items
    void watchWatcher();
    void addItem(const QString &address);
    void followItem(Item &item);
    void removeItem(const QString &address);
    void fetchItem(const QString &address);
    void onItemProps(const QString &address, const QVariantMap &props);
    void matchItem(Item &item);
    void onOwnerGone(const QString &service);
    void iconChanged(const QString &address);
    bool itemAttention(const QString &id) const;
    int pendingFor(const QString &id) const;
    void onBlinkCheck();

    // notifications
    void askNotifyOwner();
    void startMonitor(const QString &owner);
    void onNotify(const NotifyCall &call);
    struct NoteFrom { msg::App app = msg::App::None; QString entry; QString appName; bool hasDefault = false; };
    void onReplied(const QString &caller, quint32 serial, quint32 id);
    void onClosed(quint32 id, quint32 reason);
    void attributeNote(const QString &caller, quint32 serial, quint32 replaces, const NoteFrom &from, qint64 pid);

    void raise(const QString &id, const QString &address, quint32 note);
    void invokeDefault(const QString &id, quint32 note);
    void launchFallback(const QString &id);
    void clearUnread(Instance &in);

    QDBusConnection bus_;
    QByteArray busAddress_;
    bool fake_ = false;
    bool started_ = false;
    ProcSource procSource_;
    msg::ProcTable table_;
    QHash<QString, Instance> instances_; // id -> instance
    QHash<QString, Item> items_;         // address -> item
    QDBusServiceWatcher *watcher_ = nullptr;
    QDBusServiceWatcher *owners_ = nullptr;
    QDBusServiceWatcher *notifyWatcher_ = nullptr;
    std::unique_ptr<NotifyMonitor> monitor_;
    struct PendingNote { QString instance; qint64 at = 0; bool hasDefault = false; };
    QHash<QString, PendingNote> pendingNotes_; // "<caller>#<serial>" -> instance
    QSet<QString> asking_;                      // Notify calls whose sender's pid is being looked up
    QHash<QString, quint32> earlyReplies_;      // the server answered one of those before the lookup did
    QTimer poll_;
    QTimer blinkCheck_;
    QElapsedTimer clock_;
    qint64 lastRescan_ = -100000;
    qint64 lastStamp_ = 0;
    QVariantList published_;
    QStringList exclude_;
};

} // namespace island
