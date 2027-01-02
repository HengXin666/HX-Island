// The agenda provider end to end with a fake clock and temp files: a todo typed into the field rings and re-arms,
// todos.json written by someone else (the CLI) is picked up, a meeting from an .ics file reminds 5 min early with
// 加入会议, the focus run's ring and phases, water goal / window / undo, state across a restart
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>
#include <memory>
#include <optional>

#include "providers/agenda_provider.h"

using island::AgendaProvider;
using island::Card;

namespace {

qint64 ms(int d, int h, int m = 0) { return QDateTime(QDate(2027, 1, d), QTime(h, m)).toMSecsSinceEpoch(); } // 1/4 Monday

std::optional<Card> find(const QList<Card> &cards, const QString &prefix) {
    for (const auto &c : cards)
        if (c.id.startsWith(prefix))
            return c;
    return std::nullopt;
}

} // namespace

class TstAgendaProvider : public QObject {
    Q_OBJECT
    std::unique_ptr<QTemporaryDir> m_dir;
    qint64 m_now = 0;
    QStringList m_opened;

    std::unique_ptr<AgendaProvider> make(QJsonObject extra = {}) {
        QJsonObject agenda{{"todos_file", m_dir->filePath("todos.json")},
                           {"state_file", m_dir->filePath("state/agenda.json")},
                           {"ics", QJsonArray{m_dir->filePath("cal")}},
                           {"sound", ""}};
        for (auto it = extra.begin(); it != extra.end(); ++it)
            agenda.insert(it.key(), it.value());
        const auto cfg = island::Config::fromJson(QJsonDocument(QJsonObject{{"providers", QJsonObject{{"agenda", agenda}}}}).toJson());
        auto p = std::make_unique<AgendaProvider>(cfg, nullptr, [this] { return m_now; });
        p->setOpener([this](const QString &url) { m_opened << url; });
        return p;
    }
    QVariantList items(AgendaProvider &p) { return find(p.cards(), "agenda/today")->detail.value("items").toList(); }

private slots:
    void init() {
        m_dir = std::make_unique<QTemporaryDir>();
        QDir(m_dir->path()).mkpath("cal");
        QVERIFY(QFile::copy(QStringLiteral(ISLAND_TEST_FIXTURES "/agenda/work.ics"), m_dir->filePath("cal/work.ics")));
        m_now = ms(4, 9);
        m_opened.clear();
    }

    void typedTodoRingsThenReArmsForTomorrow() {
        auto p = make();
        p->answer("agenda/today", "每天 9:30 看邮件");
        QCOMPARE(p->todos().size(), 1);
        QVERIFY(QFile(m_dir->filePath("todos.json")).size() > 0);
        const QString rid = "todo:" + p->todos()[0].id;
        QCOMPARE(p->engine()->scheduler().find(rid)->at, ms(4, 9, 30));

        m_now = ms(4, 9, 30);
        p->engine()->tick();
        const auto card = find(p->cards(), "agenda/remind/" + rid);
        QVERIFY(card);
        QCOMPARE(card->urgency, 3);
        QCOMPARE(card->title, QString("看邮件"));
        QCOMPARE(card->value, QString("待办 · 每天"));
        QCoreApplication::processEvents(); // the re-arm queued from inside the engine's tick
        QCOMPARE(p->todos()[0].firedAt, ms(4, 9, 30));

        p->activate(card->id, "done");
        QCoreApplication::processEvents();
        QVERIFY(!find(p->cards(), "agenda/remind/" + rid));
        QCOMPARE(p->engine()->scheduler().find(rid)->at, ms(5, 9, 30));
        QVERIFY(items(*p)[0].toMap().value("done").toBool()); // ticked off on today's timeline
    }

    void fieldErrorShowsUnderTheField() {
        auto p = make();
        p->answer("agenda/today", "写周报");
        QVERIFY(find(p->cards(), "agenda/today")->detail.value("error").toString().contains("时间"));
        QVERIFY(p->todos().isEmpty());
        p->answer("agenda/today", "15:00 写周报");
        QVERIFY(find(p->cards(), "agenda/today")->detail.value("error").toString().isEmpty());
    }

    void todosWrittenByTheCliArePickedUp() {
        auto p = make();
        island::agenda::Todo t;
        t.id = "cli1";
        t.title = "写周报";
        t.time = QTime(15, 0);
        t.date = QDate(2027, 1, 4);
        t.createdAt = m_now;
        QFile f(m_dir->filePath("todos.json"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        QJsonObject doc = island::agenda::todosToJson({t});
        doc.insert("version", island::agenda::kTodosVersion);
        f.write(QJsonDocument(doc).toJson());
        f.close();
        QTRY_COMPARE_WITH_TIMEOUT(p->todos().size(), 1, 3000);
        QVERIFY(p->engine()->scheduler().find("todo:cli1"));
        // merged with the calendar, in time order, the first one ahead is next
        QStringList got;
        for (const auto &v : items(*p))
            got << v.toMap().value("time").toString() + " " + v.toMap().value("title").toString() + " " + v.toMap().value("state").toString();
        QCOMPARE(got, (QStringList{"10:00 站会 next", "15:00 写周报 later"}));
    }

    void meetingRemindsEarlyWithJoin() {
        auto p = make();
        m_now = ms(4, 9, 54);
        p->engine()->tick();
        QVERIFY(!find(p->cards(), "agenda/remind/event:"));
        m_now = ms(4, 9, 55); // 10:00 站会, 5 min ahead
        p->engine()->tick();
        const auto card = find(p->cards(), "agenda/remind/event:");
        QVERIFY(card);
        QCOMPARE(card->title, QString("站会"));
        QCOMPARE(card->value, QString("会议 10:00"));
        QCOMPARE(card->actions[0].id, QString("join"));
        p->activate(card->id, "join");
        QCOMPARE(m_opened, QStringList{"https://meeting.tencent.com/dm/abc123"});
        QVERIFY(!find(p->cards(), "agenda/remind/event:"));
        // the timeline's own join button
        m_opened.clear();
        p->activate("agenda/today", items(*p)[0].toMap().value("action").toString());
        QCOMPARE(m_opened, QStringList{"https://meeting.tencent.com/dm/abc123"});
    }

    void focusRingThenBreakThenIdle() {
        auto p = make();
        QVERIFY(!find(p->cards(), "agenda/focus"));
        p->activate("agenda/today", "focus-start");
        const auto focus = find(p->cards(), "agenda/focus");
        QVERIFY(focus);
        QCOMPARE(focus->kind, QString("progress")); // the pill's progress ring
        QVERIFY(focus->active);
        QCOMPARE(focus->progress, 0.0);
        QCOMPARE(focus->detail.value("endsAt").toLongLong(), ms(4, 9, 25)); // the page and pill count down from it
        QCOMPARE(focus->detail.value("totalMin").toInt(), 25);
        m_now += 750'000;
        QCOMPARE(find(p->cards(), "agenda/focus")->progress, 0.5);
        m_now = ms(4, 9, 25);
        p->engine()->tick();
        QCOMPARE(find(p->cards(), "agenda/remind/focus:")->title, QString("专注完成"));
        QCoreApplication::processEvents();
        QCOMPARE(find(p->cards(), "agenda/focus")->title, QString("休息中"));
        QCOMPARE(p->focus().rounds(QDate(2027, 1, 4)), 1);
        p->activate(find(p->cards(), "agenda/remind/focus:")->id, "done");
        m_now = ms(4, 9, 30);
        p->engine()->tick();
        QCoreApplication::processEvents();
        QCOMPARE(find(p->cards(), "agenda/remind/focus:")->title, QString("休息结束"));
        QVERIFY(!find(p->cards(), "agenda/focus"));
    }

    void waterGoalWindowAndUndo() {
        auto p = make({{"water_enabled", true}, {"water_goal", 2}, {"water_interval_min", 40}});
        const auto &s = p->engine()->scheduler();
        QCOMPARE(s.dueAt(*s.find("water")), ms(4, 9, 40));
        const auto water = [&] { return find(p->cards(), "agenda/today")->detail.value("water").toMap(); };
        QCOMPARE(water().value("next").toString(), QString("09:40")); // the page's 下次 says what the scheduler does
        m_now = ms(4, 9, 40);
        p->engine()->tick();
        const auto card = find(p->cards(), "agenda/remind/water");
        QVERIFY(card);
        QCOMPARE(card->subtitle, QString("今天 0/2 杯"));
        p->activate(card->id, "done"); // 喝了
        QCoreApplication::processEvents();
        QCOMPARE(p->water().count(QDate(2027, 1, 4)), 1);
        QCOMPARE(s.dueAt(*s.find("water")), ms(4, 10, 20));
        QCOMPARE(water().value("next").toString(), QString("10:20"));
        m_now = ms(4, 10);
        p->activate("agenda/today", "water-drink"); // goal met: nothing more today
        QCOMPARE(s.dueAt(*s.find("water")), ms(5, 9));
        QCOMPARE(water().value("next").toString(), QString()); // goal met: no 下次
        p->activate("agenda/today", "water-undo");
        QCOMPARE(p->water().count(QDate(2027, 1, 4)), 1);
        QCOMPARE(s.dueAt(*s.find("water")), ms(4, 10, 20));
        QCOMPARE(find(p->cards(), "agenda/today")->detail.value("water").toMap().value("count").toInt(), 1);
        m_now = ms(4, 21, 50);
        p->activate("agenda/today", "water-drink");
        p->activate("agenda/today", "water-undo"); // last cup 9:40 + 40 min is long past, window still open: now
        QVERIFY(s.dueAt(*s.find("water")) <= m_now);
    }

    // #119: 久坐提醒 (off by default) rings every sit_min; 午休不提醒 moves water and 久坐 past the nap
    void sitReminderAndNapQuiet() {
        {
            auto p = make();
            QVERIFY(!p->engine()->scheduler().find("sit"));
        }
        m_now = ms(4, 11, 30);
        auto p = make({{"sit_enabled", true}, {"sit_min", 60}, {"water_enabled", true}, {"water_interval_min", 40}});
        const auto &s = p->engine()->scheduler();
        QCOMPARE(s.dueAt(*s.find("sit")), ms(4, 13, 30));   // 12:30 is inside 12:00–13:30
        QCOMPARE(s.dueAt(*s.find("water")), ms(4, 13, 30)); // 12:10 too
        auto loud = make({{"sit_enabled", true}, {"sit_min", 60}, {"nap_quiet", false}});
        const auto &l = loud->engine()->scheduler();
        QCOMPARE(l.dueAt(*l.find("sit")), ms(4, 12, 30));
        m_now = ms(4, 14);
        auto early = make({{"sit_enabled", true}, {"sit_min", 30}});
        const auto &e = early->engine()->scheduler();
        QCOMPARE(e.dueAt(*e.find("sit")), ms(4, 14, 30));
        early->activate("agenda/today", "focus-start"); // a focus block is not interrupted: after its 25 min
        QCOMPARE(e.dueAt(*e.find("sit")), ms(4, 14, 30));
        m_now = ms(4, 14, 20);
        early->activate("agenda/today", "focus-stop");
        early->activate("agenda/today", "focus-start");
        QCOMPARE(e.dueAt(*e.find("sit")), ms(4, 14, 45));
    }

    void stateSurvivesARestart() {
        {
            auto p = make();
            p->activate("agenda/today", "focus-start");
        }
        m_now = ms(4, 9, 10);
        auto p = make();
        QVERIFY(p->focus().running());
        QCOMPARE(p->engine()->scheduler().nextWake(), ms(4, 9, 25));
    }
};

QTEST_GUILESS_MAIN(TstAgendaProvider)
#include "tst_agenda_provider.moc"
