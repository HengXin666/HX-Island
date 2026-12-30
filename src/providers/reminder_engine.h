// ReminderEngine: one single-shot timer at the next due reminder, urgency-3 cards, sound, done/snooze/silence/join
#pragma once

#include <QObject>
#include <QTimer>
#include <functional>

#include "../core/card.h"
#include "../core/sound_player.h"
#include "reminder_scheduler.h"

namespace island {

class ReminderEngine : public QObject {
    Q_OBJECT
public:
    using Clock = std::function<qint64()>;
    static constexpr qint64 kSnoozeMs = 10 * 60'000;

    explicit ReminderEngine(QString cardPrefix, QObject *parent = nullptr);

    void setClock(Clock clock) { m_clock = std::move(clock); }
    // How 加入会议 opens a link; default xdg-open (tests record it instead)
    using Opener = std::function<void(const QString &url)>;
    void setOpener(Opener open) { m_open = std::move(open); }
    // Webx reminders with deliver webx already ring through webx itself; this decides whether the island rings too
    void setSoundForSource(const QString &source, bool enabled) { m_soundBySource.insert(source, enabled); }
    // deliver island always rings here, since webx stays silent for it
    bool ringsHere(const Reminder &r) const;
    void setReminders(const QList<Reminder> &list);
    const ReminderScheduler &scheduler() const { return m_scheduler; }
    // Ms until the armed timer fires, -1 when nothing is armed
    qint64 armedInMs() const;

    QList<Card> cards() const;
    // Returns false when cardId is not one of this engine's cards
    bool activate(const QString &cardId, const QString &actionId);
    // Runs everything due at the clock's now; the timer calls it, tests may too
    void tick();

signals:
    void cardsChanged();
    void fired(const island::Reminder &r);
    void silenced(const island::Reminder &r);
    // the user closed the card: done, snooze or join (the agenda marks a todo done or counts a cup)
    void finished(const island::Reminder &r, const QString &actionId);

private:
    void arm();
    void connectSleepSignal();
    Q_SLOT void onPrepareForSleep(bool sleeping);
    qint64 now() const { return m_clock(); }

    QString m_prefix;
    Clock m_clock;
    Opener m_open;
    ReminderScheduler m_scheduler;
    QTimer m_timer;
    SoundPlayer m_sound;
    QHash<QString, bool> m_soundBySource;
    QHash<QString, qint64> m_openSince;
};

} // namespace island
