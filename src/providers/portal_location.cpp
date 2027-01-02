// the Location portal, one fix per request (portal_location.h)
#include "portal_location.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QRandomGenerator>
#include <utility>

namespace island {

namespace {
const QString kService = QStringLiteral("org.freedesktop.portal.Desktop");
const QString kPath = QStringLiteral("/org/freedesktop/portal/desktop");
const QString kLocation = QStringLiteral("org.freedesktop.portal.Location");
const QString kRequest = QStringLiteral("org.freedesktop.portal.Request");

QString token() { return QStringLiteral("hxisland%1").arg(QRandomGenerator::global()->generate()); }
} // namespace

PortalLocation::PortalLocation(QObject *parent) : QObject(parent) {
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        qInfo("[weather] the desktop gave no location in time");
        finish(std::nullopt);
    });
}

PortalLocation::~PortalLocation() { closeSession(); }

void PortalLocation::request(Done done, int timeoutMs) {
    const bool running = bool(m_done);
    m_done = std::move(done);
    if (running)
        return;
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return QTimer::singleShot(0, this, [this] { finish(std::nullopt); });
    m_timeout.start(timeoutMs);
    bus.connect(kService, QString(), kLocation, QStringLiteral("LocationUpdated"), this, SLOT(onUpdated(QDBusMessage)));
    QDBusMessage create = QDBusMessage::createMethodCall(kService, kPath, kLocation, QStringLiteral("CreateSession"));
    // accuracy 2 = City: a forecast needs no more
    create << QVariantMap{{QStringLiteral("session_handle_token"), token()},
                          {QStringLiteral("accuracy"), QVariant::fromValue(uint(2))}};
    auto *w = new QDBusPendingCallWatcher(bus.asyncCall(create), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        w->deleteLater();
        QDBusPendingReply<QDBusObjectPath> r = *w;
        if (r.isError()) {
            qInfo("[weather] no Location portal: %s", qPrintable(r.error().message()));
            return finish(std::nullopt);
        }
        if (!m_done) { // timed out meanwhile
            m_session = r.value().path();
            return closeSession();
        }
        m_session = r.value().path();
        QDBusConnection bus = QDBusConnection::sessionBus();
        // the Request object's path is known before the call: listen first so a quick "no" is not missed
        const QString t = token();
        QString sender = bus.baseService().mid(1);
        sender.replace(QLatin1Char('.'), QLatin1Char('_'));
        m_requestPath = QStringLiteral("/org/freedesktop/portal/desktop/request/%1/%2").arg(sender, t);
        bus.connect(kService, m_requestPath, kRequest, QStringLiteral("Response"), this, SLOT(onResponse(QDBusMessage)));
        QDBusMessage start = QDBusMessage::createMethodCall(kService, kPath, kLocation, QStringLiteral("Start"));
        start << QVariant::fromValue(QDBusObjectPath(m_session)) << QString()
              << QVariantMap{{QStringLiteral("handle_token"), t}};
        bus.asyncCall(start);
    });
}

void PortalLocation::onResponse(const QDBusMessage &msg) {
    const QList<QVariant> a = msg.arguments();
    if (!a.isEmpty() && a.first().toUInt() != 0) {
        qInfo("[weather] the desktop's location was not given (portal response %u)", a.first().toUInt());
        finish(std::nullopt);
    }
}

void PortalLocation::onUpdated(const QDBusMessage &msg) {
    const QList<QVariant> a = msg.arguments();
    if (a.size() < 2 || m_session.isEmpty() || qvariant_cast<QDBusObjectPath>(a.at(0)).path() != m_session)
        return;
    QVariantMap loc;
    const QVariant raw = a.at(1);
    if (raw.canConvert<QDBusArgument>())
        qvariant_cast<QDBusArgument>(raw) >> loc;
    else
        loc = raw.toMap();
    const auto num = [&](const char *k) {
        const QVariant v = loc.value(QLatin1String(k));
        return v.canConvert<QDBusVariant>() ? qvariant_cast<QDBusVariant>(v).variant().toDouble() : v.toDouble();
    };
    const double lat = num("Latitude"), lon = num("Longitude");
    if (qAbs(lat) > 90 || qAbs(lon) > 180 || (lat == 0 && lon == 0))
        return;
    finish(GeoFix{lat, lon});
}

void PortalLocation::finish(std::optional<GeoFix> fix) {
    m_timeout.stop();
    closeSession();
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.disconnect(kService, QString(), kLocation, QStringLiteral("LocationUpdated"), this, SLOT(onUpdated(QDBusMessage)));
    if (!m_requestPath.isEmpty())
        bus.disconnect(kService, m_requestPath, kRequest, QStringLiteral("Response"), this, SLOT(onResponse(QDBusMessage)));
    m_requestPath.clear();
    if (Done d = std::exchange(m_done, nullptr))
        d(fix);
}

void PortalLocation::closeSession() {
    if (m_session.isEmpty())
        return;
    QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(
        kService, m_session, QStringLiteral("org.freedesktop.portal.Session"), QStringLiteral("Close")));
    m_session.clear();
}

} // namespace island
