// notify provider: every desktop notification, read-only, as two cards. notify/inbox: unread per app (QQ, 微信,
// Telegram, Thunderbird ...), the pill shows the newest app's icon and the count; notify/otp: a verification code
// as a big 复制 card that hides itself after otp_hide_s. Wakes only on notification traffic (NotifyMonitor) and the
// code's one-shot hide timer; KDE's own notification server is never replaced or asked to change (docs/providers.md)
#pragma once

#include <QDBusConnection>
#include <QHash>
#include <QTimer>
#include <memory>
#include <optional>

#include "../core/config.h"
#include "../core/provider.h"
#include "notify_monitor.h"
#include "notify_parse.h"

namespace island {

struct NotifySettings {
    bool showBody = false;    // providers.notify.show_body: the inbox lists bodies, not only summaries
    int otpHideMs = 60'000;   // providers.notify.otp_hide_s (30 / 60 / 300)
    QStringList ignore;       // providers.notify.ignore: app keys or names never counted
    static NotifySettings from(const Config &cfg);
};

class NotifyProvider : public Provider {
    Q_OBJECT
public:
    static constexpr const char *kServer = "org.freedesktop.Notifications";

    NotifyProvider(const Config &cfg, QObject *parent = nullptr);
    // bus: the normal connection (owner lookups, InvokeAction, Klipper); address: where the monitor connects
    NotifyProvider(QDBusConnection bus, QByteArray address, NotifySettings settings, QObject *parent = nullptr);

    QString id() const override { return QStringLiteral("notify"); }
    QList<Card> cards() const override;
    // inbox: "clear", "open:<app>"; otp: "copy", "dismiss"
    void activate(const QString &cardId, const QString &actionId) override;
    void openApp(const QString &cardId) override;
    bool monitoring() const { return m_monitor && m_monitor->isActive(); }

signals:
    void monitoringChanged(); // a monitor was (re)made: the server's owner changed

private:
    struct Pending {
        Notice notice;
        quint32 replaces = 0;
        std::optional<Otp> otp;
    };
    void watchServer(const QString &owner);
    void onCall(const NotifyCall &call);
    void onReplied(const QString &caller, quint32 serial, quint32 id);
    void openGroup(const QString &app);
    void copyOtp();
    void resolveApp(Notice &n, const NotifyCall &call);

    QDBusConnection m_bus;
    QByteArray m_address;
    NotifySettings m_settings;
    std::unique_ptr<NotifyMonitor> m_monitor;
    QHash<QString, Pending> m_pending; // "<caller> <serial>"
    QHash<QString, qint64> m_senderPid;
    NoticeBook m_book;
    std::optional<Card> m_otp;
    QTimer m_otpHide;
};

} // namespace island
