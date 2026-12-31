// notify against a real bus: a private dbus-daemon, a fake notification server owning org.freedesktop.Notifications
// on it, and apps calling Notify. The provider only watches (BecomeMonitor): the server still answers every call,
// and the inbox and 复制 cards follow what the server says (ids, NotificationClosed, ActionInvoked). Skipped
// when dbus-daemon is not installed
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QProcess>
#include <QStandardPaths>
#include <QTest>

#include "providers/notify_provider.h"

using island::NotifyProvider;

class FakeServer;

class FdoAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Notifications")
public:
    explicit FdoAdaptor(QObject *parent) : QDBusAbstractAdaptor(parent) {}
    uint next = 0;
    int calls = 0;
public slots:
    uint Notify(const QString &, uint replaces, const QString &, const QString &, const QString &, const QStringList &,
                const QVariantMap &, int) {
        ++calls;
        return replaces ? replaces : ++next;
    }
    void CloseNotification(uint id) { emit NotificationClosed(id, 3); }
signals:
    void NotificationClosed(uint id, uint reason);
    void ActionInvoked(uint id, const QString &action);
};

class KdeAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.NotificationManager")
public:
    KdeAdaptor(QObject *parent, FdoAdaptor *fdo) : QDBusAbstractAdaptor(parent), m_fdo(fdo) {}
    QList<QPair<uint, QString>> invoked;
public slots:
    void InvokeAction(uint id, const QString &key) {
        invoked.append({id, key});
        emit m_fdo->ActionInvoked(id, key);
    }

private:
    FdoAdaptor *m_fdo;
};

class TstNotifyBus : public QObject {
    Q_OBJECT
    QProcess m_daemon;
    QByteArray m_address;
    QObject m_serverObject;
    FdoAdaptor *m_fdo = nullptr;
    KdeAdaptor *m_kde = nullptr;

    QDBusConnection conn(const QString &name) { return QDBusConnection::connectToBus(QString::fromUtf8(m_address), name); }

    uint notify(QDBusConnection app, const QString &appName, const QString &summary, const QString &body,
                const QVariantMap &hints = {}, uint replaces = 0, const QStringList &actions = {}) {
        QDBusMessage m = QDBusMessage::createMethodCall("org.freedesktop.Notifications", "/org/freedesktop/Notifications",
                                                        "org.freedesktop.Notifications", "Notify");
        m << appName << replaces << QString() << summary << body << actions << hints << -1;
        // the server lives in this thread: keep its events running while the call waits
        const QDBusReply<uint> r = app.call(m, QDBus::BlockWithGui);
        return r.isValid() ? r.value() : 0;
    }

    static std::optional<island::Card> card(const NotifyProvider &p, const QString &id) {
        for (const auto &c : p.cards())
            if (c.id == id)
                return c;
        return std::nullopt;
    }

private slots:
    void initTestCase() {
        const QString exe = QStandardPaths::findExecutable("dbus-daemon");
        if (exe.isEmpty())
            QSKIP("no dbus-daemon");
        m_daemon.start(exe, {"--session", "--nofork", "--print-address"});
        QVERIFY(m_daemon.waitForReadyRead(5000));
        m_address = m_daemon.readLine().trimmed();
        QVERIFY(!m_address.isEmpty());
        QDBusConnection server = conn("server");
        QVERIFY(server.isConnected());
        m_fdo = new FdoAdaptor(&m_serverObject);
        m_kde = new KdeAdaptor(&m_serverObject, m_fdo);
        QVERIFY(server.registerObject("/org/freedesktop/Notifications", &m_serverObject, QDBusConnection::ExportAdaptors));
        QVERIFY(server.registerService("org.freedesktop.Notifications"));
    }

    void cleanupTestCase() {
        m_daemon.kill();
        m_daemon.waitForFinished(2000);
    }

    void inboxFollowsTheServer() {
        NotifyProvider p(conn("island1"), m_address, {});
        QTRY_VERIFY(p.monitoring());
        QDBusConnection wechat = conn("wechat");
        QDBusConnection qq = conn("qq");
        const uint a = notify(wechat, "WeChat", "妈妈", "晚上回来吃饭吗", {{"desktop-entry", "wechat"}}, 0, {"default", "打开"});
        notify(qq, "QQ", "小唐", "在吗", {{"desktop-entry", "qq"}});
        const uint c = notify(wechat, "WeChat", "开发群", "PR 合了", {{"desktop-entry", "wechat"}});
        QVERIFY(a && c);
        QTRY_COMPARE(card(p, "notify/inbox").value_or(island::Card{}).value, QString("3"));
        auto inbox = *card(p, "notify/inbox");
        QCOMPARE(inbox.items.size(), 2);
        QCOMPARE(inbox.items[0].toMap().value("app").toString(), QString("wechat")); // newest app first
        QCOMPARE(inbox.items[0].toMap().value("unread").toInt(), 2);
        QVERIFY(inbox.items[0].toMap().value("rows").toList()[0].toMap().value("body").toString().isEmpty());
        QCOMPARE(m_fdo->calls, 3); // the server got every call: the monitor took nothing away

        // the same notification updated in place, then dismissed by the user
        notify(wechat, "WeChat", "开发群", "PR 合了 (2)", {{"desktop-entry", "wechat"}}, c);
        QTest::qWait(150);
        QCOMPARE(card(p, "notify/inbox")->value, QString("3"));
        emit m_fdo->NotificationClosed(c, 1); // only expired: still unread
        QTest::qWait(150);
        QCOMPARE(card(p, "notify/inbox")->value, QString("3"));
        emit m_fdo->NotificationClosed(c, 2);
        QTRY_COMPARE(card(p, "notify/inbox")->value, QString("2"));

        // a tap on WeChat on the island: Plasma's InvokeAction with the newest notification that has a default
        p.activate("notify/inbox", "open:wechat");
        QTRY_COMPARE(m_kde->invoked.size(), 1);
        QCOMPARE(m_kde->invoked[0], qMakePair(a, QString("default")));
        QCOMPARE(card(p, "notify/inbox")->value, QString("1"));
        p.activate("notify/inbox", "clear");
        QVERIFY(!card(p, "notify/inbox"));
    }

    void verificationCodeCard() {
        NotifyProvider p(conn("island2"), m_address, {.showBody = true, .otpHideMs = 400, .ignore = {}});
        QTRY_VERIFY(p.monitoring());
        QDBusConnection bank = conn("bank");
        notify(bank, "腾讯云", "【腾讯云】", "验证码：482910，5分钟内有效");
        QTRY_VERIFY(card(p, "notify/otp").has_value());
        const auto otp = *card(p, "notify/otp");
        QCOMPARE(otp.value, QString("482910"));
        QCOMPARE(otp.urgency, 2);
        // previews never show the code, even with bodies on
        const auto rows = card(p, "notify/inbox")->items[0].toMap().value("rows").toList();
        QCOMPARE(rows[0].toMap().value("body").toString(), QString("验证码：4****0，5分钟内有效"));
        p.activate("notify/otp", "copy"); // no GUI here: through Klipper, which is absent on this bus
        QVERIFY(card(p, "notify/otp")->active);
        QTRY_VERIFY_WITH_TIMEOUT(!card(p, "notify/otp").has_value(), 2000); // hid itself
    }

    void ignoredAndTransient() {
        NotifyProvider p(conn("island3"), m_address, {.showBody = false, .otpHideMs = 60000, .ignore = {"spam"}});
        QTRY_VERIFY(p.monitoring());
        QDBusConnection app = conn("app3");
        notify(app, "spam", "buy", "now");
        notify(app, "Volume", "50%", "", {{"transient", true}});
        notify(app, "Konsole", "命令完成", "make");
        QTRY_VERIFY(card(p, "notify/inbox").has_value());
        QCOMPARE(card(p, "notify/inbox")->value, QString("1"));
        QCOMPARE(card(p, "notify/inbox")->title, QString("Konsole"));
    }
};

QTEST_GUILESS_MAIN(TstNotifyBus)
#include "tst_notify_bus.moc"
