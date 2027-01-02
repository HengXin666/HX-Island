// messengers: which processes are a WeChat / QQ instance and how they are numbered (岛仔 src/messenger identity:
// start order, no rebind when another instance quits, a reused pid is a new instance), the fixture the UI is built
// against, and the live provider against a private dbus-daemon: a fake StatusNotifierWatcher + item owned by this
// process (so GetConnectionUnixProcessID names it) and a fake notification server (with Plasma's
// org.kde.NotificationManager.InvokeAction). Every other app that notifies or asks for attention is a rail entry too
// (#54 Round 2): one per app, newest first, the system's notifiers excluded. Skips the bus part when dbus-daemon is
// not installed
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

#include "providers/messengers_proc.h"
#include "providers/messengers_provider.h"

using island::MessengersProvider;
namespace msg = island::msg;

namespace {
msg::Proc proc(qint64 pid, qint64 ppid, quint64 start, const QString &comm, const QString &exe = {}, const QStringList &args = {}) {
    msg::Proc p;
    p.pid = pid;
    p.ppid = ppid;
    p.start = start;
    p.comm = comm;
    p.exe = exe;
    p.args = args;
    return p;
}
msg::ProcTable table(const QList<msg::Proc> &list) {
    msg::ProcTable t;
    for (const auto &p : list)
        t.insert(p.pid, p);
    return t;
}
QVariantMap at(const MessengersProvider &p, int i) { return p.instances().value(i).toMap(); }
} // namespace

class WatcherAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.StatusNotifierWatcher")
    Q_PROPERTY(QStringList RegisteredStatusNotifierItems READ items)
public:
    explicit WatcherAdaptor(QObject *parent) : QDBusAbstractAdaptor(parent) {}
    QStringList list;
    QStringList items() const { return list; }
    void add(const QString &a) {
        list.append(a);
        emit StatusNotifierItemRegistered(a);
    }
    void drop(const QString &a) {
        list.removeAll(a);
        emit StatusNotifierItemUnregistered(a);
    }
signals:
    void StatusNotifierItemRegistered(const QString &address);
    void StatusNotifierItemUnregistered(const QString &address);
};

class ItemAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.StatusNotifierItem")
    Q_PROPERTY(QString Id READ id)
    Q_PROPERTY(QString Title READ title)
    Q_PROPERTY(QString Status READ status)
    Q_PROPERTY(QString IconName READ iconName)
    Q_PROPERTY(QString OverlayIconName READ overlay)
public:
    explicit ItemAdaptor(QObject *parent) : QDBusAbstractAdaptor(parent) {}
    QString idValue = QStringLiteral("wechat");
    QString statusValue = QStringLiteral("Active");
    int activations = 0;
    QString id() const { return idValue; }
    QString title() const { return QStringLiteral("微信"); }
    QString status() const { return statusValue; }
    QString iconName() const { return QStringLiteral("wechat"); }
    QString overlay() const { return {}; }
    void setStatus(const QString &s) {
        statusValue = s;
        emit NewStatus(s);
    }
    void blink() { emit NewIcon(); }
public slots:
    void Activate(int, int) { ++activations; }
    void ProvideXdgActivationToken(const QString &) {}
signals:
    void NewIcon();
    void NewStatus(const QString &status);
};

// Plasma's server also takes InvokeAction(id, key) (the island's notify provider uses it in mirror mode)
class ManagerAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.NotificationManager")
public:
    explicit ManagerAdaptor(QObject *parent) : QDBusAbstractAdaptor(parent) {}
    QList<QPair<uint, QString>> invoked;
public slots:
    void InvokeAction(uint id, const QString &key) { invoked.append({id, key}); }
};

class NotifyAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Notifications")
public:
    explicit NotifyAdaptor(QObject *parent) : QDBusAbstractAdaptor(parent) {}
    uint next = 40;
public slots:
    uint Notify(const QString &, uint replaces, const QString &, const QString &, const QString &, const QStringList &,
                const QVariantMap &, int) {
        return replaces ? replaces : ++next;
    }
signals:
    void NotificationClosed(uint id, uint reason);
    void ActionInvoked(uint id, const QString &action);
};

class TstMessengers : public QObject {
    Q_OBJECT

private slots:
    void recognisesTheProgramsNotTheirHelpers() {
        const auto t = table({
            proc(100, 1, 500, "wechat", "/opt/wechat/wechat"),
            proc(101, 100, 510, "wechat", "/opt/wechat/wechat"),            // a thread-ish child of the same program
            proc(102, 100, 520, "crashpad_handle", "/opt/wechat/crashpad_handler"),
            proc(103, 100, 530, "WeChatAppEx", "/opt/wechat/RadiumWMPF/runtime/WeChatAppEx"),
            proc(200, 1, 600, "qq", "/opt/QQ/qq"),
            proc(201, 200, 610, "qq", "/opt/QQ/qq", {"/opt/QQ/qq", "--type=renderer"}),
            proc(202, 1, 620, "qq", "/opt/QQ/qq", {"/opt/QQ/qq", "--type=zygote"}), // orphaned helper
            proc(300, 1, 700, "qqmusic", "/opt/qqmusic/qqmusic"),
            proc(400, 1, 800, "wechat", ""),                                 // exe unreadable: comm decides
        });
        QVERIFY(msg::programOf(t[103]) == msg::App::None);
        QVERIFY(msg::programOf(t[300]) == msg::App::None);
        QVERIFY(msg::isMain(t[100], t));
        QVERIFY(!msg::isMain(t[101], t));
        QVERIFY(!msg::isMain(t[201], t));
        QVERIFY(!msg::isMain(t[202], t));
        QCOMPARE(msg::mainOf(101, t), 100);
        QCOMPARE(msg::mainOf(103, t), 100); // a tray item or notification from WeChatAppEx is its WeChat's
        QCOMPARE(msg::mainOf(201, t), 200);
        QCOMPARE(msg::mainOf(300, t), 0);
        QList<qint64> pids;
        for (const auto &p : msg::mains(t))
            pids.append(p.pid);
        QCOMPARE(pids, (QList<qint64>{100, 200, 400}));
    }

    void namesFromText() {
        QVERIFY(msg::appFromText("wechat") == msg::App::WeChat);
        QVERIFY(msg::appFromText("微信") == msg::App::WeChat);
        QVERIFY(msg::appFromText("com.tencent.wechat") == msg::App::WeChat);
        QVERIFY(msg::appFromText("WeChatAppEx") == msg::App::None);
        QVERIFY(msg::appFromText("QQ") == msg::App::Qq);
        QVERIFY(msg::appFromText("qq") == msg::App::Qq);
        QVERIFY(msg::appFromText("QQ音乐") == msg::App::None);
        QVERIFY(msg::appFromText("qqmusic") == msg::App::None);
        QVERIFY(msg::appFromText("Discover 通知") == msg::App::None);
    }

    // 岛仔 desktop.rs three_or_more_instances_never_rebind_to_another_or_the_last_instance, and the pid-reuse guard
    void numbersByStartOrderAndNeverRebinds() {
        msg::ProcTable t = table({proc(300, 1, 900, "wechat"), proc(100, 1, 500, "wechat"), proc(200, 1, 700, "wechat"),
                                  proc(50, 1, 800, "qq")});
        MessengersProvider p(QDBusConnection(QString()), {});
        p.setProcSource([&t] { return t; });
        p.rescan();
        QCOMPARE(p.instances().size(), 4);
        QCOMPARE(at(p, 0).value("id").toString(), QString("wechat-100-500"));
        QCOMPARE(at(p, 0).value("index").toInt(), 1);
        QCOMPARE(at(p, 1).value("id").toString(), QString("wechat-200-700"));
        QCOMPARE(at(p, 2).value("index").toInt(), 3);
        QCOMPARE(at(p, 3).value("app").toString(), QString("qq"));
        QCOMPARE(at(p, 3).value("index").toInt(), 1);
        QCOMPARE(at(p, 0).value("icon").toUrl(), QUrl("image://appicon/wechat"));
        QCOMPARE(at(p, 0).value("unread").toBool(), false);
        QCOMPARE(at(p, 0).value("count").toInt(), 0);

        // the second one quits: the third keeps its id (its number follows the start order)
        t.remove(200);
        p.rescan();
        QCOMPARE(p.instances().size(), 3);
        QCOMPARE(at(p, 1).value("id").toString(), QString("wechat-300-900"));
        QCOMPARE(at(p, 1).value("index").toInt(), 2);
        QSignalSpy done(&p, &MessengersProvider::activated);
        p.activate("wechat-200-700");
        QCOMPARE(done.size(), 1);
        QCOMPARE(done.at(0).at(1).toString(), QString("gone"));

        // its pid comes back as a new process: a new instance, the old id still goes nowhere
        t.insert(200, proc(200, 1, 1200, "wechat"));
        p.rescan();
        QCOMPARE(at(p, 2).value("id").toString(), QString("wechat-200-1200"));
        p.activate("wechat-200-700");
        QCOMPARE(done.last().at(1).toString(), QString("gone"));
        // two WeChats and no tray item: starting the program again could raise the other account, so no
        p.activate("wechat-100-500");
        QCOMPARE(done.last().at(1).toString(), QString("refused"));
    }

    void fixtureServesTwoWeChatsAndAQq() {
        std::unique_ptr<MessengersProvider> p(MessengersProvider::fromFixture(":/hx-island/messengers.json"));
        QVERIFY(p->fake());
        QCOMPARE(p->instances().size(), 4);
        QCOMPARE(at(*p, 3).value("app").toString(), QString("org.telegram.desktop")); // another message source
        QCOMPARE(at(*p, 3).value("icon").toUrl(), QUrl("image://appicon/org.telegram.desktop"));
        QCOMPARE(at(*p, 3).value("id").toString(), QString("app:org.telegram.desktop"));
        QCOMPARE(at(*p, 0).value("app").toString(), QString("wechat"));
        QCOMPARE(at(*p, 1).value("app").toString(), QString("wechat"));
        QCOMPARE(at(*p, 1).value("index").toInt(), 2);
        QCOMPARE(at(*p, 2).value("app").toString(), QString("qq"));
        QVERIFY(at(*p, 0).value("unread").toBool());
        QCOMPARE(at(*p, 0).value("count").toInt(), 3);
        QVERIFY(at(*p, 1).value("unread").toBool());
        QVERIFY(!at(*p, 2).value("unread").toBool());
        QVERIFY(p->anyUnread());
        QSignalSpy changed(p.get(), &MessengersProvider::instancesChanged);
        QSignalSpy arrived(p.get(), &MessengersProvider::arrived);
        p->activate(at(*p, 0).value("id").toString());
        QVERIFY(!at(*p, 0).value("unread").toBool());
        QCOMPARE(changed.size(), 1);
        p->simulateArrival(at(*p, 2).value("id").toString());
        QCOMPARE(arrived.size(), 1);
        QCOMPARE(arrived.at(0).at(1).toString(), QString("qq"));
        QVERIFY(at(*p, 0).value("unread").toBool()); // newest first: the QQ that just got a message
        QCOMPARE(at(*p, 0).value("app").toString(), QString("qq"));
        p->simulateArrival("app:org.telegram.desktop");
        QCOMPARE(at(*p, 0).value("app").toString(), QString("org.telegram.desktop"));
        QCOMPARE(arrived.last().at(1).toString(), QString("org.telegram.desktop"));
        QCOMPARE(at(*p, 1).value("app").toString(), QString("qq"));
        // excluded in settings: gone from the rail
        p->setExclude({"ORG.TELEGRAM.DESKTOP"});
        QCOMPARE(p->instances().size(), 3);
        QCOMPARE(at(*p, 0).value("app").toString(), QString("qq"));
    }

    void createHonoursTheFakeEnvironment() {
        qputenv("HX_ISLAND_FAKE_MESSENGERS", "1");
        std::unique_ptr<MessengersProvider> p(MessengersProvider::create({}));
        qunsetenv("HX_ISLAND_FAKE_MESSENGERS");
        QVERIFY(p->fake());
        QCOMPARE(p->instances().size(), 4);
        QVERIFY(p->exclude().contains("org.kde.powerdevil")); // the system's notifiers by default
    }

    void liveTrayItemAndNotifications() {
        const QString exe = QStandardPaths::findExecutable("dbus-daemon");
        if (exe.isEmpty())
            QSKIP("no dbus-daemon");
        QProcess daemon;
        daemon.start(exe, {"--session", "--nofork", "--print-address"});
        QVERIFY(daemon.waitForReadyRead(5000));
        const QByteArray address = daemon.readLine().trimmed();
        const auto conn = [&](const char *name) { return QDBusConnection::connectToBus(QString::fromUtf8(address), QString::fromLatin1(name)); };

        QDBusConnection watcherBus = conn("watcher");
        QObject watcherObject;
        auto *watcher = new WatcherAdaptor(&watcherObject);
        QVERIFY(watcherBus.registerObject("/StatusNotifierWatcher", &watcherObject, QDBusConnection::ExportAdaptors));
        QVERIFY(watcherBus.registerService("org.kde.StatusNotifierWatcher"));
        QDBusConnection serverBus = conn("server");
        QObject serverObject;
        auto *server = new NotifyAdaptor(&serverObject);
        QVERIFY(serverBus.registerObject("/org/freedesktop/Notifications", &serverObject, QDBusConnection::ExportAdaptors));
        QVERIFY(serverBus.registerService("org.freedesktop.Notifications"));

        // every connection here is this process: it is the WeChat that owns the item; a second WeChat has none
        const qint64 me = QCoreApplication::applicationPid();
        const msg::ProcTable t = table({proc(me, 1, 500, "wechat"), proc(me + 100000, 1, 900, "wechat")});
        MessengersProvider p(conn("island"), address);
        p.setProcSource([t] { return t; });
        p.start();
        QCOMPARE(p.instances().size(), 2);
        const QString mine = QString("wechat-%1-500").arg(me);
        QCOMPARE(at(p, 0).value("id").toString(), mine);
        QTRY_VERIFY(p.monitoring());

        QDBusConnection appBus = conn("app");
        QObject itemObject;
        auto *item = new ItemAdaptor(&itemObject);
        QVERIFY(appBus.registerObject("/StatusNotifierItem", &itemObject, QDBusConnection::ExportAdaptors));
        QSignalSpy arrived(&p, &MessengersProvider::arrived);
        QSignalSpy done(&p, &MessengersProvider::activated);
        watcher->add(appBus.baseService() + "/StatusNotifierItem");
        QTest::qWait(300); // the item is read (pid, GetAll)
        QVERIFY(!at(p, 0).value("unread").toBool());

        // the icon blinks: unread, one arrival
        item->blink();
        QTest::qWait(50);
        item->blink();
        QTRY_VERIFY(at(p, 0).value("unread").toBool());
        QCOMPARE(arrived.size(), 1);
        QCOMPARE(arrived.at(0).at(0).toString(), mine);
        QVERIFY(!at(p, 1).value("unread").toBool()); // the other account stays read

        // activate raises exactly that item, and reads it
        p.activate(mine);
        QTRY_COMPARE(item->activations, 1);
        QTRY_COMPARE(done.size(), 1);
        QCOMPARE(done.at(0).at(1).toString(), QString("sni"));
        QVERIFY(!at(p, 0).value("unread").toBool());
        QVERIFY(!p.anyUnread());

        // NeedsAttention is a new message
        item->setStatus("NeedsAttention");
        QTRY_VERIFY(at(p, 0).value("unread").toBool());
        QCOMPARE(arrived.size(), 2);
        p.activate(mine);
        QTRY_COMPARE(item->activations, 2);
        QVERIFY(!at(p, 0).value("unread").toBool());
        item->setStatus("Active");
        QTest::qWait(200);
        QVERIFY(!at(p, 0).value("unread").toBool());

        // a notification from this WeChat: unread with a count until the user dismisses it
        QDBusMessage m = QDBusMessage::createMethodCall("org.freedesktop.Notifications", "/org/freedesktop/Notifications",
                                                        "org.freedesktop.Notifications", "Notify");
        m << QString("wechat") << 0u << QString() << QString("someone") << QString("a body")
          << QStringList() << QVariantMap{{"desktop-entry", "wechat"}} << -1;
        const QDBusReply<uint> r = appBus.call(m, QDBus::BlockWithGui);
        QVERIFY(r.isValid());
        QTRY_VERIFY(at(p, 0).value("unread").toBool());
        QTRY_COMPARE(at(p, 0).value("count").toInt(), 1);
        QCOMPARE(arrived.size(), 3);
        emit server->NotificationClosed(r.value(), 2);
        QTRY_VERIFY(!at(p, 0).value("unread").toBool());

        // the item goes: the instance stays (its process runs), activate has no item and two WeChats: refused
        watcher->drop(appBus.baseService() + "/StatusNotifierItem");
        QTest::qWait(200);
        QCOMPARE(p.instances().size(), 2);
        p.activate(mine);
        QTRY_COMPARE(done.last().at(1).toString(), QString("refused"));

        daemon.kill();
        daemon.waitForFinished(2000);
    }

    // every other app: a notification (by its desktop-entry, or its app_name) makes its entry with a count, newest
    // first; a system notifier is left out; a click runs the notification's default action through the server; a
    // tray item of another app that says NeedsAttention is an entry too, raised by its Activate
    void otherAppsAreMessageSources() {
        const QString exe = QStandardPaths::findExecutable("dbus-daemon");
        if (exe.isEmpty())
            QSKIP("no dbus-daemon");
        QProcess daemon;
        daemon.start(exe, {"--session", "--nofork", "--print-address"});
        QVERIFY(daemon.waitForReadyRead(5000));
        const QByteArray address = daemon.readLine().trimmed();
        const auto conn = [&](const char *name) { return QDBusConnection::connectToBus(QString::fromUtf8(address), QStringLiteral("other-") + QString::fromLatin1(name)); };

        QDBusConnection watcherBus = conn("watcher");
        QObject watcherObject;
        auto *watcher = new WatcherAdaptor(&watcherObject);
        QVERIFY(watcherBus.registerObject("/StatusNotifierWatcher", &watcherObject, QDBusConnection::ExportAdaptors));
        QVERIFY(watcherBus.registerService("org.kde.StatusNotifierWatcher"));
        QDBusConnection serverBus = conn("server");
        QObject serverObject;
        auto *server = new NotifyAdaptor(&serverObject);
        auto *manager = new ManagerAdaptor(&serverObject);
        QVERIFY(serverBus.registerObject("/org/freedesktop/Notifications", &serverObject, QDBusConnection::ExportAdaptors));
        QVERIFY(serverBus.registerService("org.freedesktop.Notifications"));

        // this process posts: no WeChat / QQ runs
        const qint64 me = QCoreApplication::applicationPid();
        // and a second Telegram (another -workdir: its own main process 7002, a helper 7003 under it)
        const QString tgExe = "/usr/bin/telegram-desktop";
        const msg::ProcTable t = table({proc(me, 1, 500, "tst_messengers"), proc(7002, 1, 900, "telegram-deskto", tgExe),
                                        proc(7003, 7002, 950, "telegram-deskto", tgExe)});
        MessengersProvider p(conn("island"), address);
        p.setProcSource([t] { return t; });
        p.start();
        QCOMPARE(p.instances().size(), 0);
        QTRY_VERIFY(p.monitoring());
        QSignalSpy arrived(&p, &MessengersProvider::arrived);
        QSignalSpy done(&p, &MessengersProvider::activated);

        QDBusConnection appBus = conn("app");
        const auto notify = [&](const QString &appName, const QVariantMap &hints, const QStringList &actions = {}) {
            QDBusMessage m = QDBusMessage::createMethodCall("org.freedesktop.Notifications", "/org/freedesktop/Notifications",
                                                            "org.freedesktop.Notifications", "Notify");
            m << appName << 0u << QString() << QString("someone") << QString("a body") << actions << hints << -1;
            const QDBusReply<uint> r = appBus.call(m, QDBus::BlockWithGui);
            return r.isValid() ? r.value() : 0u;
        };
        const uint tg = notify("Telegram Desktop", {{"desktop-entry", "org.telegram.desktop"}}, {"default", "查看"});
        QVERIFY(tg);
        QTRY_COMPARE(p.instances().size(), 1);
        QCOMPARE(at(p, 0).value("id").toString(), QString("app:org.telegram.desktop"));
        QCOMPARE(at(p, 0).value("app").toString(), QString("org.telegram.desktop"));
        QCOMPARE(at(p, 0).value("index").toInt(), 1);
        QCOMPARE(at(p, 0).value("icon").toUrl(), QUrl("image://appicon/org.telegram.desktop"));
        QTRY_COMPARE(at(p, 0).value("count").toInt(), 1);
        QCOMPARE(arrived.size(), 1);
        QCOMPARE(arrived.at(0).at(1).toString(), QString("org.telegram.desktop"));
        notify("Telegram Desktop", {{"desktop-entry", "org.telegram.desktop.desktop"}}); // the same app
        QTRY_COMPARE(at(p, 0).value("count").toInt(), 2);
        QCOMPARE(p.instances().size(), 1);

        // by app_name only (no desktop-entry), then newest first
        notify("discord", {});
        QTRY_COMPARE(p.instances().size(), 2);
        QCOMPARE(at(p, 0).value("app").toString(), QString("discord"));
        QCOMPARE(at(p, 1).value("app").toString(), QString("org.telegram.desktop"));

        // the system's own notifiers: no entry, no light
        const int lights = int(arrived.size());
        notify("Power Management", {{"desktop-entry", "org.kde.powerdevil"}});
        notify("Discover", {{"desktop-entry", "org.kde.discover.notifier"}});
        notify("HX-Island", {});
        QTest::qWait(300);
        QCOMPARE(p.instances().size(), 2);
        QCOMPARE(int(arrived.size()), lights);

        // the user dismisses discord's: read; its poster (this process) runs, so the entry stays
        emit server->NotificationClosed(notify("discord", {}), 2);
        QTest::qWait(100);

        // a click on Telegram: its newest notification's default action through the server
        p.activate("app:org.telegram.desktop");
        QTRY_COMPARE(done.size(), 1);
        QCOMPARE(done.at(0).at(1).toString(), QString("action"));
        QCOMPARE(manager->invoked.size(), 1);
        QCOMPARE(manager->invoked.at(0).first, tg);
        QCOMPARE(manager->invoked.at(0).second, QString("default"));
        QCOMPARE(at(p, 1).value("unread").toBool(), false);
        QCOMPARE(at(p, 1).value("count").toInt(), 0);

        // another app's tray item asks for attention: an entry (newest first), raised by Activate
        QObject itemObject;
        auto *item = new ItemAdaptor(&itemObject);
        item->idValue = "org.kde.kdeconnect.daemon";
        QVERIFY(appBus.registerObject("/StatusNotifierItem", &itemObject, QDBusConnection::ExportAdaptors));
        watcher->add(appBus.baseService() + "/StatusNotifierItem");
        QTest::qWait(300);
        QCOMPARE(p.instances().size(), 2); // Active: not a message
        item->setStatus("NeedsAttention");
        QTRY_COMPARE(p.instances().size(), 3);
        QCOMPARE(at(p, 0).value("id").toString(), QString("app:org.kde.kdeconnect.daemon"));
        QVERIFY(at(p, 0).value("unread").toBool());
        QCOMPARE(at(p, 0).value("count").toInt(), -1);
        QCOMPARE(arrived.last().at(1).toString(), QString("org.kde.kdeconnect.daemon"));
        item->blink(); // other apps' icon changes are no message
        p.activate("app:org.kde.kdeconnect.daemon");
        QTRY_COMPARE(item->activations, 1);
        QTRY_COMPARE(done.last().at(1).toString(), QString("sni"));
        QVERIFY(!at(p, 0).value("unread").toBool());

        // excluded later (the settings list): gone from the rail, anyUnread ignores it
        notify("discord", {});
        QTRY_VERIFY(p.anyUnread());
        p.setExclude({"discord"});
        QVERIFY(!p.anyUnread());
        for (const QVariant &v : p.instances())
            QVERIFY(v.toMap().value("app").toString() != "discord");

        // two instances of one app, told apart by their main process: one entry each, numbered in start order
        const int before = int(p.instances().size());
        notify("Telegram Desktop", {{"desktop-entry", "org.telegram.desktop"}, {"sender-pid", qint64(7002)}});
        QTRY_COMPARE(int(p.instances().size()), before + 1);
        QCOMPARE(at(p, 0).value("id").toString(), QString("app:org.telegram.desktop#7002"));
        QCOMPARE(at(p, 0).value("app").toString(), QString("org.telegram.desktop"));
        QCOMPARE(at(p, 0).value("count").toInt(), 1);
        notify("Telegram Desktop", {{"desktop-entry", "org.telegram.desktop"}, {"sender-pid", qint64(7003)}}); // its helper
        QTRY_COMPARE(at(p, 0).value("count").toInt(), 2);
        QCOMPARE(int(p.instances().size()), before + 1);
        int indexOfFirst = 0, indexOfSecond = 0;
        for (const QVariant &v : p.instances()) {
            const QVariantMap m = v.toMap();
            if (m.value("id") == "app:org.telegram.desktop")
                indexOfFirst = m.value("index").toInt();
            if (m.value("id") == "app:org.telegram.desktop#7002")
                indexOfSecond = m.value("index").toInt();
        }
        QCOMPARE(indexOfFirst, 1); // this process started before 7002
        QCOMPARE(indexOfSecond, 2);
        notify("Telegram Desktop", {{"desktop-entry", "org.telegram.desktop"}}); // the first one again
        QTRY_COMPARE(at(p, 0).value("id").toString(), QString("app:org.telegram.desktop"));
        QCOMPARE(int(p.instances().size()), before + 1);

        daemon.kill();
        daemon.waitForFinished(2000);
    }
};

QTEST_GUILESS_MAIN(TstMessengers)
#include "tst_messengers.moc"
