// pxy provider: discovery, token, SSE stream with backoff reconnect, toggle and fastest-node actions
#include "pxy_provider.h"
#include "../core/icons.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>

#include "../core/http.h"

namespace island {

namespace {

constexpr int kMaxBackoffMs = 5 * 60'000;
const QString kCardId = QStringLiteral("pxy/main");

} // namespace

PxyProvider::PxyProvider(const Config &cfg, QObject *parent) : Provider(parent), m_nam(makeLocalNam(this)) {
    for (const auto &v : cfg.section(id()).value(QLatin1String("ports")).toArray())
        m_ports.append(v.toInt());
    if (m_ports.isEmpty())
        m_ports = {19090, 19390};
    m_app = cfg.string(id(), QStringLiteral("app"), QStringLiteral("~/Apps/HX-Pxy.AppImage"));
    m_retry.setSingleShot(true);
    connect(&m_retry, &QTimer::timeout, this, [this] { discover(0); });
    QTimer::singleShot(0, this, [this] { discover(0); });
}

QString PxyProvider::fallbackTokenFile(int port) const {
    return port == 19090 ? QStringLiteral("~/.local/share/hx-pxy/client-token")
                         : QStringLiteral("~/.local/share/hx-pxy-client/client-token");
}

void PxyProvider::discover(int index) {
    if (index >= m_ports.size()) {
        scheduleReconnect();
        return;
    }
    const int port = m_ports.at(index);
    const QString base = QStringLiteral("http://127.0.0.1:%1").arg(port);
    QNetworkReply *reply = m_nam->get(localRequest(QUrl(base + QStringLiteral("/api/v1/system/info")), {}, 3000));
    connect(reply, &QNetworkReply::finished, this, [this, reply, index, port, base] {
        reply->deleteLater();
        const auto info = reply->error() == QNetworkReply::NoError ? parsePxyInfo(reply->readAll()) : std::nullopt;
        if (!info || !info->client) {
            discover(index + 1);
            return;
        }
        QString token = info->tokenFile.isEmpty() ? QString() : readTokenFile(info->tokenFile);
        if (token.isEmpty())
            token = readTokenFile(fallbackTokenFile(port));
        if (token.isEmpty()) {
            discover(index + 1);
            return;
        }
        m_base = base;
        m_token = token;
        openStream();
        fetchGroups();
    });
}

void PxyProvider::openStream() {
    closeStream();
    QString topics = QStringLiteral("state,groups");
    if (m_expanded)
        topics += QStringLiteral(",traffic");
    QNetworkRequest req = localRequest(QUrl(m_base + QStringLiteral("/api/v1/client/events?topics=") + topics), m_token, 0);
    req.setRawHeader("Accept", "text/event-stream");
    m_parser.reset();
    m_stream = m_nam->get(req);
    connect(m_stream, &QNetworkReply::readyRead, this, [this, reply = m_stream] {
        if (reply == m_stream)
            ingest(reply->readAll());
    });
    connect(m_stream, &QNetworkReply::finished, this, &PxyProvider::onStreamDone);
}

void PxyProvider::closeStream() {
    if (!m_stream)
        return;
    QNetworkReply *old = m_stream;
    m_stream = nullptr;
    m_closing = true;
    old->abort();
    old->deleteLater();
    m_closing = false;
}

void PxyProvider::onStreamDone() {
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (reply)
        reply->deleteLater();
    if (m_closing || reply != m_stream)
        return;
    m_stream = nullptr;
    disconnected();
    scheduleReconnect();
}

void PxyProvider::disconnected() {
    if (!m_connected)
        return;
    // hx-pxyd went away: the card leaves (HX 应用 lists running apps only, #117 row 17); the next state event
    // brings it back
    m_connected = false;
    m_traffic.reset();
    m_busy.clear();
    m_updatedAt = nowMs();
    emit cardsChanged();
}

void PxyProvider::scheduleReconnect() {
    // hx-pxyd is a systemd unit that is normally always up; this backoff is the only wake while it is down
    m_retry.start(m_backoffMs);
    m_backoffMs = qMin(m_backoffMs * 2, kMaxBackoffMs);
}

int PxyProvider::ingest(const QByteArray &chunk) {
    const auto events = m_parser.feed(chunk);
    for (const auto &e : events)
        handleEvent(e);
    return int(events.size());
}

void PxyProvider::handleEvent(const SseEvent &e) {
    if (e.event == QLatin1String("traffic")) {
        if (!m_expanded)
            return;
        m_traffic = parsePxyTraffic(e.data);
        emit cardsChanged();
        return;
    }
    if (e.event == QLatin1String("state")) {
        const auto s = parsePxyStatus(e.data);
        if (!s)
            return;
        m_backoffMs = 2000;
        const bool changed = !m_connected || !m_status || !(*m_status == *s);
        m_connected = true;
        m_status = s;
        if (changed) {
            m_updatedAt = nowMs();
            emit cardsChanged();
        }
    } else if (e.event == QLatin1String("groups")) {
        const auto n = parsePxyNode(e.data);
        if (n && !(*n == m_node)) {
            m_node = *n;
            emit cardsChanged();
        }
    }
}

void PxyProvider::fetchGroups() {
    QNetworkReply *reply = m_nam->get(localRequest(QUrl(m_base + QStringLiteral("/api/v1/client/groups")), m_token));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError)
            handleEvent({QStringLiteral("groups"), reply->readAll(), {}});
    });
}

void PxyProvider::setExpanded(bool expanded) {
    if (m_expanded == expanded)
        return;
    m_expanded = expanded;
    if (!expanded && m_traffic) {
        m_traffic.reset();
        emit cardsChanged();
    }
    if (m_connected)
        openStream();
}

void PxyProvider::send(const QByteArray &verb, const QString &path, const QJsonObject &body) {
    QNetworkRequest req = localRequest(QUrl(m_base + QStringLiteral("/api/v1/client") + path), m_token, 30000);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QByteArrayLiteral("application/json"));
    QNetworkReply *reply = m_nam->sendCustomRequest(req, verb, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        const QByteArray data = reply->readAll();
        m_busy.clear();
        const auto best = QJsonDocument::fromJson(data).object();
        if (best.contains(QLatin1String("group")) && best.contains(QLatin1String("now"))) {
            if (!best.value(QLatin1String("now")).toString().isEmpty()) {
                m_node.now = best.value(QLatin1String("now")).toString();
                m_node.delay = best.value(QLatin1String("delay")).toInt();
            }
        } else if (const auto s = parsePxyStatus(data)) {
            m_status = s;
        }
        m_updatedAt = nowMs();
        emit cardsChanged();
    });
}

void PxyProvider::activate(const QString &cardId, const QString &actionId) {
    if (cardId != kCardId || !m_connected || !m_status || !m_busy.isEmpty())
        return;
    if (actionId == QLatin1String("system-proxy")) {
        send("PUT", QStringLiteral("/system-proxy"), {{QStringLiteral("enabled"), !m_status->systemProxy}});
    } else if (actionId == QLatin1String("tun")) {
        send("PUT", QStringLiteral("/tun"), {{QStringLiteral("enabled"), !m_status->tun}});
    } else if (actionId == QLatin1String("fastest") && !m_node.group.isEmpty()) {
        m_busy = QStringLiteral("优选中…");
        send("POST", QStringLiteral("/groups/%1/best").arg(QString::fromUtf8(QUrl::toPercentEncoding(m_node.group))), {});
    } else {
        return;
    }
    emit cardsChanged();
}

QList<Card> PxyProvider::cards() const {
    if (!m_status || !m_connected)
        return {};
    const PxyStatus &s = *m_status;
    Card c;
    c.id = kCardId;
    c.provider = id();
    c.kind = QStringLiteral("toggle");
    c.title = QStringLiteral("HX-Pxy");
    c.icon = icon::pxy;
    c.openApp = m_app;
    c.app = QStringLiteral("hx-pxy");
    c.updatedAt = m_updatedAt;
    c.active = s.systemProxy || s.tun;
    if (!m_busy.isEmpty())
        c.subtitle = m_busy;
    else if (!m_node.now.isEmpty())
        c.subtitle = m_node.delay > 0 ? QStringLiteral("%1 · %2 ms").arg(m_node.now).arg(m_node.delay) : m_node.now;
    if (m_traffic)
        c.value = QStringLiteral("↑%1 ↓%2").arg(formatRate(m_traffic->up), formatRate(m_traffic->down));
    c.urgency = (s.systemProxy || s.tun) && !s.dataplaneRunning ? 2 : 0;
    c.actions.append({QStringLiteral("system-proxy"), s.systemProxy ? QStringLiteral("关闭系统代理") : QStringLiteral("开启系统代理"),
                      QStringLiteral("globe"), s.systemProxy ? QStringLiteral("primary") : QStringLiteral("plain")});
    if (s.tunAvailable || s.tun)
        c.actions.append({QStringLiteral("tun"), s.tun ? QStringLiteral("关闭 TUN") : QStringLiteral("开启 TUN"),
                          QStringLiteral("shield"), s.tun ? QStringLiteral("primary") : QStringLiteral("plain")});
    if (!m_node.group.isEmpty())
        c.actions.append({QStringLiteral("fastest"), QStringLiteral("优选节点"), QStringLiteral("zap"), QStringLiteral("plain")});
    return {c};
}

} // namespace island
