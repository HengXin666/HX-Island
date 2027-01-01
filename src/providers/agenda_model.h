// Agenda data, no timers or files here: todos and when they next occur, the focus (pomodoro) session, the day's
// water cups, and the text a user types to add a todo ("每周一三五 20:00 健身", "明天 9:30 交周报")
#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <optional>

namespace island::agenda {

enum class Repeat { Once, Daily, Weekly };

struct Todo {
    QString id;
    QString title;
    Repeat repeat = Repeat::Once;
    QTime time;           // local time of day it rings
    QDate date;           // Once: the day
    int weekdays = 0;     // Weekly: bit (dayOfWeek - 1), Monday = bit 0
    qint64 createdAt = 0;
    qint64 firedAt = -1;  // the occurrence that rang last (ms), -1 never
    QDate doneOn;         // Once: done when valid; Daily / Weekly: the last day it was ticked off

    bool occursOn(const QDate &day) const;
    bool doneFor(const QDate &day) const { return repeat == Repeat::Once ? doneOn.isValid() : doneOn == day; }
    // The occurrence to ring next, as a local time: a once todo's own time (even when past, until it rang or is
    // done), else the first occurrence after the one that rang; one missed while asleep rings for an hour more,
    // older ones are skipped. nullopt: nothing left to ring
    std::optional<QDateTime> nextRing(const QDateTime &now) const;
    QString repeatText() const; // 每天, 每周一三五, 1月4日 / 明天 is up to the page

    QJsonObject toJson() const;
    static std::optional<Todo> fromJson(const QJsonObject &o);
};

// todos.json: {"version": kTodosVersion, "todos": [...]}, read and written with state_json.h
inline constexpr int kTodosVersion = 1;
inline const QStringList kTodosKeys{QStringLiteral("todos")};
QList<Todo> todosFromJson(const QJsonObject &doc);
QJsonObject todosToJson(const QList<Todo> &todos);
QString newTodoId();

// "一三五", "1,3,5", "mon,wed,fri", "工作日", "周末" -> weekday bits; 0 when nothing parsed
int parseWeekdays(const QString &text);
// "15:00", "9:30", "15点", "3点半", "下午3点", "晚上8点20" -> time; invalid when not a time
QTime parseTime(const QString &text);

struct ParsedTodo {
    std::optional<Todo> todo;
    QString error; // 中文, shown under the field
};
// The expanded page's field: [每天|工作日|每周<days>] [今天|明天|后天|YYYY-MM-DD|M月D日|M/D] <time> <title>, the parts
// in any order, the time required. A once todo with no day rings today, or tomorrow when the time has passed
ParsedTodo parseTodoInput(const QString &text, const QDateTime &now);

// The focus timer: work, then a break, then idle. Times are wall ms
struct Focus {
    enum class Phase { Idle, Work, Break };
    Phase phase = Phase::Idle;
    qint64 startedAt = 0;
    qint64 endsAt = 0;
    int workMin = 25;
    int breakMin = 5;
    int roundsToday = 0; // work phases finished today
    QDate roundsDay;

    bool running() const { return phase != Phase::Idle; }
    double progress(qint64 now) const; // 0..1 of the current phase, -1 idle
    void startWork(qint64 now);
    void startBreak(qint64 now);
    void stop() { phase = Phase::Idle; startedAt = endsAt = 0; }
    // The phase ran out at now: work -> break (and counts a round), break -> idle. Returns the finished phase
    Phase advance(qint64 now);
    int rounds(const QDate &today) const { return roundsDay == today ? roundsToday : 0; }

    QJsonObject toJson() const;
    static Focus fromJson(const QJsonObject &o, int workMin, int breakMin);
};

// The day's water: a goal of cups, rung every interval inside a time window
struct Water {
    bool enabled = false;
    int goal = 8;
    int intervalMin = 40;
    int fromMin = 9 * 60;
    int toMin = 22 * 60;
    QDate day;
    QList<qint64> cups; // when each of the day's cups was drunk

    int count(const QDate &today) const { return day == today ? int(cups.size()) : 0; }
    void drink(qint64 now);
    bool undo(const QDate &today); // false when there was nothing to take back
    // when the next reminder may ring: after the last cup (or now) by the interval, and tomorrow once the goal is met
    qint64 lastCup(const QDate &today) const { return count(today) ? cups.last() : -1; }

    QJsonObject stateJson() const;
    void readState(const QJsonObject &o);
};

QString hhmm(const QDateTime &t);

} // namespace island::agenda
