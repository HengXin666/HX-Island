// notify provider: monitor events -> NoticeBook -> the inbox and 复制 cards; clicks go back to the app
#include "notify_provider.h"

#include <QBuffer>
#include <QClipboard>
#include <QDBusVariant>
#include <QImage>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QRegularExpression>
#include <QTimer>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QGuiApplication>
#include <QJsonArray>
#include <QMimeData>
#include <QStandardPaths>

#include "../core/activation.h"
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

// the picture a notification carries (image-data pixels, else image-path) as something an Image shows; empty = none
QString imageRef(const QVariantMap &hints) {
    const QVariantMap raw = hints.value(QStringLiteral("image-data")).toMap();
    if (!raw.isEmpty()) {
        const int w = raw.value(QStringLiteral("width")).toInt(), h = raw.value(QStringLiteral("height")).toInt();
        const int stride = raw.value(QStringLiteral("rowstride")).toInt();
        const int channels = raw.value(QStringLiteral("channels")).toInt();
        const QByteArray data = raw.value(QStringLiteral("data")).toByteArray();
        if (w > 0 && h > 0 && w <= 4096 && h <= 4096 && raw.value(QStringLiteral("bits")).toInt() == 8 &&
            (channels == 3 || channels == 4) && stride >= w * channels && qint64(stride) * (h - 1) + qint64(w) * channels <= data.size()) {
            const QImage img(reinterpret_cast<const uchar *>(data.constData()), w, h, stride,
                             channels == 4 ? QImage::Format_RGBA8888 : QImage::Format_RGB888);
            const QImage small = std::max(w, h) > 256 ? img.scaled(256, 256, Qt::KeepAspectRatio, Qt::SmoothTransformation) : img.copy();
            QByteArray png;
            QBuffer buf(&png);
            buf.open(QIODevice::WriteOnly);
            if (small.save(&buf, "PNG"))
                return QStringLiteral("data:image/png;base64,") + QString::fromLatin1(png.toBase64());
        }
    }
    QString path = hints.value(QStringLiteral("image-path")).toString();
    if (path.isEmpty())
        path = hints.value(QStringLiteral("image_path")).toString();
    return iconRef(path);
}

} // namespace

// the command that opens an app by its desktop entry, empty when there is none
QString desktopLaunchCommand(const QString &entry) {
    // any sender sets desktop-entry: a desktop file id only, never a path out of the applications dirs or a quote
    // that would split the command (#117)
    static const QRegularExpression id(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9._+@-]*$"));
    if (entry.isEmpty() || !id.match(entry).hasMatch() || entry.contains(QLatin1String("..")))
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

NotifySettings NotifySettings::from(const Config &cfg) {
    NotifySettings s;
    s.showBody = cfg.boolean(QStringLiteral("notify"), QStringLiteral("show_body"), false);
    s.otpHideMs = qBound(5, cfg.integer(QStringLiteral("notify"), QStringLiteral("otp_hide_s"), 60), 3600) * 1000;
    s.otp = cfg.boolean(QStringLiteral("notify"), QStringLiteral("otp"), true);
    for (const QJsonValue &v : cfg.section(QStringLiteral("notify")).value(QLatin1String("ignore")).toArray())
        s.ignore.append(v.toString().toLower());
    const QJsonValue banner = cfg.section(QStringLiteral("notify")).value(QLatin1String("banner"));
    s.bannerAuto = !banner.isBool();
    s.banner = banner.isBool() ? banner.toBool() : true;
    // 横幅停留时长 (settings 消息提醒: 4.5 / 8 / 12 秒)
    s.bannerMs = int(qBound(2.0, cfg.section(QStringLiteral("notify")).value(QLatin1String("banner_s")).toDouble(4.5), 120.0) * 1000);
    s.takeover = cfg.boolean(QStringLiteral("notify"), QStringLiteral("takeover"), false);
    s.dnd = cfg.boolean(QStringLiteral("notify"), QStringLiteral("dnd"), false);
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
    if (!m_bus.isConnected())
        return;
    if (m_settings.takeover) {
        // 接管系统通知: the island answers Notify itself, but only when nobody (Plasma) owns the name
        m_server = std::make_unique<NotifyServer>(m_bus);
        m_server->onCalled = [this](const NotifyCall &call, quint32 id) {
            if (auto p = prepare(call))
                commit(*p, id);
        };
        m_server->onWithdrawn = [this](quint32 id) {
            bool changed = m_book.closed(id, 3);
            if (m_banner && m_banner->notice.id == id) {
                hideBanner(0);
                changed = true;
            }
            if (changed)
                emit cardsChanged();
        };
    }
    if (m_address.isEmpty() && !m_server)
        return;
    // the server's owner, then a monitor matching its replies; again whenever plasmashell (or another server) takes over
    auto *watcher = new QDBusServiceWatcher(QString::fromLatin1(kServer), m_bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString &, const QString &, const QString &owner) { watchServer(owner); });
    askOwner();
}

void NotifyProvider::askOwner() {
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
    const quint64 gen = ++m_watchGen; // a newer owner change wins over an answer still on its way
    if (owner.isEmpty() && m_server && !m_server->registered()) {
        // the name is free: ask for it (asynchronously); the owner-change signal follows a success, but do not wait
        m_server->tryRegister([this, gen](bool ok) {
            if (gen != m_watchGen)
                return;
            if (ok) {
                m_monitor.reset();
                emit monitoringChanged();
            } else {
                startMonitor(QString()); // someone was faster: mirror whoever it is
            }
        });
        return;
    }
    if (m_server && m_server->registered() && (owner.isEmpty() || owner == m_bus.baseService())) {
        m_monitor.reset(); // our own traffic: the server hands every call over directly
        emit monitoringChanged();
        return;
    }
    startMonitor(owner);
}

void NotifyProvider::startMonitor(const QString &owner) {
    if (m_address.isEmpty())
        return;
    watchInhibited();
    // connecting happens off the GUI thread (#117 row 9): monitoring() turns true on ready()
    m_monitor = std::make_unique<NotifyMonitor>(m_address, owner);
    connect(m_monitor.get(), &NotifyMonitor::ready, this, &NotifyProvider::monitoringChanged);
    connect(m_monitor.get(), &NotifyMonitor::failed, this, [this, failed = m_monitor.get()](const QString &error) {
        qWarning("[notify] cannot monitor notifications: %s", qPrintable(error));
        QTimer::singleShot(0, this, [this, failed] {
            if (m_monitor.get() != failed)
                return;
            m_monitor.reset();
            emit monitoringChanged();
        });
    });
    // the monitor's connection dropped (#117): say so, then look for the server again a moment later
    connect(m_monitor.get(), &NotifyMonitor::lost, this, [this, lost = m_monitor.get()] {
        QTimer::singleShot(0, this, [this, lost] {
            if (m_monitor.get() != lost)
                return;
            m_monitor.reset();
            emit monitoringChanged();
            QTimer::singleShot(2000, this, [this] {
                if (!m_monitor)
                    askOwner();
            });
        });
    });
    connect(m_monitor.get(), &NotifyMonitor::notifyCalled, this, &NotifyProvider::onCall);
    connect(m_monitor.get(), &NotifyMonitor::notifyReplied, this, &NotifyProvider::onReplied);
    connect(m_monitor.get(), &NotifyMonitor::closed, this, [this](quint32 id, quint32 reason) {
        bool changed = m_book.closed(id, reason);
        // dismissed in Plasma or withdrawn by the app; Plasma's own popup timing out (1) does not end the banner
        if (reason >= 2 && m_banner && m_banner->notice.id == id) {
            hideBanner(0);
            changed = true;
        }
        if (changed)
            emit cardsChanged();
    });
    connect(m_monitor.get(), &NotifyMonitor::invoked, this, [this](quint32 id, const QString &) {
        bool changed = m_book.invoked(id);
        if (m_banner && m_banner->notice.id == id) {
            hideBanner(0);
            changed = true;
        }
        if (changed)
            emit cardsChanged();
    });
    emit monitoringChanged(); // the old one (if any) is gone; ready() follows once this one is up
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

std::optional<NotifyProvider::Pending> NotifyProvider::prepare(const NotifyCall &call) {
    Pending p;
    // an OSD-like message (volume, a finished copy): a banner at most, not something to read later
    p.transient = call.hints.value(QStringLiteral("transient")).toBool();
    p.replaces = call.replacesId;
    // a code is masked everywhere the notification is shown (banner, list), as 岛仔 does; 验证码高亮 off only means
    // no 复制 card (the code is then an ordinary, masked notification)
    const auto found = findOtp(call.summary, call.body);
    if (m_settings.otp)
        p.otp = found;
    const QString code = found ? found->code : QString();
    p.notice.summary = maskIn(plainText(call.summary), code);
    p.notice.body = maskIn(plainText(call.body), code);
    p.notice.rich = safeRichText(call.body, code);
    for (qsizetype i = 0; i + 1 < call.actions.size(); i += 2) {
        if (call.actions[i] == QLatin1String("default"))
            p.notice.hasDefault = true;
        else if (!call.actions[i].isEmpty())
            p.banner.actions.append({call.actions[i], call.actions[i + 1].isEmpty() ? call.actions[i] : call.actions[i + 1]});
    }
    p.notice.at = nowMs();
    resolveApp(p.notice, call);
    if (m_settings.ignore.contains(p.notice.app) || m_settings.ignore.contains(p.notice.appName.toLower()))
        return std::nullopt;
    // the island's own system notifications (reminders with 加系统通知) are already on the island
    p.own = !call.sender.isEmpty() && call.sender == m_bus.baseService();
    p.banner.rich = p.notice.rich;
    p.banner.image = imageRef(call.hints);
    p.banner.hasDefault = p.notice.hasDefault;
    p.banner.urgency = call.hints.contains(QStringLiteral("urgency")) ? qBound(0, call.hints.value(QStringLiteral("urgency")).toInt(), 2) : 1;
    p.banner.timeoutMs = bannerTimeout(call.timeout, p.banner.urgency, m_settings.bannerMs,
                                       p.notice.summary.size() + p.notice.body.size());
    return p;
}

void NotifyProvider::onCall(const NotifyCall &call) {
    auto prepared = prepare(call);
    if (!prepared)
        return;
    Pending p = *prepared;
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
    commit(p, id);
}

void NotifyProvider::commit(Pending p, quint32 id) {
    p.notice.id = id;
    if (!p.transient)
        m_book.add(p.notice, p.replaces);
    if (p.otp) {
        m_otp = otpCard(*p.otp, p.notice, false, m_settings.otpHideMs / 1000);
        m_otpHide.start(m_settings.otpHideMs);
    }
    p.banner.notice = p.notice;
    // Do Not Disturb (Plasma's or the island's own): only critical ones drop down; the history keeps every one.
    // A verification code has its own 复制 card
    if (m_settings.showsBanner(serving()) && !p.otp && !p.own && (p.banner.urgency >= 2 || !inhibited()))
        showBanner(p.banner, p.replaces);
    else if (serving() && p.banner.timeoutMs > 0)
        QTimer::singleShot(p.banner.timeoutMs, this, [this, id] { m_server->close(id, 1); });
    emit cardsChanged();
}

void NotifyProvider::showBanner(const Banner &b, quint32 replaces) {
    if (m_banner && (m_banner->notice.id == b.notice.id || (replaces && m_banner->notice.id == replaces))) {
        m_banner = b; // updated in place (a download's progress, a chat's newer line)
        return;
    }
    for (Banner &q : m_queue)
        if (q.notice.id == b.notice.id || (replaces && q.notice.id == replaces)) {
            q = b;
            return;
        }
    if (m_banner && m_banner->urgency >= 2 && b.urgency < 2) {
        m_queue.append(b); // a critical one stays in front until it is answered
        if (m_queue.size() > 20)
            m_queue.removeFirst();
        return;
    }
    if (m_banner && m_banner->urgency >= 2)
        m_queue.prepend(*m_banner); // two critical ones: the newer in front, the other right after
    else if (m_banner && serving() && m_banner->timeoutMs > 0)
        m_server->close(m_banner->notice.id, 1); // pushed out by a newer one: it is in the history
    m_banner = b;
}

void NotifyProvider::hideBanner(quint32 reason) {
    if (!m_banner)
        return;
    if (reason && serving())
        m_server->close(m_banner->notice.id, reason);
    m_banner.reset();
    if (!m_queue.isEmpty()) {
        m_banner = m_queue.takeFirst();
        m_banner->notice.at = nowMs(); // its time counts from now
    }
}

void NotifyProvider::invokeAction(quint32 id, const QString &key, const QString &desktopEntry) {
    if (serving()) {
        // ActivationToken before ActionInvoked (#117 row 8): the app may raise its window under KWin's
        // focus-stealing prevention. The token comes from the island surface the user just clicked
        requestActivationToken(this, [this, id, key](const QString &token) {
            if (m_server)
                m_server->invoke(id, key, token);
        });
        return;
    }
    // mirror: the server (Plasma) owns the notification, so the action goes through it and it tells the app
    // (ActionInvoked); a server without org.kde.NotificationManager answers with an error and a click on the body
    // opens the app instead
    const QString launch = key == QLatin1String("default") ? desktopLaunchCommand(desktopEntry) : QString();
    QDBusMessage msg = QDBusMessage::createMethodCall(QString::fromLatin1(kServer), kPath,
                                                      QStringLiteral("org.kde.NotificationManager"), QStringLiteral("InvokeAction"));
    msg << id << key;
    auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(msg, 2000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, launch](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        if (call->isError() && !launch.isEmpty())
            launchWithToken(launch);
    });
}

void NotifyProvider::launchWithToken(const QString &command) {
    // Plasma's InvokeAction (org.kde.NotificationManager) takes no token, so in mirror mode only an app the island
    // starts itself can get one: as XDG_ACTIVATION_TOKEN (#117 row 8)
    if (command.isEmpty())
        return;
    requestActivationToken(this, [command](const QString &token) { launchDetached(command, token); });
}

void NotifyProvider::watchInhibited() {
    if (m_watchingInhibited)
        return;
    // Do Not Disturb: the spec's Inhibited property (Plasma has it); reading it and its change signal changes nothing
    m_watchingInhibited = m_bus.connect(QString::fromLatin1(kServer), kPath, QStringLiteral("org.freedesktop.DBus.Properties"),
                                        QStringLiteral("PropertiesChanged"), this,
                                        SLOT(onServerProps(QString, QVariantMap, QStringList)));
    QDBusMessage get = QDBusMessage::createMethodCall(QString::fromLatin1(kServer), kPath, QStringLiteral("org.freedesktop.DBus.Properties"),
                                                      QStringLiteral("Get"));
    get << QString::fromLatin1(kServer) << QStringLiteral("Inhibited");
    auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(get, 2000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusPendingReply<QDBusVariant> reply = *call;
        if (reply.isValid())
            m_inhibited = reply.value().variant().toBool();
    });
}

void NotifyProvider::onServerProps(const QString &iface, const QVariantMap &changed, const QStringList &) {
    if (iface == QString::fromLatin1(kServer) && changed.contains(QStringLiteral("Inhibited")))
        m_inhibited = changed.value(QStringLiteral("Inhibited")).toBool();
}

QList<Card> NotifyProvider::cards() const {
    QList<Card> out;
    if (m_banner)
        out.append(bannerCard(*m_banner, int(m_queue.size()), m_settings.showBody));
    if (m_otp)
        out.append(*m_otp);
    if (auto inbox = inboxCard(m_book, m_settings.showBody, 20)) // the 通知 page scrolls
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
    if (cardId == QLatin1String("notify/banner")) {
        if (!m_banner)
            return;
        const quint32 id = m_banner->notice.id;
        if (actionId.startsWith(QLatin1String("expire"))) {
            // the page's countdown (paused while hovered) ran out: only for the banner it was counting
            if (actionId.size() > 7 && actionId.mid(7).toUInt() != id)
                return;
            hideBanner(1);
        } else if (actionId == QLatin1String("dismiss")) {
            m_book.closed(id, 2);
            hideBanner(2);
        } else if (actionId == QLatin1String("default") || actionId.startsWith(QLatin1String("act:"))) {
            const QString key = actionId == QLatin1String("default") ? actionId : actionId.mid(4);
            const bool known = key == QLatin1String("default") ? m_banner->hasDefault
                : std::any_of(m_banner->actions.cbegin(), m_banner->actions.cend(), [&](const auto &a) { return a.first == key; });
            if (!known)
                return;
            invokeAction(id, key, m_banner->notice.desktopEntry);
            m_book.invoked(id);
            hideBanner(0); // the server closes it (2) after telling the app
        } else {
            return;
        }
        emit cardsChanged();
        return;
    }
    if (cardId != QLatin1String("notify/inbox"))
        return;
    if (actionId == QLatin1String("clear")) {
        QList<quint32> ids;
        for (const AppGroup &g : m_book.groups())
            ids += noticeIds(g);
        if (m_book.clearAll())
            emit cardsChanged();
        closeOnServer(ids, 2);
    } else if (actionId.startsWith(QLatin1String("open:"))) {
        openGroup(actionId.mid(5));
    } else if (actionId.startsWith(QLatin1String("dismiss:"))) {
        const quint32 id = actionId.mid(8).toUInt();
        if (m_book.closed(id, 2))
            emit cardsChanged();
        closeOnServer({id}, 2);
    }
}

QList<quint32> NotifyProvider::noticeIds(const AppGroup &g) {
    QList<quint32> ids;
    for (const Notice &n : g.notices)
        if (n.id)
            ids.append(n.id);
    return ids;
}

void NotifyProvider::closeOnServer(const QList<quint32> &ids, quint32 reason) {
    // takeover: the island is the server, so the app hears NotificationClosed (dismissed by the user = 2) and its
    // id leaves the open set; in mirror mode Plasma owns them
    if (!serving())
        return;
    for (quint32 id : ids)
        if (id)
            m_server->close(id, reason);
}

void NotifyProvider::openApp(const QString &cardId) {
    if (cardId == QLatin1String("notify/inbox") && !m_book.isEmpty())
        openGroup(m_book.groups().first().app);
}

void NotifyProvider::openGroup(const QString &app) {
    const AppGroup *g = m_book.group(app);
    if (!g)
        return;
    const QString launch = desktopLaunchCommand(g->desktopEntry);
    QList<quint32> ids = noticeIds(*g);
    const auto last = std::find_if(g->notices.cbegin(), g->notices.cend(), [](const Notice &n) { return n.hasDefault && n.id; });
    if (last != g->notices.cend() && serving()) {
        // ActivationToken + ActionInvoked, then closed (2) unless resident
        requestActivationToken(this, [this, id = last->id](const QString &token) {
            if (m_server)
                m_server->invoke(id, QStringLiteral("default"), token);
        });
        ids.removeAll(last->id);
    } else if (last != g->notices.cend()) {
        // the newest notification's own click (the chat it is about), through Plasma's InvokeAction; servers that
        // lack it answer with an error and the app's desktop entry opens instead
        QDBusMessage msg = QDBusMessage::createMethodCall(QString::fromLatin1(kServer), kPath,
                                                          QStringLiteral("org.kde.NotificationManager"), QStringLiteral("InvokeAction"));
        msg << last->id << QStringLiteral("default");
        auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(msg, 2000), this);
        connect(w, &QDBusPendingCallWatcher::finished, this, [this, launch](QDBusPendingCallWatcher *call) {
            call->deleteLater();
            if (call->isError())
                launchWithToken(launch);
        });
    } else {
        launchWithToken(launch);
    }
    m_book.clear(app);
    emit cardsChanged();
    closeOnServer(ids, 2); // the rest of the group is read now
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
