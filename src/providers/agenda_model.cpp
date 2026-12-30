// Agenda data: todo recurrence, todos.json, the field's parser, focus phases and the day's water cups
#include "agenda_model.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QUuid>

namespace island::agenda {

namespace {

constexpr qint64 kGraceMs = 3600'000; // a repeating todo missed while asleep still rings within the hour
constexpr int kWeekdaysWork = 0x1f;   // 周一 .. 周五
constexpr int kWeekdaysEnd = 0x60;    // 周六, 周日
const QString kDigits = QStringLiteral("一二三四五六日");

QString repeatName(Repeat r) {
    return r == Repeat::Daily ? QStringLiteral("daily") : r == Repeat::Weekly ? QStringLiteral("weekly") : QStringLiteral("once");
}

// a day number 1..7 (Monday 1) from one character or word, 0 when it is none
int dayNumber(const QString &w) {
    static const QStringList en = {QStringLiteral("mon"), QStringLiteral("tue"), QStringLiteral("wed"), QStringLiteral("thu"),
                                   QStringLiteral("fri"), QStringLiteral("sat"), QStringLiteral("sun")};
    if (w.size() == 1) {
        if (w == QStringLiteral("天"))
            return 7;
        if (const int i = int(kDigits.indexOf(w)); i >= 0)
            return i + 1;
        if (w[0] >= u'1' && w[0] <= u'7')
            return w[0].unicode() - u'0';
        return 0;
    }
    const int i = int(en.indexOf(w.left(3).toLower()));
    return i >= 0 ? i + 1 : 0;
}

int pmHour(const QString &prefix, int h) {
    if (h < 12 && (prefix == QStringLiteral("下午") || prefix == QStringLiteral("晚上") || prefix == QStringLiteral("傍晚")))
        return h + 12;
    if (prefix == QStringLiteral("中午") && h < 6)
        return h + 12;
    return h;
}

// removes the first match of re from text and returns it
QRegularExpressionMatch take(QString &text, const QRegularExpression &re) {
    const auto m = re.match(text);
    if (m.hasMatch())
        text.replace(m.capturedStart(), m.capturedLength(), QStringLiteral(" "));
    return m;
}

} // namespace

bool Todo::occursOn(const QDate &day) const {
    if (createdAt > 0 && day < QDateTime::fromMSecsSinceEpoch(createdAt).date() && repeat != Repeat::Once)
        return false;
    switch (repeat) {
    case Repeat::Once: return day == date;
    case Repeat::Daily: return true;
    case Repeat::Weekly: return (weekdays >> (day.dayOfWeek() - 1)) & 1;
    }
    return false;
}

std::optional<QDateTime> Todo::nextRing(const QDateTime &now) const {
    if (!time.isValid())
        return std::nullopt;
    if (repeat == Repeat::Once) {
        if (doneOn.isValid() || !date.isValid())
            return std::nullopt;
        const QDateTime t(date, time);
        if (firedAt >= t.toMSecsSinceEpoch())
            return std::nullopt;
        return t;
    }
    if (repeat == Repeat::Weekly && (weekdays & 0x7f) == 0)
        return std::nullopt;
    const qint64 from = qMax(firedAt >= 0 ? firedAt + 1 : createdAt, now.toMSecsSinceEpoch() - kGraceMs);
    const QDate first = QDateTime::fromMSecsSinceEpoch(from).date();
    for (int i = 0; i <= 8; ++i) {
        const QDate d = first.addDays(i);
        if (!occursOn(d) || doneOn == d)
            continue;
        const QDateTime t(d, time);
        if (t.toMSecsSinceEpoch() >= from)
            return t;
    }
    return std::nullopt;
}

QString Todo::repeatText() const {
    if (repeat == Repeat::Daily)
        return QStringLiteral("每天");
    if (repeat == Repeat::Weekly) {
        if (weekdays == kWeekdaysWork)
            return QStringLiteral("工作日");
        if (weekdays == kWeekdaysEnd)
            return QStringLiteral("周末");
        QString s = QStringLiteral("每周");
        for (int i = 0; i < 7; ++i)
            if ((weekdays >> i) & 1)
                s += kDigits[i];
        return s;
    }
    return QString();
}

QJsonObject Todo::toJson() const {
    QJsonObject o{{QStringLiteral("id"), id},
                  {QStringLiteral("title"), title},
                  {QStringLiteral("repeat"), repeatName(repeat)},
                  {QStringLiteral("time"), time.toString(QStringLiteral("HH:mm"))},
                  {QStringLiteral("createdAt"), createdAt}};
    if (repeat == Repeat::Once)
        o.insert(QStringLiteral("date"), date.toString(Qt::ISODate));
    if (repeat == Repeat::Weekly) {
        QJsonArray days;
        for (int i = 0; i < 7; ++i)
            if ((weekdays >> i) & 1)
                days.append(i + 1);
        o.insert(QStringLiteral("weekdays"), days);
    }
    if (firedAt >= 0)
        o.insert(QStringLiteral("firedAt"), firedAt);
    if (doneOn.isValid())
        o.insert(QStringLiteral("doneOn"), doneOn.toString(Qt::ISODate));
    return o;
}

std::optional<Todo> Todo::fromJson(const QJsonObject &o) {
    Todo t;
    t.id = o.value(QLatin1String("id")).toString();
    t.title = o.value(QLatin1String("title")).toString().trimmed();
    const QString repeat = o.value(QLatin1String("repeat")).toString();
    t.repeat = repeat == QLatin1String("daily") ? Repeat::Daily : repeat == QLatin1String("weekly") ? Repeat::Weekly : Repeat::Once;
    t.time = QTime::fromString(o.value(QLatin1String("time")).toString(), QStringLiteral("H:mm"));
    t.date = QDate::fromString(o.value(QLatin1String("date")).toString(), Qt::ISODate);
    for (const auto &d : o.value(QLatin1String("weekdays")).toArray())
        if (d.toInt() >= 1 && d.toInt() <= 7)
            t.weekdays |= 1 << (d.toInt() - 1);
    t.createdAt = o.value(QLatin1String("createdAt")).toInteger(0);
    t.firedAt = o.value(QLatin1String("firedAt")).toInteger(-1);
    t.doneOn = QDate::fromString(o.value(QLatin1String("doneOn")).toString(), Qt::ISODate);
    if (t.id.isEmpty() || t.title.isEmpty() || !t.time.isValid() || (t.repeat == Repeat::Once && !t.date.isValid()))
        return std::nullopt;
    return t;
}

QList<Todo> todosFromJson(const QByteArray &json) {
    QList<Todo> out;
    for (const auto &v : QJsonDocument::fromJson(json).object().value(QLatin1String("todos")).toArray())
        if (auto t = Todo::fromJson(v.toObject()))
            out.append(*t);
    return out;
}

QByteArray todosToJson(const QList<Todo> &todos) {
    QJsonArray items;
    for (const auto &t : todos)
        items.append(t.toJson());
    return QJsonDocument(QJsonObject{{QStringLiteral("version"), 1}, {QStringLiteral("todos"), items}}).toJson();
}

QString newTodoId() { return QStringLiteral("t") + QUuid::createUuid().toString(QUuid::Id128).left(10); }

int parseWeekdays(const QString &text) {
    QString s = text.trimmed().toLower();
    if (s.contains(QStringLiteral("工作日")) || s == QLatin1String("weekdays"))
        return kWeekdaysWork;
    if (s.contains(QStringLiteral("周末")) || s == QLatin1String("weekends"))
        return kWeekdaysEnd;
    s.remove(QStringLiteral("星期")).remove(u'周');
    int bits = 0;
    // words (mon,wed) split on separators; Chinese digits and numbers count one character each
    for (const QString &part : s.split(QRegularExpression(QStringLiteral("[\\s,，、/]+")), Qt::SkipEmptyParts)) {
        if (part.size() > 1 && part[0].isLetter() && part[0].unicode() < 128) {
            if (const int d = dayNumber(part))
                bits |= 1 << (d - 1);
            continue;
        }
        for (const QChar c : part)
            if (const int d = dayNumber(QString(c)))
                bits |= 1 << (d - 1);
    }
    return bits;
}

QTime parseTime(const QString &text) {
    static const QRegularExpression clock(QStringLiteral("^(上午|早上|中午|下午|晚上|傍晚)?\\s*(\\d{1,2})[:：](\\d{2})$"));
    static const QRegularExpression dian(QStringLiteral("^(上午|早上|中午|下午|晚上|傍晚)?\\s*(\\d{1,2})点(半|(\\d{1,2})分?)?$"));
    const QString s = text.trimmed();
    if (const auto m = clock.match(s); m.hasMatch())
        return QTime(pmHour(m.captured(1), m.captured(2).toInt()), m.captured(3).toInt());
    if (const auto m = dian.match(s); m.hasMatch()) {
        const int min = m.captured(3) == QStringLiteral("半") ? 30 : m.captured(4).toInt();
        return QTime(pmHour(m.captured(1), m.captured(2).toInt()), min);
    }
    return QTime();
}

ParsedTodo parseTodoInput(const QString &input, const QDateTime &now) {
    static const QRegularExpression daily(QStringLiteral("(每天|每日|天天)"));
    static const QRegularExpression weekly(QStringLiteral("((每周|每星期)\\s*([一二三四五六日天1-7、,，]*)|工作日|周末)"));
    static const QRegularExpression relDay(QStringLiteral("(今天|明天|后天)"));
    static const QRegularExpression isoDay(QStringLiteral("(\\d{4})-(\\d{1,2})-(\\d{1,2})"));
    static const QRegularExpression cnDay(QStringLiteral("(\\d{1,2})月(\\d{1,2})[日号]?"));
    static const QRegularExpression time(
        QStringLiteral("((上午|早上|中午|下午|晚上|傍晚)?\\s*\\d{1,2}[:：]\\d{2}|(上午|早上|中午|下午|晚上|傍晚)?\\s*\\d{1,2}点(半|\\d{1,2}分?)?)"));
    QString rest = input;
    Todo t;
    t.createdAt = now.toMSecsSinceEpoch();
    if (const auto m = take(rest, weekly); m.hasMatch()) {
        t.repeat = Repeat::Weekly;
        const QString days = m.captured(2).isEmpty() ? m.captured(1) : m.captured(3);
        t.weekdays = parseWeekdays(days);
        if (t.weekdays == 0)
            t.weekdays = 1 << (now.date().dayOfWeek() - 1);
    } else if (take(rest, daily).hasMatch()) {
        t.repeat = Repeat::Daily;
    }
    QDate day;
    bool dated = false; // a day was written, valid or not
    if (const auto m = take(rest, isoDay); m.hasMatch()) {
        dated = true;
        day = QDate(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt());
    } else if (const auto c = take(rest, cnDay); c.hasMatch()) {
        dated = true;
        day = QDate(now.date().year(), c.captured(1).toInt(), c.captured(2).toInt());
        if (day.isValid() && day < now.date())
            day = day.addYears(1);
    } else if (const auto r = take(rest, relDay); r.hasMatch())
        day = now.date().addDays(r.captured(1) == QStringLiteral("今天") ? 0 : r.captured(1) == QStringLiteral("明天") ? 1 : 2);
    const auto tm = take(rest, time);
    t.time = tm.hasMatch() ? parseTime(tm.captured(1)) : QTime();
    t.title = rest.simplified();
    if (!t.time.isValid())
        return {std::nullopt, QStringLiteral("写上时间, 如 15:00 写周报")};
    if (t.title.isEmpty())
        return {std::nullopt, QStringLiteral("写上要做什么")};
    if (t.repeat == Repeat::Once) {
        if (dated && !day.isValid())
            return {std::nullopt, QStringLiteral("日期不对")};
        t.date = day.isValid() ? day : QDateTime(now.date(), t.time) > now ? now.date() : now.date().addDays(1);
    }
    t.id = newTodoId();
    return {t, QString()};
}

double Focus::progress(qint64 now) const {
    if (!running() || endsAt <= startedAt)
        return -1;
    return qBound(0.0, double(now - startedAt) / double(endsAt - startedAt), 1.0);
}

void Focus::startWork(qint64 now) {
    phase = Phase::Work;
    startedAt = now;
    endsAt = now + qint64(workMin) * 60'000;
}

void Focus::startBreak(qint64 now) {
    phase = Phase::Break;
    startedAt = now;
    endsAt = now + qint64(breakMin) * 60'000;
}

Focus::Phase Focus::advance(qint64 now) {
    const Phase was = phase;
    if (was == Phase::Work) {
        const QDate today = QDateTime::fromMSecsSinceEpoch(now).date();
        roundsToday = rounds(today) + 1;
        roundsDay = today;
        startBreak(now);
    } else {
        stop();
    }
    return was;
}

QJsonObject Focus::toJson() const {
    return {{QStringLiteral("phase"), phase == Phase::Work ? QStringLiteral("work") : phase == Phase::Break ? QStringLiteral("break") : QStringLiteral("idle")},
            {QStringLiteral("startedAt"), startedAt},
            {QStringLiteral("endsAt"), endsAt},
            {QStringLiteral("rounds"), roundsToday},
            {QStringLiteral("roundsDay"), roundsDay.toString(Qt::ISODate)}};
}

Focus Focus::fromJson(const QJsonObject &o, int workMin, int breakMin) {
    Focus f;
    f.workMin = workMin;
    f.breakMin = breakMin;
    const QString p = o.value(QLatin1String("phase")).toString();
    f.phase = p == QLatin1String("work") ? Phase::Work : p == QLatin1String("break") ? Phase::Break : Phase::Idle;
    f.startedAt = o.value(QLatin1String("startedAt")).toInteger();
    f.endsAt = o.value(QLatin1String("endsAt")).toInteger();
    if (f.endsAt <= f.startedAt)
        f.stop();
    f.roundsToday = o.value(QLatin1String("rounds")).toInt();
    f.roundsDay = QDate::fromString(o.value(QLatin1String("roundsDay")).toString(), Qt::ISODate);
    return f;
}

void Water::drink(qint64 now) {
    const QDate today = QDateTime::fromMSecsSinceEpoch(now).date();
    if (day != today) {
        day = today;
        cups.clear();
    }
    cups.append(now);
}

bool Water::undo(const QDate &today) {
    if (count(today) == 0)
        return false;
    cups.removeLast();
    return true;
}

QJsonObject Water::stateJson() const {
    QJsonArray list;
    for (const qint64 c : cups)
        list.append(c);
    return {{QStringLiteral("enabled"), enabled}, {QStringLiteral("day"), day.toString(Qt::ISODate)}, {QStringLiteral("cups"), list}};
}

void Water::readState(const QJsonObject &o) {
    if (o.contains(QLatin1String("enabled")))
        enabled = o.value(QLatin1String("enabled")).toBool();
    day = QDate::fromString(o.value(QLatin1String("day")).toString(), Qt::ISODate);
    cups.clear();
    for (const auto &v : o.value(QLatin1String("cups")).toArray())
        cups.append(v.toInteger());
}

QString hhmm(const QDateTime &t) { return t.toString(QStringLiteral("HH:mm")); }

} // namespace island::agenda
