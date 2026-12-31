// Agenda model: when a todo rings next (once, daily, weekly, after it rang, ticked off, missed while asleep),
// todos.json round trip, the field's parser, the focus phases and the day's water cups. Runs with TZ=Asia/Shanghai
#include <QJsonDocument>
#include <QTest>

#include "providers/agenda_model.h"

using namespace island::agenda;

namespace {

QDateTime at(int d, int h, int m = 0) { return QDateTime(QDate(2027, 1, d), QTime(h, m)); } // 2027-01-04 is a Monday
qint64 ms(int d, int h, int m = 0) { return at(d, h, m).toMSecsSinceEpoch(); }

Todo todo(Repeat r, QTime t, int weekdays = 0) {
    Todo x;
    x.id = "t1";
    x.title = "写周报";
    x.repeat = r;
    x.time = t;
    x.date = QDate(2027, 1, 4);
    x.weekdays = weekdays;
    x.createdAt = ms(4, 8);
    return x;
}

} // namespace

class TstAgenda : public QObject {
    Q_OBJECT
private slots:
    void onceRingsAtItsTimeUntilItRangOrIsDone() {
        Todo t = todo(Repeat::Once, QTime(15, 0));
        QCOMPARE(t.nextRing(at(4, 9)), at(4, 15));
        QCOMPARE(t.nextRing(at(4, 18)), at(4, 15)); // missed: still rings once
        t.firedAt = ms(4, 15);
        QVERIFY(!t.nextRing(at(4, 18)));
        t.firedAt = -1;
        t.doneOn = QDate(2027, 1, 4);
        QVERIFY(!t.nextRing(at(4, 9)));
    }

    void dailyReArmsAfterItRang() {
        Todo t = todo(Repeat::Daily, QTime(9, 0));
        QCOMPARE(t.nextRing(at(4, 8, 30)), at(4, 9));
        t.firedAt = ms(4, 9);
        QCOMPARE(t.nextRing(at(4, 9, 1)), at(5, 9));
        t.doneOn = QDate(2027, 1, 5); // ticked off before it rang today
        QCOMPARE(t.nextRing(at(5, 8)), at(6, 9));
    }

    void dailyMissedWhileAsleepRingsWithinTheHourOnly() {
        Todo t = todo(Repeat::Daily, QTime(9, 0));
        t.firedAt = ms(4, 9);
        QCOMPARE(t.nextRing(at(6, 9, 30)), at(6, 9));  // woke 30 min late: today's still rings
        QCOMPARE(t.nextRing(at(6, 12)), at(7, 9));     // two missed days and today's 09:00 are skipped
    }

    void createdAfterTodaysTimeStartsTomorrow() {
        Todo t = todo(Repeat::Daily, QTime(7, 0)); // created 08:00
        QCOMPARE(t.nextRing(at(4, 8)), at(5, 7));
    }

    void weeklyOnChosenDays() {
        Todo t = todo(Repeat::Weekly, QTime(20, 0), parseWeekdays("一三五"));
        t.createdAt = ms(5, 10); // Tuesday
        QCOMPARE(t.nextRing(at(5, 10)), at(6, 20));
        t.firedAt = ms(6, 20);
        QCOMPARE(t.nextRing(at(6, 20, 1)), at(8, 20));
        t.firedAt = ms(8, 20);
        QCOMPARE(t.nextRing(at(8, 21)), at(11, 20));
        QVERIFY(t.occursOn(QDate(2027, 1, 13)) && !t.occursOn(QDate(2027, 1, 12)));
        QCOMPARE(t.repeatText(), QString("每周一三五"));
        t.weekdays = 0;
        QVERIFY(!t.nextRing(at(8, 21)));
    }

    void jsonRoundTrip() {
        Todo w = todo(Repeat::Weekly, QTime(20, 0), 0b10101);
        w.firedAt = ms(6, 20);
        Todo o = todo(Repeat::Once, QTime(15, 30));
        o.id = "t2";
        o.doneOn = QDate(2027, 1, 4);
        const auto back = todosFromJson(todosToJson({w, o}));
        QCOMPARE(back.size(), 2);
        QCOMPARE(back[0].weekdays, 0b10101);
        QCOMPARE(back[0].firedAt, ms(6, 20));
        QCOMPARE(back[1].time, QTime(15, 30));
        QVERIFY(back[1].doneFor(QDate(2027, 1, 9)));
        const auto junk = QJsonDocument::fromJson(
            R"({"todos":[{"id":"x","title":"","time":"9:00"},{"id":"y","title":"a","time":"bad"}]})");
        QVERIFY(todosFromJson(junk.object()).isEmpty());
    }

    void weekdaysAndTimes() {
        QCOMPARE(parseWeekdays("一三五"), 0b10101);
        QCOMPARE(parseWeekdays("mon,wed,fri"), 0b10101);
        QCOMPARE(parseWeekdays("1,3,5"), 0b10101);
        QCOMPARE(parseWeekdays("工作日"), 0x1f);
        QCOMPARE(parseWeekdays("周六日"), 0x60);
        QCOMPARE(parseWeekdays("Sun"), 0x40);
        QCOMPARE(parseTime("15:00"), QTime(15, 0));
        QCOMPARE(parseTime("9:30"), QTime(9, 30));
        QCOMPARE(parseTime("3点半"), QTime(3, 30));
        QCOMPARE(parseTime("下午3点"), QTime(15, 0));
        QCOMPARE(parseTime("晚上8点20"), QTime(20, 20));
        QCOMPARE(parseTime("中午12点"), QTime(12, 0));
        QVERIFY(!parseTime("25:00").isValid());
        QVERIFY(!parseTime("写周报").isValid());
    }

    void fieldInput_data() {
        QTest::addColumn<QString>("text");
        QTest::addColumn<int>("repeat");
        QTest::addColumn<QDate>("date");
        QTest::addColumn<QTime>("time");
        QTest::addColumn<int>("weekdays");
        QTest::addColumn<QString>("title");
        const int once = int(Repeat::Once), daily = int(Repeat::Daily), weekly = int(Repeat::Weekly);
        // now is Monday 2027-01-04 16:00
        QTest::newRow("time passed: tomorrow") << "15:00 写周报" << once << QDate(2027, 1, 5) << QTime(15, 0) << 0 << "写周报";
        QTest::newRow("later today") << "写周报 17:30" << once << QDate(2027, 1, 4) << QTime(17, 30) << 0 << "写周报";
        QTest::newRow("tomorrow") << "明天 9:30 交周报" << once << QDate(2027, 1, 5) << QTime(9, 30) << 0 << "交周报";
        QTest::newRow("date") << "1月10日 10:00 体检" << once << QDate(2027, 1, 10) << QTime(10, 0) << 0 << "体检";
        QTest::newRow("iso date") << "2027-02-01 8:00 交房租" << once << QDate(2027, 2, 1) << QTime(8, 0) << 0 << "交房租";
        QTest::newRow("daily") << "每天 下午3点 喝茶" << daily << QDate() << QTime(15, 0) << 0 << "喝茶";
        QTest::newRow("weekly") << "每周一三五 20:00 健身" << weekly << QDate() << QTime(20, 0) << 0b10101 << "健身";
        QTest::newRow("workdays") << "工作日 9:00 站会" << weekly << QDate() << QTime(9, 0) << 0x1f << "站会";
    }
    void fieldInput() {
        QFETCH(QString, text);
        QFETCH(int, repeat);
        QFETCH(QDate, date);
        QFETCH(QTime, time);
        QFETCH(int, weekdays);
        QFETCH(QString, title);
        const auto p = parseTodoInput(text, at(4, 16));
        QVERIFY2(p.todo, qPrintable(p.error));
        QCOMPARE(int(p.todo->repeat), repeat);
        if (date.isValid())
            QCOMPARE(p.todo->date, date);
        QCOMPARE(p.todo->time, time);
        QCOMPARE(p.todo->weekdays, weekdays);
        QCOMPARE(p.todo->title, title);
        QVERIFY(!p.todo->id.isEmpty());
        QVERIFY(Todo::fromJson(p.todo->toJson())); // what the field makes, todos.json keeps
    }

    void fieldInputErrors() {
        QVERIFY(parseTodoInput("写周报", at(4, 16)).error.contains("时间"));
        QVERIFY(parseTodoInput("15:00", at(4, 16)).error.contains("做什么"));
        QVERIFY(!parseTodoInput("2027-02-30 9:00 不存在的日子", at(4, 16)).todo);
    }

    void focusWorkThenBreakThenIdle() {
        Focus f;
        QCOMPARE(f.progress(ms(4, 9)), -1.0);
        f.startWork(ms(4, 9));
        QCOMPARE(f.endsAt, ms(4, 9, 25));
        QCOMPARE(f.progress(ms(4, 9) + 750'000), 0.5);
        QCOMPARE(f.advance(ms(4, 9, 25)), Focus::Phase::Work);
        QCOMPARE(f.phase, Focus::Phase::Break);
        QCOMPARE(f.endsAt, ms(4, 9, 30));
        QCOMPARE(f.rounds(QDate(2027, 1, 4)), 1);
        QCOMPARE(f.advance(ms(4, 9, 30)), Focus::Phase::Break);
        QVERIFY(!f.running());
        QCOMPARE(f.rounds(QDate(2027, 1, 5)), 0); // a new day starts at zero
        const Focus back = Focus::fromJson(f.toJson(), 50, 10);
        QCOMPARE(back.workMin, 50);
        QCOMPARE(back.rounds(QDate(2027, 1, 4)), 1);
    }

    void waterCupsUndoAndNewDay() {
        Water w;
        w.drink(ms(4, 9));
        w.drink(ms(4, 10));
        QCOMPARE(w.count(QDate(2027, 1, 4)), 2);
        QVERIFY(w.undo(QDate(2027, 1, 4)));
        QCOMPARE(w.count(QDate(2027, 1, 4)), 1);
        QCOMPARE(w.lastCup(QDate(2027, 1, 4)), ms(4, 9));
        QCOMPARE(w.count(QDate(2027, 1, 5)), 0);
        QVERIFY(!w.undo(QDate(2027, 1, 5)));
        w.drink(ms(5, 9));
        QCOMPARE(w.count(QDate(2027, 1, 5)), 1);
        Water back;
        back.readState(w.stateJson());
        QCOMPARE(back.count(QDate(2027, 1, 5)), 1);
    }
};

QTEST_GUILESS_MAIN(TstAgenda)
#include "tst_agenda.moc"
