// HX-webx REST client
#include "webx_client.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>

#include "../core/http.h"

namespace island {

std::optional<WebxSummary> parseWebxSnapshot(const QByteArray &body) {
    const auto root = QJsonDocument::fromJson(body).object();
    if (!root.value(QLatin1String("ok")).toBool())
        return std::nullopt;
    const auto data = root.value(QLatin1String("data")).toObject();
    const auto services = data.value(QLatin1String("services")).toArray();
    WebxSummary s;
    s.total = int(services.size());
    for (const auto &v : services)
        if (v.toObject().value(QLatin1String("online")).toBool())
            ++s.online;
    const auto att = data.value(QLatin1String("attention")).toObject();
    s.attention = att.value(QLatin1String("total")).toInt();
    s.failed = att.value(QLatin1String("failed")).toInt();
    s.circuitOpen = att.value(QLatin1String("circuitOpen")).toInt();
    s.unread = data.value(QLatin1String("notifications")).toObject().value(QLatin1String("unread")).toInt();
    return s;
}

std::optional<QJsonArray> parseWebxReminders(const QByteArray &body) {
    const auto root = QJsonDocument::fromJson(body).object();
    if (!root.value(QLatin1String("ok")).toBool())
        return std::nullopt;
    const auto items = root.value(QLatin1String("data")).toObject().value(QLatin1String("items"));
    if (!items.isArray())
        return std::nullopt;
    return items.toArray();
}

WebxClient::WebxClient(QNetworkAccessManager *nam, QUrl base, QString tokenFile, QObject *parent)
    : QObject(parent), m_nam(nam), m_base(std::move(base)), m_tokenFile(std::move(tokenFile)) {}

QNetworkRequest WebxClient::request(const QString &path) const {
    QUrl url = m_base;
    url.setPath(path);
    return localRequest(url, readTokenFile(m_tokenFile));
}

void WebxClient::fetchSnapshot() {
    if (m_snapshotBusy)
        return;
    m_snapshotBusy = true;
    QNetworkRequest req = request(QStringLiteral("/api/snapshot"));
    if (!m_etag.isEmpty() && m_last)
        req.setRawHeader("If-None-Match", m_etag);
    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply] { onSnapshot(reply); });
}

void WebxClient::onSnapshot(QNetworkReply *reply) {
    reply->deleteLater();
    m_snapshotBusy = false;
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 304 && m_last) {
        emit snapshotReady(*m_last, false);
        return;
    }
    if (reply->error() != QNetworkReply::NoError || status != 200) {
        emit snapshotFailed(reply->errorString());
        return;
    }
    const auto parsed = parseWebxSnapshot(reply->readAll());
    if (!parsed) {
        emit snapshotFailed(QStringLiteral("bad snapshot"));
        return;
    }
    m_etag = reply->rawHeader("ETag");
    const bool changed = !m_last || !(*m_last == *parsed);
    m_last = parsed;
    emit snapshotReady(*parsed, changed);
}

void WebxClient::fetchReminders() {
    QNetworkReply *reply = m_nam->get(request(QStringLiteral("/api/reminders")));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        const auto items = reply->error() == QNetworkReply::NoError ? parseWebxReminders(reply->readAll())
                                                                     : std::nullopt;
        if (items)
            emit remindersReady(*items);
        else
            emit remindersFailed(reply->errorString());
    });
}

void WebxClient::silenceReminder(const QString &id) {
    QNetworkRequest req = request(QStringLiteral("/api/reminders/%1/silence").arg(id));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QByteArrayLiteral("application/json"));
    QNetworkReply *reply = m_nam->post(req, QByteArrayLiteral("{}"));
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
}

void WebxClient::reminderFired(const QString &id, qint64 at) {
    QNetworkRequest req = request(QStringLiteral("/api/reminders/%1/fired").arg(id));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QByteArrayLiteral("application/json"));
    QNetworkReply *reply = m_nam->post(req, QByteArrayLiteral("{\"at\":") + QByteArray::number(at) + '}');
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
}

} // namespace island
