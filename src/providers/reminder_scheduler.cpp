// Reminder due-time logic, no timers here: ReminderEngine arms one single-shot timer at nextWake()
#include "reminder_scheduler.h"

#include <QDateTime>
#include <limits>

namespace island {

Reminder Reminder::fromJson(const QJsonObject &o, const QString &source) {
    Reminder r;
    r.id = o.value(QLatin1String("id")).toString();
    r.name = o.value(QLatin1String("name")).toString();
    r.enabled = o.value(QLatin1String("enabled")).toBool(true);
    r.intervalMinutes = qMax(1, o.value(QLatin1String("intervalMinutes")).toInt(40));
    r.title = o.value(QLatin1String("title")).toString(r.name);
    r.body = o.value(QLatin1String("body")).toString();
    r.icon = o.value(QLatin1String("icon")).toString();
    const auto sound = o.value(QLatin1String("sound")).toObject();
    if (sound.value(QLatin1String("kind")).toString() == QLatin1String("system"))
        r.soundFile = sound.value(QLatin1String("file")).toString();
    r.sticky = o.value(QLatin1String("sticky")).toBool(true);
    r.createdAt = o.value(QLatin1String("createdAt")).toInteger(0);
    const auto last = o.value(QLatin1String("lastFiredAt"));
    r.lastFiredAt = last.isDouble() ? last.toInteger() : -1;
    r.fireCount = o.value(QLatin1String("fireCount")).toInt();
    if (o.value(QLatin1String("deliver")).toString() == QLatin1String("island"))
        r.deliver = QStringLiteral("island");
    r.source = source;
    return r;
}

QJsonObject Reminder::toJson() const {
    QJsonObject sound{{QStringLiteral("kind"), soundFile.isEmpty() ? QStringLiteral("none") : QStringLiteral("system")}};
    if (!soundFile.isEmpty())
        sound.insert(QStringLiteral("file"), soundFile);
    QJsonObject o{{QStringLiteral("id"), id},
                  {QStringLiteral("name"), name},
                  {QStringLiteral("enabled"), enabled},
                  {QStringLiteral("intervalMinutes"), intervalMinutes},
                  {QStringLiteral("title"), title},
                  {QStringLiteral("body"), body},
                  {QStringLiteral("sound"), sound},
                  {QStringLiteral("sticky"), sticky},
                  {QStringLiteral("deliver"), deliver},
                  {QStringLiteral("createdAt"), createdAt},
                  {QStringLiteral("updatedAt"), createdAt},
                  {QStringLiteral("lastFiredAt"), lastFiredAt < 0 ? QJsonValue() : QJsonValue(lastFiredAt)},
                  {QStringLiteral("fireCount"), fireCount}};
    if (!icon.isEmpty())
        o.insert(QStringLiteral("icon"), icon);
    return o;
}

QList<Reminder> remindersFromJson(const QJsonArray &items, const QString &source) {
    QList<Reminder> out;
    for (const auto &v : items) {
        Reminder r = Reminder::fromJson(v.toObject(), source);
        if (!r.id.isEmpty())
            out.append(r);
    }
    return out;
}

void ReminderScheduler::setReminders(const QList<Reminder> &list) {
    QHash<QString, Reminder> old;
    for (const auto &r : std::as_const(m_items))
        old.insert(r.id, r);
    m_items = list;
    QSet<QString> ids;
    for (auto &r : m_items) {
        ids.insert(r.id);
        const auto it = old.constFind(r.id);
        if (it != old.constEnd() && it->lastFiredAt > r.lastFiredAt) {
            r.lastFiredAt = it->lastFiredAt;
            r.fireCount = qMax(r.fireCount, it->fireCount);
        }
    }
    m_open.intersect(ids);
    for (auto it = m_snoozeUntil.begin(); it != m_snoozeUntil.end();)
        it = ids.contains(it.key()) ? std::next(it) : m_snoozeUntil.erase(it);
}

const Reminder *ReminderScheduler::find(const QString &id) const {
    for (const auto &r : m_items)
        if (r.id == id)
            return &r;
    return nullptr;
}

qint64 fitWindow(qint64 ms, int from, int to) {
    if (from < 0 || to < 0 || from == to)
        return ms;
    const QDateTime t = QDateTime::fromMSecsSinceEpoch(ms);
    const int m = t.time().hour() * 60 + t.time().minute();
    const bool inside = from < to ? (m >= from && m < to) : (m >= from || m < to);
    if (inside)
        return ms;
    // outside: the window opens later today, or (before from < to wrapped) tomorrow
    const QDate day = from < to && m >= to ? t.date().addDays(1) : t.date();
    return QDateTime(day, QTime(from / 60, from % 60)).toMSecsSinceEpoch();
}

qint64 skipQuiet(qint64 ms, int from, int to) {
    if (from < 0 || to < 0 || from == to)
        return ms;
    const QDateTime t = QDateTime::fromMSecsSinceEpoch(ms);
    const int m = t.time().hour() * 60 + t.time().minute();
    const bool inside = from < to ? (m >= from && m < to) : (m >= from || m < to);
    if (!inside)
        return ms;
    // inside: the span ends later today, or (wrapped, before midnight) tomorrow
    const QDate day = from > to && m >= from ? t.date().addDays(1) : t.date();
    return QDateTime(day, QTime(to / 60, to % 60)).toMSecsSinceEpoch();
}

qint64 ReminderScheduler::dueAt(const Reminder &r) const {
    if (!r.enabled || m_open.contains(r.id))
        return -1;
    if (const auto it = m_snoozeUntil.constFind(r.id); it != m_snoozeUntil.constEnd())
        return *it;
    if (r.at >= 0)
        return r.lastFiredAt >= r.at ? -1 : r.at;
    const qint64 last = r.lastFiredAt >= 0 ? r.lastFiredAt : r.createdAt;
    const qint64 due = fitWindow(qMax(last + qint64(r.intervalMinutes) * 60'000, r.notBefore), r.windowFrom, r.windowTo);
    // a quiet span (午休) pushes it to the span's end, which may be outside the window again
    return fitWindow(skipQuiet(due, r.quietFrom, r.quietTo), r.windowFrom, r.windowTo);
}

qint64 ReminderScheduler::nextWake() const {
    qint64 best = std::numeric_limits<qint64>::max();
    for (const auto &r : m_items) {
        const qint64 due = dueAt(r);
        if (due >= 0 && due < best)
            best = due;
    }
    return best == std::numeric_limits<qint64>::max() ? -1 : best;
}

QStringList ReminderScheduler::takeDue(qint64 now) {
    QStringList fired;
    for (auto &r : m_items) {
        const qint64 due = dueAt(r);
        if (due < 0 || now < due)
            continue;
        m_open.insert(r.id);
        m_snoozeUntil.remove(r.id);
        r.lastFiredAt = now;
        r.fireCount += 1;
        fired.append(r.id);
    }
    return fired;
}

void ReminderScheduler::finish(const QString &id) { m_open.remove(id); }

void ReminderScheduler::snooze(const QString &id, qint64 now, qint64 ms) {
    m_open.remove(id);
    m_snoozeUntil.insert(id, now + ms);
}

} // namespace island
