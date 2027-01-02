// Reminder scheduling with a fake clock: next due, missed fires collapse, no overlap, snooze, engine actions, who rings
#include <QDateTime>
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

    // agenda: a one-off time fires once and stays quiet until the owner moves it to the next occurrence
    void atFiresOnceThenWaitsForTheNext() {
        ReminderScheduler s;
        Reminder r = water(-1);
        r.at = kT0 + 5 * kMin;
        s.setReminders({r});
        QCOMPARE(s.nextWake(), kT0 + 5 * kMin);
        QCOMPARE(s.takeDue(kT0 + 5 * kMin), QStringList{"rem_w"});
        s.finish("rem_w");
        QCOMPARE(s.nextWake(), qint64(-1)); // fired at its time, not again 40 minutes later
        r.at = kT0 + 24 * 60 * kMin;         // tomorrow's occurrence
        s.setReminders({r});
        QCOMPARE(s.nextWake(), kT0 + 24 * 60 * kMin);
    }

    void windowMovesIntervalIntoTheDay() {
        const QDate d(2027, 1, 4);
        const auto at = [&](int h, int m, int dayOffset = 0) {
            return QDateTime(d.addDays(dayOffset), QTime(h, m)).toMSecsSinceEpoch();
        };
        QCOMPARE(island::fitWindow(at(7, 10), 9 * 60, 22 * 60), at(9, 0));
        QCOMPARE(island::fitWindow(at(12, 0), 9 * 60, 22 * 60), at(12, 0));
        QCOMPARE(island::fitWindow(at(22, 30), 9 * 60, 22 * 60), at(9, 0, 1));
        QCOMPARE(island::fitWindow(at(23, 0), 22 * 60, 2 * 60), at(23, 0)); // window across midnight
        QCOMPARE(island::fitWindow(at(1, 0), 22 * 60, 2 * 60), at(1, 0));
        QCOMPARE(island::fitWindow(at(3, 0), 22 * 60, 2 * 60), at(22, 0));
        QCOMPARE(island::fitWindow(at(3, 0), -1, -1), at(3, 0));
        // 午休不提醒 (#119): a quiet span pushes to its end
        QCOMPARE(island::skipQuiet(at(12, 10), 12 * 60, 13 * 60 + 30), at(13, 30));
        QCOMPARE(island::skipQuiet(at(11, 59), 12 * 60, 13 * 60 + 30), at(11, 59));
        QCOMPARE(island::skipQuiet(at(13, 30), 12 * 60, 13 * 60 + 30), at(13, 30));
        QCOMPARE(island::skipQuiet(at(23, 0), 22 * 60, 6 * 60), at(6, 0, 1)); // across midnight
        QCOMPARE(island::skipQuiet(at(5, 0), 22 * 60, 6 * 60), at(6, 0));
        QCOMPARE(island::skipQuiet(at(12, 10), -1, -1), at(12, 10));

        ReminderScheduler s;
        Reminder r = water(at(21, 50), 40);
        r.windowFrom = 9 * 60;
        r.windowTo = 22 * 60;
        s.setReminders({r});
        QCOMPARE(s.nextWake(), at(9, 0, 1)); // 22:30 is past the window: first thing tomorrow
        r.lastFiredAt = at(10, 0);
        r.notBefore = at(9, 0, 1); // the day's goal is met
        s.setReminders({r});
        QCOMPARE(s.nextWake(), at(9, 0, 1));
    }

    void meetingCardJoinsAndFinishes() {
        qint64 now = kT0;
        ReminderEngine engine("agenda/remind/");
        engine.setClock([&] { return now; });
        QStringList opened;
        engine.setOpener([&](const QString &url) { opened << url; });
        QSignalSpy finished(&engine, &ReminderEngine::finished);
        Reminder r = water(-1);
        r.id = "ev1";
        r.at = kT0 + kMin;
        r.label = "会议 10:00";
        r.url = "https://meet.example.com/abc";
        r.snoozable = false;
        engine.setReminders({r});
        now = kT0 + kMin;
        engine.tick();
        const auto cards = engine.cards();
        QCOMPARE(cards.size(), 1);
        QCOMPARE(cards[0].provider, QString("agenda"));
        QCOMPARE(cards[0].value, QString("会议 10:00"));
        QCOMPARE(cards[0].actions[0].id, QString("join"));
        QCOMPARE(cards[0].actions[0].style, QString("primary"));
        for (const auto &a : cards[0].actions)
            QVERIFY(a.id != "snooze");
        QVERIFY(engine.activate(cards[0].id, "join"));
        QCOMPARE(opened, QStringList{"https://meet.example.com/abc"});
        QCOMPARE(finished.count(), 1);
        QCOMPARE(finished[0][1].toString(), QString("join"));
        QVERIFY(engine.cards().isEmpty());
        QCOMPARE(engine.armedInMs(), qint64(-1));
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
