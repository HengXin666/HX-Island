// Reminder scheduling with a fake clock: next due, missed fires collapse, no overlap, snooze, engine actions, who rings
#include <QSignalSpy>
#include <QTest>

#include "providers/reminder_engine.h"
#include "providers/webx_provider.h"

using island::Reminder;
using island::ReminderEngine;
using island::ReminderScheduler;

namespace {

constexpr qint64 kMin = 60'000;
constexpr qint64 kT0 = 1'800'000'000'000; // fixed wall clock origin

Reminder water(qint64 lastFiredAt, int minutes = 40) {
    Reminder r;
    r.id = "rem_w";
    r.name = "喝水提醒";
    r.title = "该喝水啦～";
    r.intervalMinutes = minutes;
    r.createdAt = kT0 - 1000 * kMin;
    r.lastFiredAt = lastFiredAt;
    r.source = "local";
    return r;
}

} // namespace

class TstReminders : public QObject {
    Q_OBJECT
private slots:
    void nextDueIsLastPlusInterval() {
        ReminderScheduler s;
        s.setReminders({water(kT0)});
        QCOMPARE(s.nextWake(), kT0 + 40 * kMin);
        QVERIFY(s.takeDue(kT0 + 40 * kMin - 1).isEmpty());
        QCOMPARE(s.takeDue(kT0 + 40 * kMin), QStringList{"rem_w"});
    }

    void neverFiredCountsFromCreatedAt() {
        ReminderScheduler s;
        Reminder r = water(-1);
        r.createdAt = kT0;
        s.setReminders({r});
        QCOMPARE(s.nextWake(), kT0 + 40 * kMin);
    }

    void disabledNeverWakes() {
        ReminderScheduler s;
        Reminder r = water(kT0);
        r.enabled = false;
        s.setReminders({r});
        QCOMPARE(s.nextWake(), qint64(-1));
        QVERIFY(s.takeDue(kT0 + 1000 * kMin).isEmpty());
    }

    void missedFiresCollapseIntoOne() {
        ReminderScheduler s;
        s.setReminders({water(kT0)});
        const qint64 late = kT0 + 5 * 40 * kMin + 7 * kMin; // five intervals slept through
        QCOMPARE(s.takeDue(late).size(), 1);
        QCOMPARE(s.find("rem_w")->lastFiredAt, late);
        QCOMPARE(s.find("rem_w")->fireCount, 1);
        s.finish("rem_w");
        QCOMPARE(s.nextWake(), late + 40 * kMin);
    }

    void openReminderDoesNotStack() {
        ReminderScheduler s;
        s.setReminders({water(kT0)});
        s.takeDue(kT0 + 40 * kMin);
        QVERIFY(s.isOpen("rem_w"));
        QCOMPARE(s.nextWake(), qint64(-1));
        QVERIFY(s.takeDue(kT0 + 200 * kMin).isEmpty());
        s.finish("rem_w");
        // Card stayed open past a whole interval: due again right away, once (same as webx after notify-send -w)
        QCOMPARE(s.takeDue(kT0 + 200 * kMin), QStringList{"rem_w"});
    }

    void snoozeOverridesInterval() {
        ReminderScheduler s;
        s.setReminders({water(kT0)});
        const qint64 fired = kT0 + 40 * kMin;
        s.takeDue(fired);
        s.snooze("rem_w", fired + kMin, 10 * kMin);
        QVERIFY(!s.isOpen("rem_w"));
        QCOMPARE(s.nextWake(), fired + 11 * kMin);
        QCOMPARE(s.takeDue(fired + 11 * kMin), QStringList{"rem_w"});
        s.finish("rem_w");
        QCOMPARE(s.nextWake(), fired + 11 * kMin + 40 * kMin);
    }

    void reloadKeepsNewerFireAndOpenState() {
        ReminderScheduler s;
        s.setReminders({water(kT0)});
        s.takeDue(kT0 + 40 * kMin);
        s.setReminders({water(kT0)}); // source still has the older lastFiredAt
        QCOMPARE(s.find("rem_w")->lastFiredAt, kT0 + 40 * kMin);
        QVERIFY(s.isOpen("rem_w"));
        s.setReminders({});
        QVERIFY(!s.isOpen("rem_w"));
    }

    void engineCardsAndActions() {
        qint64 now = kT0;
        ReminderEngine engine("webx/reminder/");
        engine.setClock([&] { return now; });
        QSignalSpy fired(&engine, &ReminderEngine::fired);
        engine.setReminders({water(kT0)});
        QVERIFY(engine.cards().isEmpty());
        QVERIFY(engine.armedInMs() > 40 * kMin - 5000 && engine.armedInMs() <= 40 * kMin);

        now = kT0 + 40 * kMin;
        engine.tick();
        QCOMPARE(fired.count(), 1);
        auto cards = engine.cards();
        QCOMPARE(cards.size(), 1);
        QCOMPARE(cards[0].id, QString("webx/reminder/rem_w"));
        QCOMPARE(cards[0].provider, QString("webx"));
        QCOMPARE(cards[0].urgency, 3);
        QCOMPARE(cards[0].actions.size(), 3);
        QCOMPARE(engine.armedInMs(), qint64(-1));

        QVERIFY(engine.activate(cards[0].id, "silence"));
        QCOMPARE(engine.cards().size(), 1);

        QVERIFY(engine.activate(cards[0].id, "snooze"));
        QVERIFY(engine.cards().isEmpty());
        QVERIFY(engine.armedInMs() > 10 * kMin - 5000 && engine.armedInMs() <= 10 * kMin);

        now += 10 * kMin;
        engine.tick();
        QCOMPARE(engine.cards().size(), 1);
        QVERIFY(engine.activate(cards[0].id, "done"));
        QVERIFY(engine.cards().isEmpty());
        QVERIFY(engine.armedInMs() > 40 * kMin - 5000);
        QVERIFY(!engine.activate("other/x", "done"));
    }

    void deliverIslandRingsEvenWhenWebxIsSilent() {
        ReminderEngine engine("webx/reminder/");
        engine.setSoundForSource("webx", false);
        engine.setSoundForSource("local", true);
        Reminder r = water(kT0);
        r.source = "webx";
        QVERIFY(!engine.ringsHere(r)); // deliver webx: webx rings, the island only shows the card
        r.deliver = "island";
        QVERIFY(engine.ringsHere(r));
        r.source = "local";
        r.deliver = "webx";
        QVERIFY(engine.ringsHere(r));
        engine.setSoundForSource("webx", true);
        r.source = "webx";
        QVERIFY(engine.ringsHere(r));
    }

    void deliverRoundTripsThroughJson() {
        Reminder r = water(kT0);
        QCOMPARE(Reminder::fromJson(r.toJson(), "local").deliver, QString("webx"));
        r.deliver = "island";
        QCOMPARE(Reminder::fromJson(r.toJson(), "local").deliver, QString("island"));
        QCOMPARE(Reminder::fromJson(QJsonObject{{"id", "x"}, {"deliver", "bogus"}}, "webx").deliver, QString("webx"));
    }

    void defaultLocalFileMatchesOwnersReminder() {
        const auto root = island::WebxProvider::defaultLocalReminders();
        const auto list = island::remindersFromJson(root.value("reminders").toArray(), "local");
        QCOMPARE(list.size(), 1);
        QCOMPARE(list[0].intervalMinutes, 40);
        QCOMPARE(list[0].title, QString("该喝水啦～"));
        QVERIFY(!list[0].enabled);
        QVERIFY(list[0].soundFile.endsWith("complete.oga"));
        QVERIFY(list[0].body.contains("喝水"));
    }
};

QTEST_GUILESS_MAIN(TstReminders)
#include "tst_reminders.moc"
