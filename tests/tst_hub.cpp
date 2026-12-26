// ProviderHub: sort order, row diffs without resets, level routing, interrupts, action routing
#include <QSignalSpy>
#include <QTest>

#include "core/provider_hub.h"
#include "fake_provider.h"

using island::ProviderHub;

class TstHub : public QObject {
    Q_OBJECT

    static QStringList ids(const ProviderHub &hub) {
        QStringList out;
        for (int i = 0; i < hub.rowCount(); ++i)
            out << hub.data(hub.index(i), ProviderHub::IdRole).toString();
        return out;
    }

private slots:
    void sortsByUrgencyThenUpdatedAt() {
        ProviderHub hub;
        auto *a = new FakeProvider("a");
        auto *b = new FakeProvider("b");
        hub.addProvider(a, 0);
        hub.addProvider(b, 1);
        a->set({makeCard("a/old", 1, 100), makeCard("a/quiet", 0, 900)});
        b->set({makeCard("b/new", 1, 200), makeCard("b/alarm", 3, 50)});
        QCOMPARE(ids(hub), (QStringList{"b/alarm", "b/new", "a/old", "a/quiet"}));
        QCOMPARE(hub.count(), 4);
        QCOMPARE(hub.top().value("id").toString(), QString("b/alarm"));
    }

    void tieBreaksByProviderOrder() {
        ProviderHub hub;
        auto *a = new FakeProvider("a");
        auto *b = new FakeProvider("b");
        hub.addProvider(b, 5);
        hub.addProvider(a, 1);
        a->set({makeCard("a/x", 1, 10)});
        b->set({makeCard("b/x", 1, 10)});
        QCOMPARE(ids(hub), (QStringList{"a/x", "b/x"}));
    }

    void levelGoesThroughDataChangedOnly() {
        ProviderHub hub;
        auto *v = new FakeProvider("voice");
        hub.addProvider(v);
        v->set({makeCard("voice/rec", 2, 1)});
        QSignalSpy reset(&hub, &QAbstractItemModel::modelReset);
        QSignalSpy inserted(&hub, &QAbstractItemModel::rowsInserted);
        QSignalSpy removed(&hub, &QAbstractItemModel::rowsRemoved);
        QSignalSpy changed(&hub, &QAbstractItemModel::dataChanged);
        QSignalSpy top(&hub, &ProviderHub::topChanged);
        QSignalSpy topLevel(&hub, &ProviderHub::topLevelChanged);
        v->level("voice/rec", 0.5);
        v->level("voice/rec", 0.75);
        QCOMPARE(reset.count(), 0);
        QCOMPARE(inserted.count(), 0);
        QCOMPARE(removed.count(), 0);
        QCOMPARE(changed.count(), 2);
        QCOMPARE(changed.at(1).at(2).value<QList<int>>(), QList<int>{ProviderHub::LevelRole});
        QCOMPARE(hub.data(hub.index(0), ProviderHub::LevelRole).toDouble(), 0.75);
        QCOMPARE(top.count(), 0);
        QCOMPARE(topLevel.count(), 2);
        QCOMPARE(hub.topLevel(), 0.75);
    }

    void updatesMovesAndRemovesWithoutReset() {
        ProviderHub hub;
        auto *a = new FakeProvider("a");
        hub.addProvider(a);
        a->set({makeCard("a/1", 1, 30), makeCard("a/2", 1, 20), makeCard("a/3", 1, 10)});
        QSignalSpy reset(&hub, &QAbstractItemModel::modelReset);
        QSignalSpy moved(&hub, &QAbstractItemModel::rowsMoved);
        QSignalSpy changed(&hub, &QAbstractItemModel::dataChanged);
        QSignalSpy removed(&hub, &QAbstractItemModel::rowsRemoved);
        a->set({makeCard("a/1", 1, 30, "renamed"), makeCard("a/2", 1, 20), makeCard("a/3", 1, 10)});
        QCOMPARE(changed.count(), 1);
        QCOMPARE(changed.at(0).at(2).value<QList<int>>(), QList<int>{ProviderHub::TitleRole});
        a->set({makeCard("a/1", 1, 30, "renamed"), makeCard("a/2", 1, 20), makeCard("a/3", 2, 10)});
        QCOMPARE(ids(hub), (QStringList{"a/3", "a/1", "a/2"}));
        QVERIFY(moved.count() >= 1);
        a->set({makeCard("a/3", 2, 10)});
        QCOMPARE(ids(hub), QStringList{"a/3"});
        QCOMPARE(removed.count(), 2);
        QCOMPARE(reset.count(), 0);
    }

    void unchangedRebuildEmitsNothing() {
        ProviderHub hub;
        auto *a = new FakeProvider("a");
        hub.addProvider(a);
        a->set({makeCard("a/1", 1, 30)});
        QSignalSpy changed(&hub, &QAbstractItemModel::dataChanged);
        QSignalSpy top(&hub, &ProviderHub::topChanged);
        a->set({makeCard("a/1", 1, 30)});
        QCOMPARE(changed.count(), 0);
        QCOMPARE(top.count(), 0);
    }

    void interruptOncePerCard() {
        ProviderHub hub;
        auto *a = new FakeProvider("a");
        hub.addProvider(a);
        QSignalSpy spy(&hub, &ProviderHub::interrupt);
        a->set({makeCard("a/rem", 3, 1)});
        a->set({makeCard("a/rem", 3, 1, "same card, new title")});
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toMap().value("id").toString(), QString("a/rem"));
        a->set({});
        a->set({makeCard("a/rem", 3, 2)});
        QCOMPARE(spy.count(), 2);
    }

    void routesActionsToOwnerAndForwardsExpanded() {
        ProviderHub hub;
        auto *d = new FakeProvider("dbus");
        hub.addProvider(d);
        auto c = makeCard("dbus:app/x", 1, 1);
        c.provider = "dbus:app";
        d->set({c});
        hub.activate("dbus:app/x", "go");
        hub.activate("missing/x", "go");
        QCOMPARE(d->activated, QStringList{"dbus:app/x|go"});
        QSignalSpy spy(&hub, &ProviderHub::expandedChanged);
        hub.setExpanded(true);
        QVERIFY(d->lastExpanded);
        QCOMPARE(spy.count(), 1);
        auto *late = new FakeProvider("late");
        hub.addProvider(late);
        QVERIFY(late->lastExpanded);
    }

    void rolesMatchContract() {
        ProviderHub hub;
        const auto names = hub.roleNames().values();
        for (const char *n : {"id", "provider", "kind", "title", "subtitle", "icon", "value", "progress", "active",
                              "urgency", "level", "actions", "openApp", "updatedAt", "positionMs", "durationMs", "rate",
                              "positionAt", "cardId"})
            QVERIFY2(names.contains(QByteArray(n)), n);
    }
};

QTEST_GUILESS_MAIN(TstHub)
#include "tst_hub.moc"
