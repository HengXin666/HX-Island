// ReminderEngine: timer arming, card building and the three reminder actions
#include "reminder_engine.h"
#include "../core/icons.h"

#include <QDBusConnection>
#include <QProcess>

#include "../core/provider.h"
#include <limits>

namespace island {

namespace {

const QString kDone = QStringLiteral("done");
const QString kSnooze = QStringLiteral("snooze");
const QString kSilence = QStringLiteral("silence");
const QString kJoin = QStringLiteral("join");
// QTimer takes int ms; re-arming at the cap is harmless because tick() re-reads the wall clock
constexpr qint64 kMaxArmMs = std::numeric_limits<int>::max() / 2;

} // namespace

ReminderEngine::ReminderEngine(QString cardPrefix, QObject *parent)
    : QObject(parent), m_prefix(std::move(cardPrefix)), m_clock(&nowMs),
      m_open([](const QString &url) { startDetachedClean(QStringLiteral("xdg-open"), {url}); }), m_sound(this) {
    m_timer.setSingleShot(true);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &ReminderEngine::tick);
    connectSleepSignal();
}

void ReminderEngine::connectSleepSignal() {
    // Monotonic timers stop during suspend; re-arm from the wall clock after resume
    auto bus = QDBusConnection::systemBus();
    if (bus.isConnected())
        bus.connect(QStringLiteral("org.freedesktop.login1"), QStringLiteral("/org/freedesktop/login1"),
                    QStringLiteral("org.freedesktop.login1.Manager"), QStringLiteral("PrepareForSleep"), this,
                    SLOT(onPrepareForSleep(bool)));
}

void ReminderEngine::onPrepareForSleep(bool sleeping) {
    if (!sleeping)
        tick();
}

void ReminderEngine::setReminders(const QList<Reminder> &list) {
    const auto before = cards();
    m_scheduler.setReminders(list);
    for (auto it = m_openSince.begin(); it != m_openSince.end();) {
        if (m_scheduler.isOpen(it.key())) {
            ++it;
        } else {
            m_sound.stop(it.key());
            it = m_openSince.erase(it);
        }
    }
    tick();
    if (cards() != before)
        emit cardsChanged();
}

bool ReminderEngine::ringsHere(const Reminder &r) const {
    return r.deliver == QLatin1String("island") || m_soundBySource.value(r.source, true);
}

qint64 ReminderEngine::armedInMs() const { return m_timer.isActive() ? m_timer.remainingTime() : -1; }

void ReminderEngine::arm() {
    const qint64 wake = m_scheduler.nextWake();
    if (wake < 0) {
        m_timer.stop();
        return;
    }
    m_timer.start(int(qBound<qint64>(0, wake - now(), kMaxArmMs)));
}

void ReminderEngine::tick() {
    const qint64 t = now();
    const QStringList due = m_scheduler.takeDue(t);
    for (const auto &id : due) {
        const Reminder *found = m_scheduler.find(id);
        if (!found)
            continue;
        const Reminder r = *found;
        m_openSince.insert(id, t);
        if (ringsHere(r) && !r.soundFile.isEmpty())
            m_sound.play(id, r.soundFile);
        emit fired(r);
    }
    arm();
    if (!due.isEmpty())
        emit cardsChanged();
}

QList<Card> ReminderEngine::cards() const {
    QList<Card> out;
    for (const auto &r : m_scheduler.reminders()) {
        if (!m_scheduler.isOpen(r.id))
            continue;
        Card c;
        c.id = m_prefix + r.id;
        c.provider = m_prefix.section(QLatin1Char('/'), 0, 0);
        c.kind = QStringLiteral("reminder");
        c.title = r.title;
        c.subtitle = r.body;
        c.icon = r.icon.isEmpty() ? icon::reminder : r.icon;
        c.value = r.label;
        c.urgency = 3;
        c.active = m_sound.isPlaying(r.id);
        c.updatedAt = m_openSince.value(r.id, r.lastFiredAt);
        const QString done = r.doneLabel.isEmpty() ? QStringLiteral("知道了") : r.doneLabel;
        // a meeting with a link: joining is the white pill, 知道了 a label beside it
        if (!r.url.isEmpty())
            c.actions.append({kJoin, QStringLiteral("加入会议"), QStringLiteral("external-link"), QStringLiteral("primary")});
        c.actions.append({kDone, done, QStringLiteral("check"), r.url.isEmpty() ? QStringLiteral("primary") : QStringLiteral("plain")});
        if (r.snoozable)
            c.actions.append({kSnooze, QStringLiteral("10 分钟后"), QStringLiteral("clock"), QStringLiteral("plain")});
        c.actions.append({kSilence, QStringLiteral("静音"), QStringLiteral("volume-x"), QStringLiteral("plain")});
        out.append(c);
    }
    return out;
}

bool ReminderEngine::activate(const QString &cardId, const QString &actionId) {
    if (!cardId.startsWith(m_prefix))
        return false;
    const QString id = cardId.mid(m_prefix.size());
    const Reminder *found = m_scheduler.find(id);
    if (!found || !m_scheduler.isOpen(id))
        return true;
    const Reminder r = *found;
    m_sound.stop(id);
    emit silenced(r);
    if (actionId == kSilence) {
        emit cardsChanged();
        return true;
    }
    if (actionId == kJoin)
        m_open(r.url);
    if (actionId == kSnooze && r.snoozable)
        m_scheduler.snooze(id, now(), kSnoozeMs);
    else
        m_scheduler.finish(id);
    m_openSince.remove(id);
    emit finished(r, actionId);
    tick();
    emit cardsChanged();
    return true;
}

} // namespace island
