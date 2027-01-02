// Reminder timing, ported from HX-webx server/src/reminders.ts: due iff now - lastFiredAt >= interval,
// missed fires collapse into one, an open reminder never stacks; plus island-only snooze, one-off times (at) and a
// time-of-day window (the agenda's todos, meetings, focus and water)
#pragma once

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QSet>
#include <QString>

namespace island {

struct Reminder {
    QString id;
    QString name;
    bool enabled = true;
    int intervalMinutes = 40;
    QString title;
    QString body;
    QString icon;
    QString soundFile; // empty = silent (webx sound.kind none)
    bool sticky = true;
    qint64 createdAt = 0;
    qint64 lastFiredAt = -1; // -1 = never (webx null)
    int fireCount = 0;
    QString source; // webx or local
    QString deliver = QStringLiteral("webx"); // webx: webx notifies and rings; island: the island rings and writes back
    // island only (agenda), not in reminders.json:
    qint64 at = -1;      // >= 0: due once at this wall time instead of every interval; the owner moves it on after it fired
    int windowFrom = -1; // interval reminders fire only inside [windowFrom, windowTo) local minutes of the day; -1 all day
    int windowTo = -1;
    int quietFrom = -1;  // ... and never inside [quietFrom, quietTo) (午休不提醒); -1 none
    int quietTo = -1;
    qint64 notBefore = 0; // never due before this (the day's water goal is met: tomorrow's window)
    QString label;        // the card's small kind line (待办, 会议 10:00); empty = 提醒
    QString url;          // a meeting's join link: the card's primary action is 加入会议
    QString doneLabel;    // empty = 知道了
    bool snoozable = true;

    static Reminder fromJson(const QJsonObject &o, const QString &source);
    QJsonObject toJson() const; // webx reminders.json item shape
};

QList<Reminder> remindersFromJson(const QJsonArray &items, const QString &source);

// The first moment at or after ms inside the local window [from, to) (minutes of the day, to < from wraps past
// midnight); ms itself when the window is unset
qint64 fitWindow(qint64 ms, int from, int to);
// The first moment at or after ms outside the local quiet span [from, to) (to < from wraps past midnight); ms itself
// when it is outside or the span is unset
qint64 skipQuiet(qint64 ms, int from, int to);

class ReminderScheduler {
public:
    // Replaces the list; keeps open/snooze state for ids still present and the newer lastFiredAt of the two
    void setReminders(const QList<Reminder> &list);
    const QList<Reminder> &reminders() const { return m_items; }
    const Reminder *find(const QString &id) const;

    // When r is next due, or -1 when it cannot fire (disabled or still open)
    qint64 dueAt(const Reminder &r) const;
    // Earliest dueAt over all reminders, -1 when none
    qint64 nextWake() const;
    // Fires every reminder due at now: marks it open, lastFiredAt = now, fireCount + 1
    QStringList takeDue(qint64 now);

    bool isOpen(const QString &id) const { return m_open.contains(id); }
    bool isSnoozed(const QString &id) const { return m_snoozeUntil.contains(id); }
    // The user closed the card; next due counts from lastFiredAt again
    void finish(const QString &id);
    // Closes the card and makes it due again at now + ms, whatever the interval says
    void snooze(const QString &id, qint64 now, qint64 ms);

private:
    QList<Reminder> m_items;
    QSet<QString> m_open;
    QHash<QString, qint64> m_snoozeUntil;
};

} // namespace island
