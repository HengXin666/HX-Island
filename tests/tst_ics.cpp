// .ics reading on real-shaped files (tests/fixtures/agenda): folding, escapes, zones (IANA, Windows, UTC, floating),
// all-day, VALARM inside VEVENT, RRULE with BYDAY / UNTIL / COUNT, EXDATE, RECURRENCE-ID, CANCELLED, the same meeting
// from two calendars, join links, and CalDAV multistatus. Runs with TZ=Asia/Shanghai (tests/CMakeLists.txt)
#include <QFile>
#include <QTest>
#include <QTimeZone>

#include "providers/ics_parse.h"

using island::ics::Event;

namespace {

QByteArray fixture(const char *name) {
    QFile f(QStringLiteral(ISLAND_TEST_FIXTURES "/agenda/") + QLatin1String(name));
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QDateTime sh(int m, int d, int h, int min = 0) {
    return QDateTime(QDate(2027, m, d), QTime(h, min), QTimeZone("Asia/Shanghai"));
}

const Event *bySummary(const QList<Event> &list, const QString &s) {
    for (const auto &e : list)
        if (e.summary == s)
            return &e;
    return nullptr;
}

} // namespace

class TstIcs : public QObject {
    Q_OBJECT
private slots:
    void parsesEveryEventAndItsFields() {
        const auto list = island::ics::parse(fixture("work.ics"), "work");
        QCOMPARE(list.size(), 6);
        const Event *review = bySummary(list, "设计评审, 第二轮"); // \, unescaped
        QVERIFY(review);
        QCOMPARE(review->start, sh(1, 5, 14));     // 06:00Z
        QCOMPARE(review->end, sh(1, 5, 15));       // DURATION PT1H
        QVERIFY(review->description.startsWith("议程见文档\n入会")); // the VALARM's DESCRIPTION did not overwrite it
        QCOMPARE(review->source, QString("work"));
        const Event *folded = bySummary(list, "很长的标题被折行了");
        QVERIFY(folded);
        QCOMPARE(folded->start, sh(1, 7, 20)); // TZID="China Standard Time", a Windows zone name
        const Event *holiday = bySummary(list, "元旦");
        QVERIFY(holiday && holiday->allDay);
        QCOMPARE(holiday->end.date(), QDate(2027, 1, 2));
        QVERIFY(bySummary(list, "取消的会")->cancelled);
    }

    void weekOccurrencesApplyExdateOverrideAndCancel() {
        const auto list = island::ics::parse(fixture("work.ics"), "work");
        const auto week = island::ics::occurrences(list, sh(1, 4, 0), sh(1, 11, 0));
        QStringList got;
        for (const auto &e : week)
            got << e.start.toTimeZone(QTimeZone("Asia/Shanghai")).toString("MM-dd HH:mm ") + e.summary;
        QCOMPARE(got, (QStringList{"01-04 10:00 站会", "01-05 14:00 设计评审, 第二轮", "01-07 20:00 很长的标题被折行了",
                                   "01-08 15:00 站会 (改到下午)"}));
        for (const auto &e : week)
            QVERIFY(e.rrule.isEmpty());
    }

    void untilAndCountEndTheRule() {
        auto list = island::ics::parse(fixture("work.ics"), "work");
        list += island::ics::parse(fixture("personal.ics"), "personal");
        const auto month = island::ics::occurrences(list, sh(1, 1, 0), sh(3, 1, 0));
        int standup = 0, run = 0;
        for (const auto &e : month) {
            standup += e.uid == "standup@hx";
            run += e.summary == "晨跑";
        }
        QCOMPARE(standup, 11); // 12 Mon/Wed/Fri in January, 1/6 excluded, 1/8 replaced by its override
        QCOMPARE(run, 3);      // COUNT=3, floating local time
        QCOMPARE(bySummary(month, "晨跑")->start, sh(1, 4, 7));
    }

    void sameMeetingFromTwoCalendarsCountsOnce() {
        auto list = island::ics::parse(fixture("work.ics"), "work");
        list += island::ics::parse(fixture("personal.ics"), "personal");
        const auto week = island::ics::dedupe(island::ics::occurrences(list, sh(1, 4, 0), sh(1, 11, 0)));
        int reviews = 0;
        for (const auto &e : week)
            reviews += e.summary.startsWith("设计评审");
        QCOMPARE(reviews, 1); // same UID and start, and a copy under another UID with the same title and start
        QCOMPARE(week.size(), 7);
    }

    void joinLinkFromUrlLocationOrDescription() {
        const auto list = island::ics::parse(fixture("work.ics"), "work");
        QCOMPARE(island::ics::joinLink(*bySummary(list, "很长的标题被折行了")), QString("https://zoom.us/j/123456"));
        QCOMPARE(island::ics::joinLink(*bySummary(list, "站会")), QString("https://meeting.tencent.com/dm/abc123"));
        QCOMPARE(island::ics::joinLink(*bySummary(list, "设计评审, 第二轮")), QString("https://meet.google.com/xyz-abcd-efg"));
        QCOMPARE(island::ics::joinLink(*bySummary(list, "元旦")), QString());
        Event e;
        e.url = "javascript:alert(1)";
        e.location = "3 楼会议室";
        QCOMPARE(island::ics::joinLink(e), QString());
    }

    void caldavMultistatusCarriesCalendarData() {
        const QByteArray data = island::ics::calendarDataFromMultistatus(fixture("multistatus.xml"));
        const auto list = island::ics::parse(data, "caldav");
        QCOMPARE(list.size(), 2);
        QCOMPARE(list[0].summary, QString("周会 & 复盘"));
        QCOMPARE(island::ics::joinLink(list[0]), QString("https://teams.microsoft.com/l/meetup-join/xyz"));
        QCOMPARE(list[1].uid, QString("standup@hx")); // CDATA
    }

    void brokenInputGivesNothing() {
        QVERIFY(island::ics::parse("not a calendar").isEmpty());
        QVERIFY(island::ics::parse("BEGIN:VEVENT\nSUMMARY:no start\nEND:VEVENT\n").isEmpty());
        QVERIFY(island::ics::calendarDataFromMultistatus("<oops").isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstIcs)
#include "tst_ics.moc"
