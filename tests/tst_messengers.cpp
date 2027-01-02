// messengers: which processes are a WeChat / QQ instance and how they are numbered (岛仔 src/messenger identity:
// start order, no rebind when another instance quits, a reused pid is a new instance), the fixture the UI is built
// against, and the live provider against a private dbus-daemon: a fake StatusNotifierWatcher + item owned by this
// process (so GetConnectionUnixProcessID names it) and a fake notification server. Skips the bus part when
// dbus-daemon is not installed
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
        QCOMPARE(p->instances().size(), 3);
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
        QVERIFY(at(*p, 2).value("unread").toBool());
    }

    void createHonoursTheFakeEnvironment() {
        qputenv("HX_ISLAND_FAKE_MESSENGERS", "1");
        std::unique_ptr<MessengersProvider> p(MessengersProvider::create({}));
        qunsetenv("HX_ISLAND_FAKE_MESSENGERS");
        QVERIFY(p->fake());
        QCOMPARE(p->instances().size(), 3);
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
};

QTEST_GUILESS_MAIN(TstMessengers)
#include "tst_messengers.moc"
