// pxy provider: hx-pxyd state over its client SSE stream, traffic only while the island is expanded
#pragma once

#include <QNetworkAccessManager>
#include <QPointer>
#include <QTimer>
#include <optional>

#include "../core/config.h"
#include "../core/provider.h"
#include "../core/sse_parser.h"
#include "pxy_parse.h"

class QNetworkReply;

namespace island {

class PxyProvider : public Provider {
    Q_OBJECT
public:
    PxyProvider(const Config &cfg, QObject *parent = nullptr);

    QString id() const override { return QStringLiteral("pxy"); }
    QList<Card> cards() const override;
    void activate(const QString &cardId, const QString &actionId) override;
    void setExpanded(bool expanded) override;

    // Feeds raw stream bytes as if they came from hx-pxyd; returns how many events were handled
    int ingest(const QByteArray &chunk);
    // the stream to hx-pxyd ended: no card until it is back (also what tests call)
    void disconnected();

private:
    void discover(int index);
    void openStream();
    void closeStream();
    void onStreamDone();
    void scheduleReconnect();
    void handleEvent(const SseEvent &e);
    void fetchGroups();
    void send(const QByteArray &verb, const QString &path, const QJsonObject &body);
    QString fallbackTokenFile(int port) const;

    QNetworkAccessManager *m_nam;
    QList<int> m_ports;
    QString m_app;
    QString m_base;
    QString m_token;
    QPointer<QNetworkReply> m_stream;
    SseParser m_parser;
    QTimer m_retry;
    int m_backoffMs = 2000;
    bool m_expanded = false;
    bool m_connected = false;
    bool m_closing = false;
    std::optional<PxyStatus> m_status;
    PxyNode m_node;
    std::optional<PxyTraffic> m_traffic;
    QString m_busy;
    qint64 m_updatedAt = 0;
};

} // namespace island
