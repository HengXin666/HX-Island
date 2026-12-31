// agenda provider: the agenda/today card (today's timeline, water, focus, the field's error) and agenda/focus
#include "agenda_provider.h"
#include "../core/icons.h"

#include <algorithm>

namespace island {

using namespace agenda;

namespace {

QString dayText(const QDate &d) {
    static const QStringList week = {QStringLiteral("周一"), QStringLiteral("周二"), QStringLiteral("周三"), QStringLiteral("周四"),
                                     QStringLiteral("周五"), QStringLiteral("周六"), QStringLiteral("周日")};
    return QStringLiteral("%1月%2日 ").arg(d.month()).arg(d.day()) + week.value(d.dayOfWeek() - 1);
}

struct Row {
    qint64 start;
    qint64 end; // == start for a todo
    QVariantMap item;
};

} // namespace

// rows: { id, kind todo|event|focus, time, end, title, sub, done, state past|now|next|later, startAt, action, url }
QVariantList AgendaProvider::timeline(const QDate &day) const {
    const qint64 t = now();
    QList<Row> rows;
    for (const Todo &todo : m_todos) {
        if (!todo.occursOn(day))
            continue;
        const qint64 at = QDateTime(day, todo.time).toMSecsSinceEpoch();
        rows.append({at, at,
                     {{QStringLiteral("id"), todo.id},
                      {QStringLiteral("kind"), QStringLiteral("todo")},
                      {QStringLiteral("time"), todo.time.toString(QStringLiteral("HH:mm"))},
                      {QStringLiteral("title"), todo.title},
                      {QStringLiteral("sub"), todo.repeatText()},
                      {QStringLiteral("done"), todo.doneFor(day)},
                      {QStringLiteral("action"), QStringLiteral("done:") + todo.id},
                      {QStringLiteral("remove"), QStringLiteral("delete:") + todo.id}}});
    }
    for (const ics::Event &e : events(QDateTime(day, QTime(0, 0)), QDateTime(day.addDays(1), QTime(0, 0)))) {
        const QDateTime s = e.start.toLocalTime(), en = e.end.toLocalTime();
        const QString link = ics::joinLink(e);
        QVariantMap item{{QStringLiteral("id"), eventKey(e)},
                         {QStringLiteral("kind"), QStringLiteral("event")},
                         {QStringLiteral("time"), e.allDay ? QStringLiteral("全天") : hhmm(s)},
                         {QStringLiteral("end"), e.allDay ? QString() : hhmm(en)},
                         {QStringLiteral("title"), e.summary},
                         {QStringLiteral("sub"), e.location.contains(QLatin1String("://")) ? QString() : e.location},
                         {QStringLiteral("done"), false}};
        if (!link.isEmpty())
            item.insert(QStringLiteral("action"), QStringLiteral("join:") + eventKey(e));
        rows.append({e.allDay ? s.toMSecsSinceEpoch() - 1 : s.toMSecsSinceEpoch(), en.toMSecsSinceEpoch(), item});
    }
    if (m_focus.running() && QDateTime::fromMSecsSinceEpoch(m_focus.startedAt).date() == day) {
        const bool work = m_focus.phase == Focus::Phase::Work;
        rows.append({m_focus.startedAt, m_focus.endsAt,
                     {{QStringLiteral("id"), QStringLiteral("focus")},
                      {QStringLiteral("kind"), QStringLiteral("focus")},
                      {QStringLiteral("time"), hhmm(QDateTime::fromMSecsSinceEpoch(m_focus.startedAt))},
                      {QStringLiteral("end"), hhmm(QDateTime::fromMSecsSinceEpoch(m_focus.endsAt))},
                      {QStringLiteral("title"), work ? QStringLiteral("专注") : QStringLiteral("休息")},
                      {QStringLiteral("done"), false}}});
    }
    std::stable_sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) { return a.start < b.start; });
    QVariantList out;
    bool nextGiven = false;
    for (Row &r : rows) {
        QString state;
        if (r.end > r.start && r.start <= t && t < r.end)
            state = QStringLiteral("now");
        else if ((r.end > r.start ? r.end : r.start) <= t || r.item.value(QStringLiteral("done")).toBool())
            state = QStringLiteral("past");
        else if (!nextGiven)
            state = QStringLiteral("next"), nextGiven = true;
        else
            state = QStringLiteral("later");
        r.item.insert(QStringLiteral("state"), state);
        r.item.insert(QStringLiteral("startAt"), r.start); // the page's 12 分钟后 chip
        out.append(r.item);
    }
    return out;
}

QVariantMap AgendaProvider::focusDetail() const {
    const bool work = m_focus.phase == Focus::Phase::Work;
    return {{QStringLiteral("phase"), !m_focus.running() ? QStringLiteral("idle") : work ? QStringLiteral("work") : QStringLiteral("break")},
            {QStringLiteral("progress"), m_focus.progress(now())},
            {QStringLiteral("startedAt"), m_focus.startedAt},
            {QStringLiteral("endsAt"), m_focus.endsAt},
            {QStringLiteral("until"), m_focus.running() ? hhmm(QDateTime::fromMSecsSinceEpoch(m_focus.endsAt)) : QString()},
            {QStringLiteral("totalMin"), m_focus.running() ? int((m_focus.endsAt - m_focus.startedAt + 30'000) / 60'000) : m_focus.workMin},
            {QStringLiteral("workMin"), m_focus.workMin},
            {QStringLiteral("breakMin"), m_focus.breakMin},
            {QStringLiteral("rounds"), m_focus.rounds(nowDt().date())}};
}

QVariantMap AgendaProvider::waterDetail() const {
    const auto clock = [](int m) { return QTime(m / 60, m % 60).toString(QStringLiteral("HH:mm")); };
    const QDate today = nowDt().date();
    // the next ring as the page says it: an interval after the last cup or ring (or now), inside the day's window
    QString next;
    if (m_water.enabled && m_water.count(today) < m_water.goal) {
        const qint64 from = qMax(m_water.lastCup(today), m_waterRangAt);
        const QDateTime at = QDateTime::fromMSecsSinceEpoch((from > 0 ? from : now()) + qint64(m_water.intervalMin) * 60'000);
        const int min = at.time().hour() * 60 + at.time().minute();
        if (at.date() == today && min <= m_water.toMin)
            next = hhmm(min < m_water.fromMin ? QDateTime(today, QTime(m_water.fromMin / 60, m_water.fromMin % 60)) : at);
    }
    return {{QStringLiteral("enabled"), m_water.enabled},
            {QStringLiteral("next"), next},
            {QStringLiteral("count"), m_water.count(today)},
            {QStringLiteral("goal"), m_water.goal},
            {QStringLiteral("intervalMin"), m_water.intervalMin},
            {QStringLiteral("window"), clock(m_water.fromMin) + QStringLiteral("–") + clock(m_water.toMin)}};
}

Card AgendaProvider::todayCard() const {
    const QDate today = nowDt().date();
    const QVariantList items = timeline(today);
    Card c;
    c.id = QString::fromLatin1(kTodayId);
    c.provider = id();
    c.kind = QStringLiteral("agenda");
    c.icon = icon::agenda;
    c.title = QStringLiteral("今天");
    int todos = 0, done = 0, meetings = 0;
    for (const QVariant &v : items) {
        const QVariantMap m = v.toMap();
        const bool todo = m.value(QStringLiteral("kind")) == QLatin1String("todo");
        todos += todo && !m.value(QStringLiteral("done")).toBool();
        done += todo && m.value(QStringLiteral("done")).toBool();
        meetings += m.value(QStringLiteral("kind")) == QLatin1String("event");
        if (m.value(QStringLiteral("state")) == QLatin1String("next"))
            c.value = m.value(QStringLiteral("time")).toString() + u' ' + m.value(QStringLiteral("title")).toString();
    }
    QStringList sub{dayText(today)};
    if (todos)
        sub.append(QStringLiteral("%1 项待办").arg(todos));
    if (meetings)
        sub.append(QStringLiteral("%1 个日程").arg(meetings));
    c.subtitle = sub.join(QStringLiteral(" · "));
    c.updatedAt = m_startedAt; // the page keeps its place among the stats
    c.detail = {{QStringLiteral("day"), dayText(today)},
                {QStringLiteral("items"), items},
                {QStringLiteral("todosDone"), done},
                {QStringLiteral("todosTotal"), todos + done},
                {QStringLiteral("water"), waterDetail()},
                {QStringLiteral("focus"), focusDetail()},
                {QStringLiteral("error"), m_fieldError},
                {QStringLiteral("calendarError"), m_caldavError},
                {QStringLiteral("placeholder"), QStringLiteral("15:00 写周报 · 每天 9:00 站会")}};
    c.actions = {m_focus.running() ? Action{QStringLiteral("focus-stop"), QStringLiteral("结束专注"), QStringLiteral("x"), QStringLiteral("plain")}
                                   : Action{QStringLiteral("focus-start"), QStringLiteral("专注 %1 分钟").arg(m_focus.workMin),
                                            icon::focus, QStringLiteral("primary")}};
    if (m_water.enabled)
        c.actions.append({QStringLiteral("water-drink"), QStringLiteral("喝了一杯"), QStringLiteral("plus"), QStringLiteral("plain")});
    return c;
}

Card AgendaProvider::focusCard() const {
    const bool work = m_focus.phase == Focus::Phase::Work;
    const qint64 left = qMax<qint64>(0, m_focus.endsAt - now());
    Card c;
    c.id = QString::fromLatin1(kFocusId);
    c.provider = id();
    c.kind = QStringLiteral("progress");
    c.icon = icon::focus;
    c.title = work ? QStringLiteral("专注中") : QStringLiteral("休息中");
    c.subtitle = QStringLiteral("到 %1 · 今天第 %2 轮")
                     .arg(hhmm(QDateTime::fromMSecsSinceEpoch(m_focus.endsAt)))
                     .arg(m_focus.rounds(nowDt().date()) + (work ? 1 : 0));
    c.value = QStringLiteral("还剩 %1 分钟").arg((left + 59'999) / 60'000);
    c.progress = m_focus.progress(now());
    c.active = true;
    c.urgency = 1;
    c.updatedAt = m_focus.startedAt;
    c.detail = focusDetail(); // the page and the pill count down from endsAt themselves
    c.actions = {{QStringLiteral("focus-stop"), QStringLiteral("结束"), QStringLiteral("x"), QStringLiteral("plain")}};
    if (!work)
        c.actions.append({QStringLiteral("focus-start"), QStringLiteral("再来一轮"), icon::focus, QStringLiteral("primary")});
    return c;
}

} // namespace island
