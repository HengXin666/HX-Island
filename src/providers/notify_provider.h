// notify provider: every desktop notification, read-only (or as the server itself with 接管系统通知), as three
// cards. notify/banner: the newest notification in full (app, summary, whole body, picture, its actions) dropping
// down from the island until its time runs out; notify/inbox: unread per app (QQ, 微信,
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
#include "notify_server.h"

namespace island {

struct NotifySettings {
    bool showBody = false;    // providers.notify.show_body: the banner and the inbox show bodies, not only summaries
    int otpHideMs = 60'000;   // providers.notify.otp_hide_s (settings 邮箱 › 验证码隐藏, 10–600 s)
    bool otp = true;          // providers.notify.otp (邮箱 › 验证码高亮): a code in a notification gets the big 复制 card
    QStringList ignore;       // providers.notify.ignore: app keys or names never counted
    bool banner = true;       // providers.notify.banner: each notification drops down from the island
    int bannerMs = 6'000;     // providers.notify.banner_s: how long when the app leaves it to the server
    bool takeover = false;    // providers.notify.takeover (接管系统通知): own the server name when it is free
    bool dnd = false;         // providers.notify.dnd: only critical ones drop down
    // providers.notify.banner "auto" (the default): banners only while the island is the notification server
    // (takeover on and the name was free). Mirroring Plasma, which pops every notification itself, a banner would
    // show each one twice; those go to the 消息 page only. true / false in config force it on / off.
    bool bannerAuto = false;
    bool showsBanner(bool serving) const { return bannerAuto ? serving : banner; }
    static NotifySettings from(const Config &cfg);
};

// the command that opens an app by its desktop file id (the desktop-entry hint), empty when there is none or the id
// is not a plain desktop file id (a path, "..", quotes)
QString desktopLaunchCommand(const QString &entry);

class NotifyProvider : public Provider {
    Q_OBJECT
public:
    static constexpr const char *kServer = "org.freedesktop.Notifications";

    NotifyProvider(const Config &cfg, QObject *parent = nullptr);
    // bus: the normal connection (owner lookups, InvokeAction, Klipper); address: where the monitor connects
    NotifyProvider(QDBusConnection bus, QByteArray address, NotifySettings settings, QObject *parent = nullptr);

    QString id() const override { return QStringLiteral("notify"); }
    QList<Card> cards() const override;
    // inbox: "clear", "open:<app>", "dismiss:<id>"; otp: "copy", "dismiss"; banner: "act:<key>", "default",
    // "dismiss", "expire:<id>" (its time ran out on screen; hovering pauses it there)
    void activate(const QString &cardId, const QString &actionId) override;
    void openApp(const QString &cardId) override;
    bool monitoring() const { return m_monitor && m_monitor->isActive(); }
    // the island is the notification server (takeover on and the name was free)
    bool serving() const { return m_server && m_server->registered(); }
    // Do Not Disturb as the notification server reports it (Plasma's Inhibited property) or providers.notify.dnd
    bool inhibited() const { return m_inhibited || m_settings.dnd; }

signals:
    void monitoringChanged(); // a monitor was (re)made: the server's owner changed

private:
    static QList<quint32> noticeIds(const AppGroup &g);
    // takeover only: NotificationClosed(id, reason) to the apps, ids leave the server's open set
    void closeOnServer(const QList<quint32> &ids, quint32 reason);
    struct Pending {
        Notice notice;
        quint32 replaces = 0;
        std::optional<Otp> otp;
        Banner banner;
        bool transient = false;
        bool own = false; // sent by this process
    };
    void watchServer(const QString &owner);
    void startMonitor(const QString &owner);
    void askOwner(); // GetNameOwner, then watchServer
    void onCall(const NotifyCall &call);
    std::optional<Pending> prepare(const NotifyCall &call);
    void commit(Pending p, quint32 id);
    void showBanner(const Banner &b, quint32 replaces);
    // the banner leaves: reason 1 expired, 2 dismissed (told to the app when the island is the server), 0 silent
    void hideBanner(quint32 reason);
    void invokeAction(quint32 id, const QString &key, const QString &desktopEntry);
    void launchWithToken(const QString &command); // the desktop entry, with an xdg-activation token when there is one
    void watchInhibited();
private slots:
    void onServerProps(const QString &iface, const QVariantMap &changed, const QStringList &);
private:
    void onReplied(const QString &caller, quint32 serial, quint32 id);
    void openGroup(const QString &app);
    void copyOtp();
    void resolveApp(Notice &n, const NotifyCall &call);

    QDBusConnection m_bus;
    QByteArray m_address;
    NotifySettings m_settings;
    std::unique_ptr<NotifyMonitor> m_monitor;
    std::unique_ptr<NotifyServer> m_server;
    quint64 m_watchGen = 0;
    std::optional<Banner> m_banner;
    QList<Banner> m_queue; // waiting behind a critical banner
    bool m_inhibited = false;
    bool m_watchingInhibited = false;
    QHash<QString, Pending> m_pending; // "<caller> <serial>"
    QHash<QString, qint64> m_senderPid;
    NoticeBook m_book;
    std::optional<Card> m_otp;
    QTimer m_otpHide;
};

} // namespace island
