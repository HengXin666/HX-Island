// dbus: Cards() JSON parsing, remote id prefixing, Push() cards with expiry without a bus; Features() and the
// approval input's Answer through a private dbus-daemon
#include <QDBusPendingReply>
#include <QDBusUnixFileDescriptor>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <unistd.h>

#include "core/card.h"
#include "providers/dbus_provider.h"

// an app on the bus with one approval card that asks for a password
class FakeApp : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.hx.Island1.Provider")
public slots:
    Q_SCRIPTABLE QString Cards() {
        return R"([{"id":"c1","kind":"approval","urgency":2,"input":{"prompt":"密码:","secret":true}}])";
    }
    Q_SCRIPTABLE void Activate(const QString &, const QString &) {}
    Q_SCRIPTABLE void Answer(const QString &cardId, const QDBusUnixFileDescriptor &fd) {
        char buf[64] = {};
        const ssize_t n = ::read(fd.fileDescriptor(), buf, sizeof buf - 1);
        answered = cardId + QLatin1Char('=') + QString::fromUtf8(buf, n > 0 ? int(n) : 0);
    }
signals:
    Q_SCRIPTABLE void Changed();

public:
    QString answered;
};

class TstDbus : public QObject {
    Q_OBJECT
private slots:
    void parsesCardsJson() {
        const QByteArray json = R"([{"id":"build","kind":"progress","title":"构建","progress":0.4,"urgency":2,
            "actions":[{"id":"cancel","label":"取消","style":"danger"},{"label":"no id"}],"updatedAt":5},
            {"title":"no id"}, 3, {"id":"x","urgency":9,"level":4}])";
        QString err;
        const auto cards = island::cardsFromJson(json, &err);
        QVERIFY(err.isEmpty());
        QCOMPARE(cards.size(), 2);
        QCOMPARE(cards[0].kind, QString("progress"));
        QCOMPARE(cards[0].progress, 0.4);
        QCOMPARE(cards[0].actions.size(), 1);
        QCOMPARE(cards[0].actions[0].style, QString("danger"));
        QCOMPARE(cards[1].urgency, 3);
        QCOMPARE(cards[1].level, 1.0);
        QCOMPARE(cards[1].progress, -1.0);
    }

    void rejectsNonArrays() {
        QString err;
        QVERIFY(island::cardsFromJson(R"({"id":"x"})", &err).isEmpty());
        QVERIFY(!err.isEmpty());
        QVERIFY(island::cardsFromJson("[", &err).isEmpty());
    }

    void prefixesRemoteIds() {
        const auto cards = island::remoteCards("ArchGuard", R"([{"id":"pending","kind":"approval"}])");
        QCOMPARE(cards.size(), 1);
        QCOMPARE(cards[0].id, QString("dbus:ArchGuard/pending"));
        QCOMPARE(cards[0].provider, QString("dbus:ArchGuard"));
    }

    void pushedCardDefaults() {
        const auto c = island::pushedCard(R"({"title":"hi","urgency":2})", "p1", 42);
        QCOMPARE(c.id, QString("dbus:push/p1"));
        QCOMPARE(c.updatedAt, qint64(42));
        QCOMPARE(c.actions.size(), 1);
        QCOMPARE(c.actions[0].id, QString("dismiss"));
    }

    void inputOnlyOnApprovals() {
        const auto cards = island::cardsFromJson(
            R"([{"id":"a","kind":"approval","input":{"prompt":"密码:","secret":true}},{"id":"s","input":{"prompt":"x"}}])");
        QCOMPARE(cards[0].input.value("prompt").toString(), QString("密码:"));
        QVERIFY(cards[0].input.value("secret").toBool());
        QVERIFY(cards[1].input.isEmpty());
        QCOMPARE(cards[0].toVariantMap().value("input").toMap().value("prompt").toString(), QString("密码:"));
    }

    // who asked (HX-ArchGuard's requester) is kept on approvals only and reaches QML as its own role
    void requesterOnlyOnApprovals() {
        const auto cards = island::cardsFromJson(
            R"([{"id":"a","kind":"approval","requester":{"name":"微信","process":"wechat","pid":42}},)"
            R"({"id":"s","requester":{"name":"x"}}])");
        QCOMPARE(cards[0].requester.value("name").toString(), QString("微信"));
        QCOMPARE(cards[0].requester.value("pid").toInt(), 42);
        QVERIFY(cards[1].requester.isEmpty());
        QCOMPARE(cards[0].toVariantMap().value("requester").toMap().value("process").toString(), QString("wechat"));
    }

    void answerTravelsThroughAPipe() {
        const QString daemon = QStandardPaths::findExecutable("dbus-daemon");
        if (daemon.isEmpty())
            QSKIP("no dbus-daemon");
        QProcess bus;
        bus.start(daemon, {"--session", "--nofork", "--print-address"});
        QVERIFY(bus.waitForReadyRead(5000));
        const QString address = QString::fromUtf8(bus.readLine()).trimmed();
        {
            QDBusConnection app = QDBusConnection::connectToBus(address, "app");
            QDBusConnection isl = QDBusConnection::connectToBus(address, "island");
            QVERIFY(app.isConnected() && isl.isConnected());
            FakeApp fake;
            app.registerObject("/org/hx/Island1/Provider", &fake, QDBusConnection::ExportScriptableContents);
            QVERIFY(app.registerService("org.hx.Island1.Provider.fake"));
            island::DbusProvider p(isl, nullptr);
            QTRY_COMPARE_WITH_TIMEOUT(p.cards().size(), 1, 5000);
            QCOMPARE(p.cards()[0].id, QString("dbus:fake/c1"));
            QVERIFY(!p.cards()[0].input.isEmpty());

            // both ends live on this thread: call asynchronously so the island side can answer
            QDBusPendingReply<QStringList> features = app.asyncCall(QDBusMessage::createMethodCall(
                "org.hx.Island1", "/org/hx/Island1", "org.hx.Island1", "Features"));
            QTRY_VERIFY_WITH_TIMEOUT(features.isFinished(), 5000);
            QVERIFY(features.isValid());
            QVERIFY(features.value().contains("input"));

            p.answer("dbus:fake/c1", "pässword");
            QTRY_COMPARE_WITH_TIMEOUT(fake.answered, QString("c1=pässword"), 5000);
            p.answer("dbus:other/c1", "x"); // no such app: nothing sent
        }
        QDBusConnection::disconnectFromBus("app");
        QDBusConnection::disconnectFromBus("island");
        bus.kill();
        bus.waitForFinished();
    }

    void pushExpiresAndActivationRemoves() {
        island::DbusProvider p(QDBusConnection(QStringLiteral("none")), nullptr);
        QSignalSpy changed(&p, &island::Provider::cardsChanged);
        const QString a = p.push(R"({"id":"a","title":"短","ttlMs":150})");
        const QString b = p.push(R"({"id":"b","title":"长","urgency":3})");
        QCOMPARE(p.cards().size(), 2);
        QTRY_COMPARE_WITH_TIMEOUT(p.cards().size(), 1, 2000);
        QCOMPARE(p.cards()[0].id, b);
        p.activate(b, "dismiss");
        QVERIFY(p.cards().isEmpty());
        QVERIFY(changed.count() >= 4);
        Q_UNUSED(a);
    }
};

QTEST_GUILESS_MAIN(TstDbus)
#include "tst_dbus.moc"
