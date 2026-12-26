// dbus: Cards() JSON parsing, remote id prefixing, Push() cards with expiry, all without a bus
#include <QSignalSpy>
#include <QTest>

#include "core/card.h"
#include "providers/dbus_provider.h"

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
