// notify against a real bus: a private dbus-daemon, a fake notification server owning org.freedesktop.Notifications
// on it, and apps calling Notify. The provider only watches (BecomeMonitor): the server still answers every call,
// and the inbox and 复制 cards follow what the server says (ids, NotificationClosed, ActionInvoked). Skipped
// when dbus-daemon is not installed
#include <QDBusAbstractAdaptor>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QElapsedTimer>
#include <QSignalSpy>
#include <QProcess>
#include <QStandardPaths>
#include <QTest>

#include "core/config.h"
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

// an app listening for what the notification server tells it
class Listener : public QObject {
    Q_OBJECT
public:
    QList<QPair<uint, QString>> actions;
    QList<QPair<uint, uint>> closedIds;
public slots:
    void invoked(uint id, const QString &key) { actions.append({id, key}); }
    void closed(uint id, uint reason) { closedIds.append({id, reason}); }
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
                const QVariantMap &hints = {}, uint replaces = 0, const QStringList &actions = {}, int timeout = -1) {
        QDBusMessage m = QDBusMessage::createMethodCall("org.freedesktop.Notifications", "/org/freedesktop/Notifications",
                                                        "org.freedesktop.Notifications", "Notify");
        m << appName << replaces << QString() << summary << body << actions << hints << timeout;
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
    // blind review C #4: with the defaults (banner "auto", takeover off) Plasma pops each notification, so the
    // island does not drop a second banner; it does while it owns the server; an explicit true / false wins
    void bannerDefaultsToTakeoverOnly() {
        const auto def = island::NotifySettings::from(island::Config::defaults());
        QVERIFY(def.bannerAuto);
        QVERIFY(!def.showsBanner(false));
        QVERIFY(def.showsBanner(true));
        QCOMPARE(def.bannerMs, 4500);
        const auto on = island::NotifySettings::from(island::Config::fromJson(R"({"providers":{"notify":{"banner":true,"banner_s":12}}})"));
        QVERIFY(on.showsBanner(false));
        QCOMPARE(on.bannerMs, 12000);
        const auto off = island::NotifySettings::from(island::Config::fromJson(R"({"providers":{"notify":{"banner":false}}})"));
        QVERIFY(!off.showsBanner(true));
    }
    // #119: 邮箱 › 验证码高亮 / 验证码隐藏 are the notify provider's otp / otp_hide_s
    void otpSettingsAreRead() {
        const auto def = island::NotifySettings::from(island::Config::defaults());
        QVERIFY(def.otp);
        QCOMPARE(def.otpHideMs, 60000);
        const auto off = island::NotifySettings::from(island::Config::fromJson(R"({"providers":{"notify":{"otp":false,"otp_hide_s":120}}})"));
        QVERIFY(!off.otp);
        QCOMPARE(off.otpHideMs, 120000);
    }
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

    // connecting (open, Hello, BecomeMonitor) runs off the GUI thread: the constructor returns at once, ready() and
    // isActive() follow; destroying it while it connects leaks nothing and calls nothing (#117 row 9)
    void monitorConnectsWithoutBlocking() {
        QElapsedTimer t;
        t.start();
        island::NotifyMonitor m(m_address, QString());
        QVERIFY(t.elapsed() < 50);
        QVERIFY(m.isConnecting());
        QVERIFY(!m.isActive());
        QSignalSpy ready(&m, &island::NotifyMonitor::ready);
        QTRY_COMPARE(ready.count(), 1);
        QVERIFY(m.isActive());
        for (int i = 0; i < 5; ++i)
            delete new island::NotifyMonitor(m_address, QString());
        island::NotifyMonitor bad(QByteArray("unix:path=/nonexistent/bus"), QString());
        QSignalSpy failed(&bad, &island::NotifyMonitor::failed);
        QTRY_COMPARE(failed.count(), 1);
        QVERIFY(!bad.isActive());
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
        QCOMPARE(rows[0].toMap().value("body").toString(), QString("验证码：••••••，5分钟内有效"));
        p.activate("notify/otp", "copy"); // no GUI here: through Klipper, which is absent on this bus
        QVERIFY(card(p, "notify/otp")->active);
        QTRY_VERIFY_WITH_TIMEOUT(!card(p, "notify/otp").has_value(), 2000); // hid itself
    }

    // every notification drops down in full: markup made safe, the picture, the app's actions going back to it
    void bannerCarriesEverything() {
        NotifyProvider p(conn("island4"), m_address, {.showBody = true, .otpHideMs = 60000, .ignore = {}});
        QTRY_VERIFY(p.monitoring());
        QDBusConnection mail = conn("mail4");
        QDBusArgument img;
        img.beginStructure();
        const QByteArray px(2 * 2 * 4, char(0x7f));
        img << 2 << 2 << 8 << true << 8 << 4 << px;
        img.endStructure();
        const QString body = "会议改到 <b>15:00</b><img src=\"x\"/> 详情 <a href=\"https://hx.example/m/1\">链接</a>\n第二行";
        const uint id = notify(mail, "Thunderbird", "小唐", body,
                               {{"desktop-entry", "thunderbird"}, {"image-data", QVariant::fromValue(img)}}, 0,
                               {"default", "", "reply", "回复", "mark-read", "标记已读"}, 5000);
        QVERIFY(id);
        QTRY_VERIFY(card(p, "notify/banner").has_value());
        const auto b = *card(p, "notify/banner");
        QCOMPARE(b.subtitle, QString("小唐"));
        QCOMPARE(b.detail.value("rich").toString(),
                 QString("会议改到 <b>15:00</b> 详情 <a href=\"https://hx.example/m/1\">链接</a><br>第二行"));
        QVERIFY(b.detail.value("image").toString().startsWith("data:image/png;base64,"));
        QCOMPARE(b.detail.value("timeoutMs").toInt(), 5000);
        QVERIFY(b.detail.value("hasDefault").toBool());
        QCOMPARE(b.actions.size(), 2);
        QCOMPARE(b.actions[0].id, QString("act:reply"));
        QCOMPARE(b.actions[0].label, QString("回复"));
        // the history keeps it too
        QCOMPARE(card(p, "notify/inbox")->value, QString("1"));

        // 回复: through the server (Plasma's InvokeAction), which tells the app; the banner leaves
        m_kde->invoked.clear();
        p.activate("notify/banner", "act:reply");
        QTRY_COMPARE(m_kde->invoked.size(), 1);
        QCOMPARE(m_kde->invoked[0], qMakePair(id, QString("reply")));
        QVERIFY(!card(p, "notify/banner").has_value());
        p.activate("notify/banner", "act:nonsense"); // nothing to act on
    }

    // #z3: by default the banner hides the body; a code is masked even with 验证码高亮 off (then there is no 复制 card)
    void bannerPrivacyByDefault() {
        NotifyProvider p(conn("island8"), m_address, {.showBody = false, .otpHideMs = 60000, .otp = false, .ignore = {}});
        QTRY_VERIFY(p.monitoring());
        QDBusConnection app = conn("app8");
        notify(app, "微信", "【腾讯云】验证码 482910", "验证码：482910，5分钟内有效。妈妈：晚上回家吃饭吗");
        QTRY_VERIFY(card(p, "notify/banner").has_value());
        const auto b = *card(p, "notify/banner");
        QVERIFY(!card(p, "notify/otp").has_value());
        QCOMPARE(b.title, QString("微信"));
        QVERIFY(b.subtitle.isEmpty()); // the sender line goes too; only 微信 · 有新消息
        QCOMPARE(b.value, QString("有新消息"));
        QVERIFY(b.detail.value("rich").toString().isEmpty());
        QVERIFY(b.detail.value("bodyHidden").toBool());
        const auto rows = card(p, "notify/inbox")->items[0].toMap().value("rows").toList();
        QVERIFY(!rows[0].toMap().value("summary").toString().contains("482910"));
    }
    void bannerExpiresDismissesAndRespectsDnd() {
        NotifyProvider p(conn("island5"), m_address, {.showBody = false, .otpHideMs = 60000, .ignore = {}, .dnd = true});
        QTRY_VERIFY(p.monitoring());
        QDBusConnection app = conn("app5");
        notify(app, "Konsole", "命令完成", "make");
        QTRY_VERIFY(card(p, "notify/inbox").has_value());
        QVERIFY(!card(p, "notify/banner").has_value()); // Do Not Disturb: the history only
        const uint crit = notify(app, "电源", "电量严重不足", "4%", {{"urgency", QVariant::fromValue(uchar(2))}});
        QTRY_VERIFY(card(p, "notify/banner").has_value());
        QVERIFY(card(p, "notify/banner")->detail.value("critical").toBool());
        QCOMPARE(card(p, "notify/banner")->detail.value("timeoutMs").toInt(), 0);
        p.activate("notify/banner", "expire:" + QString::number(crit + 100)); // another banner's countdown
        QVERIFY(card(p, "notify/banner").has_value());
        p.activate("notify/banner", "dismiss");
        QVERIFY(!card(p, "notify/banner").has_value());

        NotifyProvider q(conn("island6"), m_address, {.showBody = false, .otpHideMs = 60000, .ignore = {}});
        QTRY_VERIFY(q.monitoring());
        const uint a = notify(app, "Konsole", "一", "1");
        QTRY_VERIFY(card(q, "notify/banner").has_value());
        p.activate("notify/banner", "expire"); // the other provider: nothing
        q.activate("notify/banner", "expire:" + QString::number(a));
        QVERIFY(!card(q, "notify/banner").has_value());
        // the app withdraws it (reason 3): the banner goes too
        const uint b = notify(app, "Konsole", "二", "2");
        QTRY_VERIFY(card(q, "notify/banner").has_value());
        emit m_fdo->NotificationClosed(b, 3);
        QTRY_VERIFY(!card(q, "notify/banner").has_value());
    }

    // 接管系统通知: with the name taken the island stays a mirror; on a bus where it is free the island is the server,
    // and the app hears ActionInvoked and NotificationClosed from it
    void takeoverOnlyWhenFree() {
        NotifyProvider mirror(conn("island7"), m_address, {.showBody = false, .otpHideMs = 60000, .ignore = {}, .takeover = true});
        QTRY_VERIFY(mirror.monitoring());
        QVERIFY(!mirror.serving());
        QCOMPARE(conn("probe7").interface()->serviceOwner("org.freedesktop.Notifications").value(),
                 QDBusConnection(conn("server")).baseService());

        QProcess daemon;
        daemon.start(QStandardPaths::findExecutable("dbus-daemon"), {"--session", "--nofork", "--print-address"});
        QVERIFY(daemon.waitForReadyRead(5000));
        const QByteArray addr = daemon.readLine().trimmed();
        QDBusConnection islandBus = QDBusConnection::connectToBus(QString::fromUtf8(addr), "island8");
        {
            NotifyProvider owner(islandBus, addr, {.showBody = false, .otpHideMs = 60000, .ignore = {}, .takeover = true});
            QTRY_VERIFY(owner.serving());
            QDBusConnection app = QDBusConnection::connectToBus(QString::fromUtf8(addr), "app8");
            Listener heard;
            QVERIFY(app.connect("org.freedesktop.Notifications", "/org/freedesktop/Notifications", "org.freedesktop.Notifications",
                                "ActionInvoked", &heard, SLOT(invoked(uint, QString))));
            QVERIFY(app.connect("org.freedesktop.Notifications", "/org/freedesktop/Notifications", "org.freedesktop.Notifications",
                                "NotificationClosed", &heard, SLOT(closed(uint, uint))));
            const QDBusReply<QStringList> caps = app.call(QDBusMessage::createMethodCall(
                "org.freedesktop.Notifications", "/org/freedesktop/Notifications", "org.freedesktop.Notifications", "GetCapabilities"),
                QDBus::BlockWithGui);
            QVERIFY(caps.value().contains("actions"));
            const uint id = notify(app, "Spectacle", "截图已保存", "/tmp/a.png", {{"desktop-entry", "org.kde.spectacle"}}, 0,
                                   {"open", "打开"});
            QVERIFY(id);
            QTRY_VERIFY(card(owner, "notify/banner").has_value());
            QCOMPARE(card(owner, "notify/banner")->detail.value("id").toUInt(), id);
            owner.activate("notify/banner", "act:open");
            QTRY_COMPARE(heard.actions.size(), 1);
            QCOMPARE(heard.actions[0], qMakePair(id, QString("open")));
            QTRY_COMPARE(heard.closedIds.size(), 1);
            QCOMPARE(heard.closedIds[0], qMakePair(id, 2u));
            // an expired one is closed with reason 1
            const uint id2 = notify(app, "Konsole", "完成", "", {}, 0, {}, 3000);
            QTRY_VERIFY(card(owner, "notify/banner").has_value());
            owner.activate("notify/banner", "expire:" + QString::number(id2));
            QTRY_COMPARE(heard.closedIds.size(), 2);
            QCOMPARE(heard.closedIds[1], qMakePair(id2, 1u));
            // the inbox (#117): dismissing one, 全部已读 and opening a group are the user dismissing them (2), so the
            // apps drop their unread state and the ids leave the server's open set
            const uint id3 = notify(app, "Telegram", "新消息", "a", {}, 0, {}, 0);
            const uint id4 = notify(app, "Telegram", "新消息", "b", {}, 0, {}, 0);
            const uint id5 = notify(app, "Thunderbird", "邮件", "c", {}, 0, {}, 0);
            QTRY_VERIFY(card(owner, "notify/inbox").has_value());
            owner.activate("notify/inbox", "dismiss:" + QString::number(id3));
            QTRY_VERIFY(heard.closedIds.contains(qMakePair(id3, 2u)));
            owner.activate("notify/inbox", "clear");
            QTRY_VERIFY(heard.closedIds.contains(qMakePair(id4, 2u)));
            QTRY_VERIFY(heard.closedIds.contains(qMakePair(id5, 2u)));
            QVERIFY(!card(owner, "notify/inbox").has_value());
            const uint id6 = notify(app, "Telegram", "新消息", "d", {}, 0, {}, 0);
            const uint id7 = notify(app, "Telegram", "新消息", "e", {}, 0, {}, 0);
            QTRY_VERIFY(card(owner, "notify/inbox").has_value());
            const QString group = card(owner, "notify/inbox")->items.first().toMap().value("app").toString();
            owner.activate("notify/inbox", "open:" + group);
            QTRY_VERIFY(heard.closedIds.contains(qMakePair(id6, 2u)));
            QTRY_VERIFY(heard.closedIds.contains(qMakePair(id7, 2u)));
            for (const auto &c : std::as_const(heard.closedIds))
                QCOMPARE(heard.closedIds.count(c), 1); // each closed once
        }
        // the island let go: the name is free again
        QTRY_VERIFY(!islandBus.interface()->isServiceRegistered("org.freedesktop.Notifications").value());
        daemon.kill();
        daemon.waitForFinished(2000);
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
