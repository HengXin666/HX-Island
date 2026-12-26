// webx provider: HX-webx services/unread card plus the island's own reminder scheduling
#pragma once

#include <QTimer>
#include <optional>

#include "../core/config.h"
#include "../core/provider.h"
#include "reminder_engine.h"
#include "webx_client.h"

namespace island {

class WebxProvider : public Provider {
    Q_OBJECT
public:
    WebxProvider(const Config &cfg, QObject *parent = nullptr);

    QString id() const override { return QStringLiteral("webx"); }
    QList<Card> cards() const override;
    void activate(const QString &cardId, const QString &actionId) override;
    void setExpanded(bool expanded) override;

    // The drink-water reminder as it stands in the owner's webx data, disabled like there
    static QJsonObject defaultLocalReminders();
    ReminderEngine *engine() { return &m_engine; }

private:
    void refresh();
    void onSnapshot(const WebxSummary &s, bool changed);
    void onSnapshotFailed();
    void useLocalReminders();
    void persistLocal(const Reminder &fired);
    Card servicesCard() const;

    WebxClient *m_client;
    ReminderEngine m_engine;
    QTimer m_poll;
    QString m_url;
    QString m_localFile;
    std::optional<WebxSummary> m_summary;
    bool m_reachable = false;
    bool m_usingLocal = false;
    bool m_haveWebxReminders = false;
    qint64 m_updatedAt = 0;
};

} // namespace island
