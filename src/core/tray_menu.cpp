// TrayMenuClient (tray_menu.h)
#include "tray_menu.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDateTime>

#include "tray_dbus_types.h"

namespace island {

namespace {
const QString kMenuIface = QStringLiteral("com.canonical.dbusmenu");

uint timestamp() {
    return uint(QDateTime::currentMSecsSinceEpoch() & 0xffffffff);
}
} // namespace

TrayMenuClient::TrayMenuClient(QString service, QString path, QObject *parent)
    : QObject(parent), service_(std::move(service)), path_(std::move(path)) {
    tray::registerDbusTypes();
    reload_.setSingleShot(true);
    reload_.setInterval(30);
    connect(&reload_, &QTimer::timeout, this, &TrayMenuClient::load);
    auto bus = QDBusConnection::sessionBus();
    bus.connect(service_, path_, kMenuIface, QStringLiteral("LayoutUpdated"), this,
                SLOT(onLayoutUpdated(uint, int)));
    bus.connect(service_, path_, kMenuIface, QStringLiteral("ItemsPropertiesUpdated"), this,
                SLOT(onItemsPropertiesUpdated()));
}

TrayMenuClient::~TrayMenuClient() {
    event(0, QStringLiteral("closed"));
}

void TrayMenuClient::load() {
    QDBusMessage m = QDBusMessage::createMethodCall(service_, path_, kMenuIface, QStringLiteral("GetLayout"));
    m << 0 << -1 << QStringList();
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m, 3000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
        w->deleteLater();
        const QDBusMessage reply = w->reply();
        if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().size() < 2) {
            qWarning("[tray] GetLayout %s%s: %s", qPrintable(service_), qPrintable(path_),
                     qPrintable(reply.errorMessage()));
            return;
        }
        DbusMenuLayout root;
        reply.arguments().at(1).value<QDBusArgument>() >> root;
        tray::normalizeLayout(root);
        emit layoutReady(root);
    });
}

void TrayMenuClient::aboutToShow(int id) {
    event(id, QStringLiteral("opened"));
    QDBusMessage m = QDBusMessage::createMethodCall(service_, path_, kMenuIface, QStringLiteral("AboutToShow"));
    m << id;
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m, 2000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
        w->deleteLater();
        const QDBusPendingReply<bool> r = *w;
        if (!r.isError() && r.value())
            reload_.start();
    });
}

void TrayMenuClient::event(int id, const QString &eventId) {
    if (eventId == QLatin1String("closed")) {
        if (closedSent_ && id == 0)
            return;
        closedSent_ = id == 0;
    }
    QDBusMessage m = QDBusMessage::createMethodCall(service_, path_, kMenuIface, QStringLiteral("Event"));
    m << id << eventId << QVariant::fromValue(QDBusVariant(QString())) << timestamp();
    QDBusConnection::sessionBus().call(m, QDBus::NoBlock);
}

void TrayMenuClient::onLayoutUpdated(uint, int) {
    reload_.start();
}

void TrayMenuClient::onItemsPropertiesUpdated() {
    reload_.start();
}

} // namespace island
