// NotifyServer: the freedesktop notification server interface, taken only when the name is free
#include "notify_server.h"

#include <QDBusArgument>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusMetaType>

namespace island {

namespace {
const QString kName = QStringLiteral("org.freedesktop.Notifications");
const QString kPath = QStringLiteral("/org/freedesktop/Notifications");

QVariant unwrap(const QVariant &v) {
    if (v.canConvert<QDBusVariant>() && v.userType() == qMetaTypeId<QDBusVariant>())
        return v.value<QDBusVariant>().variant();
    return v;
}
} // namespace

QVariantMap normalizeHints(const QVariantMap &hints) {
    QVariantMap out;
    for (auto it = hints.cbegin(); it != hints.cend(); ++it) {
        const QVariant v = unwrap(it.value());
        const QString &key = it.key();
        const bool image = key == QLatin1String("image-data") || key == QLatin1String("image_data") || key == QLatin1String("icon_data");
        if (image) {
            if (v.userType() != qMetaTypeId<QDBusArgument>())
                continue;
            const QDBusArgument arg = v.value<QDBusArgument>();
            if (arg.currentSignature() != QLatin1String("(iiibiiay)"))
                continue;
            int w = 0, h = 0, stride = 0, bits = 0, channels = 0;
            bool alpha = false;
            QByteArray data;
            arg.beginStructure();
            arg >> w >> h >> stride >> alpha >> bits >> channels >> data;
            arg.endStructure();
            if (data.isEmpty() || data.size() > 8 * 1024 * 1024)
                continue;
            out.insert(QStringLiteral("image-data"),
                       QVariantMap{{QStringLiteral("width"), w},        {QStringLiteral("height"), h},
                                   {QStringLiteral("rowstride"), stride}, {QStringLiteral("alpha"), alpha},
                                   {QStringLiteral("bits"), bits},      {QStringLiteral("channels"), channels},
                                   {QStringLiteral("data"), data}});
            continue;
        }
        switch (v.metaType().id()) {
        case QMetaType::QString:
        case QMetaType::Bool:
            out.insert(key, v);
            break;
        case QMetaType::UChar:
            out.insert(key, int(v.toUInt()));
            break;
        case QMetaType::Int:
        case QMetaType::UInt:
        case QMetaType::LongLong:
        case QMetaType::ULongLong:
        case QMetaType::Short:
        case QMetaType::UShort:
            out.insert(key, v.toLongLong());
            break;
        default:
            if (v.userType() == qMetaTypeId<QDBusObjectPath>())
                out.insert(key, v.value<QDBusObjectPath>().path());
            break;
        }
    }
    return out;
}

NotifyServer::NotifyServer(QDBusConnection bus, QObject *parent) : QObject(parent), m_bus(std::move(bus)) {}

NotifyServer::~NotifyServer() { release(); }

bool NotifyServer::tryRegister() {
    if (m_registered)
        return true;
    if (!m_bus.isConnected() || !m_bus.interface())
        return false;
    if (m_bus.interface()->isServiceRegistered(kName).value())
        return false; // Plasma (or another server) has it: stay a mirror
    if (!m_bus.registerObject(kPath, this, QDBusConnection::ExportScriptableSlots | QDBusConnection::ExportScriptableSignals))
        return false;
    const auto reply = m_bus.interface()->registerService(kName, QDBusConnectionInterface::DontQueueService,
                                                          QDBusConnectionInterface::DontAllowReplacement);
    if (!reply.isValid() || reply.value() != QDBusConnectionInterface::ServiceRegistered) {
        m_bus.unregisterObject(kPath);
        return false;
    }
    m_registered = true;
    return true;
}

void NotifyServer::release() {
    if (!m_registered)
        return;
    m_bus.unregisterService(kName);
    m_bus.unregisterObject(kPath);
    m_registered = false;
}

QStringList NotifyServer::GetCapabilities() {
    return {QStringLiteral("body"),        QStringLiteral("body-markup"), QStringLiteral("body-hyperlinks"),
            QStringLiteral("actions"),     QStringLiteral("icon-static"), QStringLiteral("persistence"),
            QStringLiteral("x-kde-display-appname")};
}

QString NotifyServer::GetServerInformation(QString &vendor, QString &version, QString &specVersion) {
    vendor = QStringLiteral("HengXin666");
    version = QStringLiteral("1.0");
    specVersion = QStringLiteral("1.2");
    return QStringLiteral("HX-Island");
}

uint NotifyServer::Notify(const QString &appName, uint replacesId, const QString &appIcon, const QString &summary,
                          const QString &body, const QStringList &actions, const QVariantMap &hints, int timeout) {
    const quint32 id = replacesId && m_open.contains(replacesId) ? replacesId : ++m_next;
    if (m_next == 0)
        m_next = 1; // wrapped: 0 is never an id
    NotifyCall call;
    call.sender = calledFromDBus() ? message().service() : QString();
    call.serial = 0;
    call.appName = appName;
    call.replacesId = replacesId;
    call.appIcon = appIcon;
    call.summary = summary;
    call.body = body;
    call.actions = actions;
    call.hints = normalizeHints(hints);
    call.timeout = timeout;
    m_open.insert(id);
    // persistent notifications nobody closes (timeout 0, no banner) must not pile up: past kMaxOpen the oldest
    // (smallest id) expires (1)
    while (m_open.size() > kMaxOpen) {
        quint32 oldest = id;
        for (quint32 o : std::as_const(m_open))
            if (o < oldest)
                oldest = o;
        if (oldest == id)
            break;
        close(oldest, 1);
    }
    if (call.hints.value(QStringLiteral("resident")).toBool())
        m_resident.insert(id);
    else
        m_resident.remove(id);
    if (onCalled)
        onCalled(call, id);
    return id;
}

void NotifyServer::CloseNotification(uint id) {
    if (!m_open.contains(id))
        return;
    if (onWithdrawn)
        onWithdrawn(id);
    close(id, 3);
}

void NotifyServer::invoke(quint32 id, const QString &key) {
    if (!m_open.contains(id))
        return;
    emit ActionInvoked(id, key);
    if (!m_resident.contains(id))
        close(id, 2);
}

void NotifyServer::close(quint32 id, quint32 reason) {
    if (!m_open.remove(id))
        return;
    m_resident.remove(id);
    emit NotificationClosed(id, reason);
}

} // namespace island
