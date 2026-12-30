// CalDAV, read only: one REPORT calendar-query (or a GET for a plain .ics subscription URL) for the days around
// today, with Basic auth from a credentials file. The agenda asks only while the island is open, and the client
// refuses to ask again within the minimum gap (15 min by default)
#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QUrl>
#include <functional>

namespace island {

class CaldavClient : public QObject {
    Q_OBJECT
public:
    using Clock = std::function<qint64()>;

    // credentialsFile: "user:password" on its first line, or {"user": ..., "password": ...}; missing = no auth
    CaldavClient(QUrl url, QString credentialsFile, int minGapMs, QObject *parent = nullptr);

    void setClock(Clock clock) { m_clock = std::move(clock); }
    // Starts a fetch unless one is running or the last one started less than minGapMs ago; returns whether it did
    bool fetchIfStale();
    bool busy() const { return m_busy; }

    // the REPORT body for [from, to) (tests read it)
    static QByteArray reportBody(const QDateTime &from, const QDateTime &to);
    // the Authorization header value from the file, empty when there is none
    static QByteArray authHeader(const QString &credentialsFile);

signals:
    void ready(const QByteArray &icsData); // the calendar data of every event (multistatus already unwrapped)
    void failed(const QString &error);

private:
    QNetworkAccessManager m_nam;
    QUrl m_url;
    QString m_credentials;
    int m_minGapMs;
    Clock m_clock;
    qint64 m_lastStart = -1;
    bool m_busy = false;
};

} // namespace island
