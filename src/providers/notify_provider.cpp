// notify provider: monitor events -> NoticeBook -> the inbox and 复制 cards; clicks go back to the app
#include "notify_provider.h"

#include <QClipboard>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QGuiApplication>
#include <QJsonArray>
#include <QMimeData>
#include <QStandardPaths>

#include "../core/app_lookup.h"

namespace island {

namespace {

const QString kPath = QStringLiteral("/org/freedesktop/Notifications");

// a notification icon as CardIcon takes it: a file path or file: URL as a picture, a name as the app's theme icon
QString iconRef(const QString &icon) {
    if (icon.isEmpty())
        return {};
    if (icon.startsWith(QLatin1Char('/')))
        return QStringLiteral("file://") + icon;
    if (icon.startsWith(QLatin1String("file:")))
        return icon;
    if (icon.contains(QLatin1Char(':')))
        return {}; // http and other schemes: not drawn for a notification
    return QStringLiteral("app:") + icon;
}

QString pendingKey(const QString &caller, quint32 serial) { return caller + QLatin1Char(' ') + QString::number(serial); }

// the command that opens an app by its desktop entry, empty when there is none
QString launchCommand(const QString &entry) {
    if (entry.isEmpty())
        return {};
    const QString file = QStandardPaths::locate(QStandardPaths::ApplicationsLocation, entry + QStringLiteral(".desktop"));
    if (file.isEmpty())
        return {};
    if (!QStandardPaths::findExecutable(QStringLiteral("kioclient")).isEmpty())
        return QStringLiteral("kioclient exec \"%1\"").arg(file);
    if (!QStandardPaths::findExecutable(QStringLiteral("gio")).isEmpty())
        return QStringLiteral("gio launch \"%1\"").arg(file);
    return QStringLiteral("gtk-launch \"%1\"").arg(entry);
}

} // namespace

NotifySettings NotifySettings::from(const Config &cfg) {
    NotifySettings s;
    s.showBody = cfg.boolean(QStringLiteral("notify"), QStringLiteral("show_body"), false);
    s.otpHideMs = qBound(5, cfg.integer(QStringLiteral("notify"), QStringLiteral("otp_hide_s"), 60), 3600) * 1000;
    for (const QJsonValue &v : cfg.section(QStringLiteral("notify")).value(QLatin1String("ignore")).toArray())
        s.ignore.append(v.toString().toLower());
    return s;
}

NotifyProvider::NotifyProvider(const Config &cfg, QObject *parent)
    : NotifyProvider(QDBusConnection::sessionBus(), qgetenv("DBUS_SESSION_BUS_ADDRESS"), NotifySettings::from(cfg), parent) {}

NotifyProvider::NotifyProvider(QDBusConnection bus, QByteArray address, NotifySettings settings, QObject *parent)
    : Provider(parent), m_bus(std::move(bus)), m_address(std::move(address)), m_settings(std::move(settings)) {
    m_otpHide.setSingleShot(true);
    connect(&m_otpHide, &QTimer::timeout, this, [this] {
        m_otp.reset();
        emit cardsChanged();
    });
    if (!m_bus.isConnected() || m_address.isEmpty())
        return;
    // the server's owner, then a monitor matching its replies; again whenever plasmashell (or another server) takes over
    auto *watcher = new QDBusServiceWatcher(QString::fromLatin1(kServer), m_bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString &, const QString &, const QString &owner) { watchServer(owner); });
    auto *ask = new QDBusPendingCallWatcher(m_bus.interface()->asyncCall(QStringLiteral("GetNameOwner"), QString::fromLatin1(kServer)), this);
    connect(ask, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusPendingReply<QString> reply = *call;
        if (!m_monitor) // the watcher may have been first
            watchServer(reply.isValid() ? reply.value() : QString());
    });
}

void NotifyProvider::watchServer(const QString &owner) {
    m_pending.clear();
    m_monitor = std::make_unique<NotifyMonitor>(m_address, owner);
    if (!m_monitor->isActive()) {
        qWarning("[notify] cannot monitor notifications: %s", qPrintable(m_monitor->error()));
        m_monitor.reset();
        emit monitoringChanged();
        return;
    }
    connect(m_monitor.get(), &NotifyMonitor::notifyCalled, this, &NotifyProvider::onCall);
    connect(m_monitor.get(), &NotifyMonitor::notifyReplied, this, &NotifyProvider::onReplied);
    connect(m_monitor.get(), &NotifyMonitor::closed, this, [this](quint32 id, quint32 reason) {
        if (m_book.closed(id, reason))
            emit cardsChanged();
    });
    connect(m_monitor.get(), &NotifyMonitor::invoked, this, [this](quint32 id, const QString &) {
        if (m_book.invoked(id))
            emit cardsChanged();
    });
    emit monitoringChanged();
}

void NotifyProvider::resolveApp(Notice &n, const NotifyCall &call) {
    QString entry = call.hints.value(QStringLiteral("desktop-entry")).toString();
    // the spec's hint has no suffix; some apps add one, others are named like "org.telegram.desktop"
    if (entry.endsWith(QLatin1String(".desktop")) &&
        QStandardPaths::locate(QStandardPaths::ApplicationsLocation, entry + QStringLiteral(".desktop")).isEmpty() &&
        !QStandardPaths::locate(QStandardPaths::ApplicationsLocation, entry).isEmpty())
        entry.chop(8);
    const QString key = entry.isEmpty() ? call.appName : entry;
    const AppInfo info = appForProcess(m_senderPid.value(call.sender), key);
    n.app = (entry.isEmpty() ? (call.appName.isEmpty() ? info.program : call.appName) : entry).toLower();
    const QString shown = call.hints.value(QStringLiteral("x-kde-display-appname")).toString();
    n.appName = !shown.isEmpty() ? shown : !info.name.isEmpty() ? info.name : !call.appName.isEmpty() ? call.appName : n.app;
    n.icon = iconRef(!info.icon.isEmpty() ? info.icon : call.appIcon);
    n.desktopEntry = entry.isEmpty() ? key : entry;
}

void NotifyProvider::onCall(const NotifyCall &call) {
    if (call.hints.value(QStringLiteral("transient")).toBool())
        return; // an OSD-like message (volume, a finished copy), not something to read later
    Pending p;
    p.replaces = call.replacesId;
    p.otp = findOtp(call.summary, call.body);
    const QString code = p.otp ? p.otp->code : QString();
    p.notice.summary = maskIn(plainText(call.summary), code);
    p.notice.body = maskIn(plainText(call.body), code);
    for (qsizetype i = 0; i + 1 < call.actions.size(); i += 2)
        p.notice.hasDefault = p.notice.hasDefault || call.actions[i] == QLatin1String("default");
    p.notice.at = nowMs();
    resolveApp(p.notice, call);
    if (m_settings.ignore.contains(p.notice.app) || m_settings.ignore.contains(p.notice.appName.toLower()))
        return;
    if (m_pending.size() > 64)
        m_pending.clear(); // replies that never came (the server refused them)
    const QString key = pendingKey(call.sender, call.serial);
    m_pending.insert(key, p);
    if (m_senderPid.contains(call.sender) || !call.hints.value(QStringLiteral("desktop-entry")).toString().isEmpty())
        return;
    // no desktop entry: name the app by its process, as Plasma does, before the server's reply comes back
    auto *w = new QDBusPendingCallWatcher(
        m_bus.interface()->asyncCall(QStringLiteral("GetConnectionUnixProcessID"), call.sender), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, key, call](QDBusPendingCallWatcher *watch) {
        watch->deleteLater();
        const QDBusPendingReply<uint> reply = *watch;
        if (!reply.isValid())
            return;
        if (m_senderPid.size() > 256)
            m_senderPid.clear();
        m_senderPid.insert(call.sender, reply.value());
        const auto it = m_pending.find(key);
        if (it != m_pending.end())
            resolveApp(it->notice, call);
    });
}

void NotifyProvider::onReplied(const QString &caller, quint32 serial, quint32 id) {
    const auto it = m_pending.find(pendingKey(caller, serial));
    if (it == m_pending.end())
        return;
    Pending p = it.value();
    m_pending.erase(it);
    p.notice.id = id;
    m_book.add(p.notice, p.replaces);
    if (p.otp) {
        m_otp = otpCard(*p.otp, p.notice, false, m_settings.otpHideMs / 1000);
        m_otpHide.start(m_settings.otpHideMs);
    }
    emit cardsChanged();
}

QList<Card> NotifyProvider::cards() const {
    QList<Card> out;
    if (m_otp)
        out.append(*m_otp);
    if (auto inbox = inboxCard(m_book, m_settings.showBody))
        out.append(*inbox);
    return out;
}

void NotifyProvider::activate(const QString &cardId, const QString &actionId) {
    if (cardId == QLatin1String("notify/otp") && m_otp) {
        if (actionId == QLatin1String("copy")) {
            copyOtp();
        } else if (actionId == QLatin1String("dismiss")) {
            m_otp.reset();
            m_otpHide.stop();
            emit cardsChanged();
        }
        return;
    }
    if (cardId != QLatin1String("notify/inbox"))
        return;
    if (actionId == QLatin1String("clear")) {
        if (m_book.clearAll())
            emit cardsChanged();
    } else if (actionId.startsWith(QLatin1String("open:"))) {
        openGroup(actionId.mid(5));
    }
}

void NotifyProvider::openApp(const QString &cardId) {
    if (cardId == QLatin1String("notify/inbox") && !m_book.isEmpty())
        openGroup(m_book.groups().first().app);
}

void NotifyProvider::openGroup(const QString &app) {
    const AppGroup *g = m_book.group(app);
    if (!g)
        return;
    const QString launch = launchCommand(g->desktopEntry);
    const auto last = std::find_if(g->notices.cbegin(), g->notices.cend(), [](const Notice &n) { return n.hasDefault && n.id; });
    if (last != g->notices.cend()) {
        // the newest notification's own click (the chat it is about), through Plasma's InvokeAction; servers that
        // lack it answer with an error and the app's desktop entry opens instead
        QDBusMessage msg = QDBusMessage::createMethodCall(QString::fromLatin1(kServer), kPath,
                                                          QStringLiteral("org.kde.NotificationManager"), QStringLiteral("InvokeAction"));
        msg << last->id << QStringLiteral("default");
        auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(msg, 2000), this);
        connect(w, &QDBusPendingCallWatcher::finished, this, [launch](QDBusPendingCallWatcher *call) {
            call->deleteLater();
            if (call->isError())
                launchDetached(launch);
        });
    } else {
        launchDetached(launch);
    }
    m_book.clear(app);
    emit cardsChanged();
}

void NotifyProvider::copyOtp() {
    const QString code = m_otp->value;
    if (qobject_cast<QGuiApplication *>(QCoreApplication::instance())) {
        // the click on the island just happened, so the Wayland seat lets this surface set the selection; the hint
        // keeps the code out of Klipper's history
        auto *mime = new QMimeData;
        mime->setText(code);
        mime->setData(QStringLiteral("x-kde-passwordManagerHint"), QByteArrayLiteral("secret"));
        QGuiApplication::clipboard()->setMimeData(mime);
    } else {
        m_bus.asyncCall(QDBusMessage::createMethodCall(QStringLiteral("org.kde.klipper"), QStringLiteral("/klipper"),
                                                       QStringLiteral("org.kde.klipper.klipper"),
                                                       QStringLiteral("setClipboardContents"))
                        << code);
    }
    Notice from;
    from.appName = m_otp->title;
    from.summary = m_otp->subtitle;
    from.icon = m_otp->icon;
    from.app = m_otp->app;
    from.at = m_otp->updatedAt;
    m_otp = otpCard({code}, from, true, m_settings.otpHideMs / 1000);
    emit cardsChanged();
}

} // namespace island
