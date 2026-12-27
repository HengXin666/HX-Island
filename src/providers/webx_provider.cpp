// webx provider: startup read, 15 s ETag poll only while expanded, reminders scheduled locally
#include "webx_provider.h"
#include "../core/icons.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>

#include "../core/http.h"

namespace island {

WebxProvider::WebxProvider(const Config &cfg, QObject *parent)
    : Provider(parent), m_engine(QStringLiteral("webx/reminder/"), this) {
    m_url = cfg.string(id(), QStringLiteral("url"), QStringLiteral("http://127.0.0.1:36000"));
    m_localFile = expandPath(cfg.string(id(), QStringLiteral("reminders_file")));
    m_client = new WebxClient(makeLocalNam(this), QUrl(m_url), cfg.string(id(), QStringLiteral("token_file")), this);
    m_engine.setSoundForSource(QStringLiteral("webx"), cfg.boolean(id(), QStringLiteral("sound_for_webx"), false));
    m_engine.setSoundForSource(QStringLiteral("local"), true);
    m_poll.setInterval(qMax(5000, cfg.integer(id(), QStringLiteral("poll_ms"), 15000)));
    connect(&m_poll, &QTimer::timeout, this, &WebxProvider::refresh);
    connect(m_client, &WebxClient::snapshotReady, this, &WebxProvider::onSnapshot);
    connect(m_client, &WebxClient::snapshotFailed, this, &WebxProvider::onSnapshotFailed);
    connect(m_client, &WebxClient::remindersReady, this, [this](const QJsonArray &items) {
        m_usingLocal = false;
        m_haveWebxReminders = true;
        m_engine.setReminders(remindersFromJson(items, QStringLiteral("webx")));
        emit cardsChanged();
    });
    // Once webx gave its list, an outage keeps scheduling that list instead of switching to the local file
    connect(m_client, &WebxClient::remindersFailed, this, [this] {
        if (!m_haveWebxReminders)
            useLocalReminders();
    });
    connect(&m_engine, &ReminderEngine::cardsChanged, this, &Provider::cardsChanged);
    connect(&m_engine, &ReminderEngine::fired, this, &WebxProvider::persistLocal);
    // deliver island: webx neither notifies nor counts, so the island writes the fire back once the card is up
    connect(&m_engine, &ReminderEngine::fired, this, [this](const Reminder &r) {
        if (r.source == QLatin1String("webx") && r.deliver == QLatin1String("island"))
            m_client->reminderFired(r.id, r.lastFiredAt);
    });
    connect(&m_engine, &ReminderEngine::silenced, this, [this](const Reminder &r) {
        if (r.source == QLatin1String("webx") && r.deliver != QLatin1String("island"))
            m_client->silenceReminder(r.id);
    });
    QTimer::singleShot(0, this, &WebxProvider::refresh);
}

void WebxProvider::refresh() {
    m_client->fetchSnapshot();
    m_client->fetchReminders();
}

void WebxProvider::setExpanded(bool expanded) {
    if (expanded) {
        refresh();
        m_poll.start();
    } else {
        m_poll.stop();
    }
}

void WebxProvider::onSnapshot(const WebxSummary &s, bool changed) {
    const bool wasReachable = m_reachable;
    m_reachable = true;
    if (!changed && wasReachable)
        return;
    m_summary = s;
    m_updatedAt = nowMs();
    emit cardsChanged();
}

void WebxProvider::onSnapshotFailed() {
    if (!m_reachable)
        return;
    m_reachable = false;
    m_updatedAt = nowMs();
    emit cardsChanged();
}

QJsonObject WebxProvider::defaultLocalReminders() {
    const qint64 now = nowMs();
    Reminder r;
    r.id = QStringLiteral("rem_drink_water");
    r.name = QStringLiteral("喝水提醒");
    r.enabled = false;
    r.intervalMinutes = 40;
    r.title = QStringLiteral("该喝水啦～");
    r.body = QStringLiteral("主人，再不喝水皮肤会变差的哦！现在去接一杯吧～");
    r.soundFile = QStringLiteral("/usr/share/sounds/freedesktop/stereo/complete.oga");
    r.sticky = true;
    r.createdAt = now;
    r.lastFiredAt = now;
    return {{QStringLiteral("version"), 1}, {QStringLiteral("reminders"), QJsonArray{r.toJson()}}};
}

void WebxProvider::useLocalReminders() {
    if (m_usingLocal)
        return;
    QFile f(m_localFile);
    QJsonObject root;
    if (f.open(QIODevice::ReadOnly)) {
        root = QJsonDocument::fromJson(f.readAll()).object();
    } else {
        root = defaultLocalReminders();
        QDir().mkpath(QFileInfo(m_localFile).absolutePath());
        QSaveFile out(m_localFile);
        if (out.open(QIODevice::WriteOnly)) {
            out.write(QJsonDocument(root).toJson());
            out.commit();
        }
    }
    m_usingLocal = true;
    m_engine.setReminders(remindersFromJson(root.value(QLatin1String("reminders")).toArray(), QStringLiteral("local")));
    emit cardsChanged();
}

void WebxProvider::persistLocal(const Reminder &fired) {
    if (fired.source != QLatin1String("local"))
        return;
    QJsonArray items;
    for (const auto &r : m_engine.scheduler().reminders())
        items.append(r.toJson());
    QSaveFile out(m_localFile);
    if (!out.open(QIODevice::WriteOnly))
        return;
    out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    out.write(QJsonDocument(QJsonObject{{QStringLiteral("version"), 1}, {QStringLiteral("reminders"), items}}).toJson());
    out.commit();
}

Card WebxProvider::servicesCard() const {
    Card c;
    c.id = QStringLiteral("webx/services");
    c.provider = id();
    c.kind = QStringLiteral("stat");
    c.title = QStringLiteral("HX-webx");
    c.icon = icon::webx;
    c.openApp = QStringLiteral("xdg-open ") + m_url;
    c.updatedAt = m_updatedAt;
    const WebxSummary s = *m_summary;
    c.value = QStringLiteral("%1/%2 在线").arg(s.online).arg(s.total);
    QStringList parts;
    if (!m_reachable)
        parts << QStringLiteral("未连接");
    if (s.unread > 0)
        parts << QStringLiteral("未读 %1").arg(s.unread);
    if (s.attention > 0)
        parts << QStringLiteral("异常 %1").arg(s.attention);
    const qint64 next = m_engine.scheduler().nextWake();
    if (next > 0)
        parts << QStringLiteral("下次提醒 %1").arg(QDateTime::fromMSecsSinceEpoch(next).toString(QStringLiteral("HH:mm")));
    c.subtitle = parts.join(QStringLiteral(" · "));
    c.active = m_reachable;
    c.urgency = !m_reachable ? 0 : (s.failed > 0 || s.circuitOpen > 0) ? 2 : (s.unread > 0 || s.attention > 0) ? 1 : 0;
    return c;
}

QList<Card> WebxProvider::cards() const {
    QList<Card> out = m_engine.cards();
    if (m_summary)
        out.prepend(servicesCard());
    return out;
}

void WebxProvider::activate(const QString &cardId, const QString &actionId) { m_engine.activate(cardId, actionId); }

} // namespace island
