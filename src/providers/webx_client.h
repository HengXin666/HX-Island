// HX-webx REST client: /api/snapshot with ETag, /api/reminders, reminder silence and fired write-back
#pragma once

#include <QJsonArray>
#include <QNetworkAccessManager>
#include <QObject>
#include <QUrl>
#include <optional>

namespace island {

struct WebxSummary {
    int online = 0;
    int total = 0;
    int unread = 0;
    int attention = 0;
    int failed = 0;
    int circuitOpen = 0;
    bool operator==(const WebxSummary &) const = default;
};

// Reads {ok, data: Snapshot} as served by HX-webx server/src/routes/snapshot.ts
std::optional<WebxSummary> parseWebxSnapshot(const QByteArray &body);
// Reads {ok, data: {items: [...]}} from GET /api/reminders
std::optional<QJsonArray> parseWebxReminders(const QByteArray &body);

class WebxClient : public QObject {
    Q_OBJECT
public:
    WebxClient(QNetworkAccessManager *nam, QUrl base, QString tokenFile, QObject *parent = nullptr);

    void fetchSnapshot();
    void fetchReminders();
    void silenceReminder(const QString &id);
    // POST /api/reminders/:id/fired {at}: webx sets lastFiredAt and counts the fire
    void reminderFired(const QString &id, qint64 at);
    QByteArray etag() const { return m_etag; }
    std::optional<WebxSummary> last() const { return m_last; }

signals:
    // changed is false when the server answered 304 and last() still holds
    void snapshotReady(const island::WebxSummary &summary, bool changed);
    void snapshotFailed(const QString &error);
    void remindersReady(const QJsonArray &items);
    void remindersFailed(const QString &error);

private:
    QNetworkRequest request(const QString &path) const;
    void onSnapshot(class QNetworkReply *reply);

    QNetworkAccessManager *m_nam;
    QUrl m_base;
    QString m_tokenFile;
    QByteArray m_etag;
    std::optional<WebxSummary> m_last;
    bool m_snapshotBusy = false;
};

} // namespace island
