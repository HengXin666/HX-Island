// ProviderHub: sort order, row diffs without resets, level routing, interrupts, action routing
#include <QSignalSpy>
#include <QTest>

#include "core/active_output.h"
#include "core/provider_hub.h"
#include "providers/dbus_provider.h"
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
    void picksTheActiveOutput() {
        using island::pickActiveOutput;
        const QStringList two{"DP-1", "eDP-1"};
        // KWin's word wins
        QCOMPARE(pickActiveOutput({two, "eDP-1", "DP-1", "DP-1"}), QString("eDP-1"));
        // no script (or it named a screen that is gone): the screen last hovered, else the primary, else the first
        QCOMPARE(pickActiveOutput({two, "", "eDP-1", "DP-1"}), QString("eDP-1"));
        QCOMPARE(pickActiveOutput({two, "HDMI-A-1", "", "eDP-1"}), QString("eDP-1"));
        QCOMPARE(pickActiveOutput({two, "", "", ""}), QString("DP-1"));
        QCOMPARE(pickActiveOutput({{}, "DP-1", "", ""}), QString());
        // focus moving to the other screen moves the activity
        QCOMPARE(pickActiveOutput({two, "DP-1", "eDP-1", "eDP-1"}), QString("DP-1"));
    }

    void hubKeepsTheReportedOutput() {
        island::ProviderHub hub;
        QSignalSpy spy(&hub, &island::ProviderHub::activeOutputChanged);
        hub.setActiveOutput("DP-1");
        hub.setActiveOutput("DP-1");
        QCOMPARE(spy.count(), 1);
        QCOMPARE(hub.property("activeOutput").toString(), QString("DP-1"));
    }

    // the KWin script's SetFullscreenOutputs("HDMI-A-1,eDP-1") reaches the hub as a list the islands read
    void hubKeepsTheFullscreenOutputs() {
        island::ProviderHub hub;
        island::DbusProvider dbus(QDBusConnection(QStringLiteral("none")), nullptr);
        QObject::connect(&dbus, &island::DbusProvider::fullscreenOutputsRequested, &hub,
                         &island::ProviderHub::setFullscreenOutputs);
        QSignalSpy spy(&hub, &island::ProviderHub::fullscreenOutputsChanged);
        island::IslandService service(&dbus);
        service.SetFullscreenOutputs(QStringLiteral("HDMI-A-1,eDP-1"));
        service.SetFullscreenOutputs(QStringLiteral("HDMI-A-1,eDP-1"));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(hub.property("fullscreenOutputs").toStringList(), QStringList({"HDMI-A-1", "eDP-1"}));
        service.SetFullscreenOutputs(QString());
        QVERIFY(hub.fullscreenOutputs().isEmpty());
    }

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

    void interruptEndsWhenTheCardLeaves() {
        ProviderHub hub;
        auto *a = new FakeProvider("a");
        hub.addProvider(a);
        QSignalSpy ended(&hub, &ProviderHub::interruptEnded);
        a->set({makeCard("a/ask", 3, 1), makeCard("a/x", 1, 1)});
        a->set({makeCard("a/ask", 3, 1, "new title"), makeCard("a/x", 1, 1)});
        QCOMPARE(ended.count(), 0);
        a->set({makeCard("a/x", 1, 1)}); // cancelled by polkit: the card is gone
        QCOMPARE(ended.count(), 1);
        QCOMPARE(ended.at(0).at(0).toString(), QString("a/ask"));
        a->set({makeCard("a/ask", 3, 2)});
        a->set({makeCard("a/ask", 2, 2)}); // no longer urgent
        QCOMPARE(ended.count(), 2);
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

    void settingsActionsGoToNoProvider() {
        ProviderHub hub;
        auto *w = new FakeProvider("weather");
        hub.addProvider(w);
        w->set({makeCard("weather/now", 0, 1)});
        QSignalSpy asked(&hub, &ProviderHub::settingsRequested);
        hub.activate("weather/now", "settings:weather");
        QCOMPARE(asked.size(), 1);
        QCOMPARE(asked[0][0].toString(), QStringLiteral("weather"));
        QVERIFY(w->activated.isEmpty());
        hub.activate("weather/now", "dismiss");
        QCOMPARE(w->activated, QStringList({"weather/now|dismiss"}));
    }

    void rolesMatchContract() {
        ProviderHub hub;
        const auto names = hub.roleNames().values();
        for (const char *n : {"id", "provider", "kind", "title", "subtitle", "icon", "value", "progress", "active",
                              "urgency", "level", "actions", "openApp", "updatedAt", "positionMs", "durationMs", "rate",
                              "positionAt", "input", "requester", "detail", "items", "cardId"})
            QVERIFY2(names.contains(QByteArray(n)), n);
    }
};

QTEST_GUILESS_MAIN(TstHub)
#include "tst_hub.moc"
