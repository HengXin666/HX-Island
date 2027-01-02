// agenda provider: todos (todos.json, hx-island todo add), calendars (.ics files, optional CalDAV), the focus timer
// and the water reminder. Everything that rings is a Reminder in one ReminderEngine (one single-shot timer at the
// next due); the day's timeline is the agenda/today card's detail, the focus run is agenda/focus (a progress ring in
// the collapsed pill). Wakes: that timer, todos.json / calendar file changes, a ring step while focusing, one
// single-shot at local midnight, and CalDAV only when the island opens (at most every caldav_min_gap_min)
#pragma once

#include <QFileSystemWatcher>
#include <QTimer>
#include <functional>

#include "../core/config.h"
#include "../core/provider.h"
#include "agenda_model.h"
#include "ics_parse.h"
#include "reminder_engine.h"

namespace island {

class CaldavClient;

class AgendaProvider : public Provider {
    Q_OBJECT
public:
    using Clock = std::function<qint64()>;
    AgendaProvider(const Config &cfg, QObject *parent = nullptr, Clock clock = {});

    QString id() const override { return QStringLiteral("agenda"); }
    QList<Card> cards() const override;
    void activate(const QString &cardId, const QString &actionId) override;
    // the page's field: a todo in words ("每天 9:00 站会")
    void answer(const QString &cardId, const QString &text) override;
    void setExpanded(bool expanded) override;

    ReminderEngine *engine() { return &m_engine; }
    void setOpener(ReminderEngine::Opener open);
    const QList<agenda::Todo> &todos() const { return m_todos; }
    const agenda::Focus &focus() const { return m_focus; }
    const agenda::Water &water() const { return m_water; }
    // calendar occurrences overlapping [from, to), every source merged and de-duplicated
    QList<ics::Event> events(const QDateTime &from, const QDateTime &to) const;
    // re-reads the files and re-arms now (the file watcher does this after 250 ms)
    void reload();

    static constexpr auto kTodayId = "agenda/today";
    static constexpr auto kFocusId = "agenda/focus";

private:
    qint64 now() const { return m_clock(); }
    QDateTime nowDt() const { return QDateTime::fromMSecsSinceEpoch(now()); }
    void readTodos();
    void changeTodos(const std::function<void(QList<agenda::Todo> &)> &change);
    void readCalendars();
    void readState();
    void writeState() const;
    void watch();
    void rearm();
    void rearmLater();
    void armRing();
    void armMidnight();
    void onFired(const Reminder &r);
    void onFinished(const Reminder &r, const QString &actionId);
    bool pageAction(const QString &actionId);
    Reminder base(const QString &id) const;
    static QString eventKey(const ics::Event &e);

    // agenda_cards.cpp
    Card todayCard() const;
    Card focusCard() const;
    QVariantList timeline(const QDate &day) const;
    QVariantMap focusDetail() const;
    QVariantMap waterDetail() const;

    Clock m_clock;
    ReminderEngine m_engine;
    ReminderEngine::Opener m_open;
    QFileSystemWatcher m_watcher;
    QTimer m_reload;   // single-shot: coalesces file events
    QTimer m_ring;     // single-shot: the next step of the focus ring
    QTimer m_midnight; // single-shot: the day's card turns over
    bool m_rearmQueued = false;
    CaldavClient *m_caldav = nullptr;

    QString m_todosFile;
    QString m_stateFile;
    QString m_caldavCache;
    QStringList m_icsPaths;
    QString m_sound;
    int m_leadMin = 5;
    qint64 m_startedAt = 0;

    QList<agenda::Todo> m_todos;
    QList<ics::Event> m_fileEvents;
    QList<ics::Event> m_caldavEvents;
    QString m_caldavError;
    QString m_fieldError;
    agenda::Focus m_focus;
    agenda::Water m_water;
    qint64 m_waterRangAt = -1;
    bool m_sitEnabled = false; // providers.agenda.sit_enabled / sit_min (久坐提醒)
    int m_sitMin = 60;
    qint64 m_sitRangAt = -1;
    int m_napFrom = -1; // providers.agenda.nap_quiet + nap_from / nap_to (午休不提醒, minutes of the day); -1 off
    int m_napTo = -1;
};

} // namespace island
