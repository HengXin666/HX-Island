// CalDAV client: throttle, auth from file, REPORT or GET, multistatus unwrapped
#include "caldav_client.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimeZone>

#include "../core/card.h"
#include "ics_parse.h"

namespace island {

namespace {

QString utc(const QDateTime &t) { return t.toUTC().toString(QStringLiteral("yyyyMMdd'T'HHmmss'Z'")); }

} // namespace

CaldavClient::CaldavClient(QUrl url, QString credentialsFile, int minGapMs, QObject *parent)
    : QObject(parent), m_url(std::move(url)), m_credentials(std::move(credentialsFile)), m_minGapMs(minGapMs),
      m_clock(&nowMs) {}

QByteArray CaldavClient::reportBody(const QDateTime &from, const QDateTime &to) {
    return QStringLiteral(R"(<?xml version="1.0" encoding="utf-8"?>
<c:calendar-query xmlns:d="DAV:" xmlns:c="urn:ietf:params:xml:ns:caldav">
  <d:prop><d:getetag/><c:calendar-data/></d:prop>
  <c:filter><c:comp-filter name="VCALENDAR"><c:comp-filter name="VEVENT">
    <c:time-range start="%1" end="%2"/>
  </c:comp-filter></c:comp-filter></c:filter>
</c:calendar-query>
)")
        .arg(utc(from), utc(to))
        .toUtf8();
}

QByteArray CaldavClient::authHeader(const QString &credentialsFile) {
    QFile f(credentialsFile);
    if (credentialsFile.isEmpty() || !f.open(QIODevice::ReadOnly))
        return {};
    const QByteArray raw = f.readAll().trimmed();
    QByteArray pair;
    const auto doc = QJsonDocument::fromJson(raw);
    if (doc.isObject())
        pair = (doc.object().value(QLatin1String("user")).toString() + u':' + doc.object().value(QLatin1String("password")).toString()).toUtf8();
    else
        pair = raw.split('\n').value(0).trimmed();
    if (!pair.contains(':'))
        return {};
    return "Basic " + pair.toBase64();
}

bool CaldavClient::fetchIfStale() {
    const qint64 now = m_clock();
    if (m_busy || !m_url.isValid() || (m_lastStart >= 0 && now - m_lastStart < m_minGapMs))
        return false;
    m_lastStart = now;
    m_busy = true;
    QNetworkRequest req(m_url);
    req.setTransferTimeout(15000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    if (const QByteArray auth = authHeader(m_credentials); !auth.isEmpty())
        req.setRawHeader("Authorization", auth);
    QNetworkReply *reply = nullptr;
    // a plain subscription (…/basic.ics, webcal exports) is one GET; a CalDAV collection takes a REPORT
    if (m_url.path().endsWith(QLatin1String(".ics"))) {
        reply = m_nam.get(req);
    } else {
        const QDate today = QDateTime::fromMSecsSinceEpoch(now).date();
        req.setRawHeader("Depth", "1");
        req.setHeader(QNetworkRequest::ContentTypeHeader, QByteArrayLiteral("application/xml; charset=utf-8"));
        reply = m_nam.sendCustomRequest(req, "REPORT",
                                        reportBody(QDateTime(today.addDays(-1), QTime(0, 0)), QDateTime(today.addDays(8), QTime(0, 0))));
    }
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        m_busy = false;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError || (status != 200 && status != 207)) {
            emit failed(reply->error() != QNetworkReply::NoError ? reply->errorString() : QStringLiteral("HTTP %1").arg(status));
            return;
        }
        const QByteArray body = reply->readAll();
        emit ready(status == 207 ? ics::calendarDataFromMultistatus(body) : body);
    });
    return true;
}

} // namespace island
