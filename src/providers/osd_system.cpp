// The OSD sources on the system bus: UPower (mains / battery, low battery) and BlueZ (devices connecting, their
// battery). See osd_sources.h
#include "osd_sources.h"

#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

namespace island {

namespace {

const QString kProps = QStringLiteral("org.freedesktop.DBus.Properties");

// GetAll(iface) on service/path, the reply handed to done
template <typename F> void getAll(QDBusConnection &bus, QObject *ctx, const QString &service, const QString &path,
                                  const QString &iface, F done) {
    auto msg = QDBusMessage::createMethodCall(service, path, kProps, QStringLiteral("GetAll"));
    msg << iface;
    auto *w = new QDBusPendingCallWatcher(bus.asyncCall(msg), ctx);
    QObject::connect(w, &QDBusPendingCallWatcher::finished, ctx, [done](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusPendingReply<QVariantMap> reply = *call;
        if (!reply.isError())
            done(reply.value());
    });
}

// UPower Device.WarningLevel: 3 low, 4 critical, 5 action
constexpr int kWarningLow = 3;
// a Bluetooth device's battery below this is worth a word
constexpr int kBluetoothLow = 20;
// Battery1 often lands a moment after Connected: within this the connect card is updated with the level
constexpr qint64 kBatteryAfterConnectMs = 4000;

const QString kUPower = QStringLiteral("org.freedesktop.UPower");
const QString kUPowerPath = QStringLiteral("/org/freedesktop/UPower");
const QString kDisplayPath = QStringLiteral("/org/freedesktop/UPower/devices/DisplayDevice");
const QString kBluez = QStringLiteral("org.bluez");
const QString kDevice = QStringLiteral("org.bluez.Device1");
const QString kBattery = QStringLiteral("org.bluez.Battery1");

} // namespace

// ---- UPower ----------------------------------------------------------------------------------------------------

UPowerWatch::UPowerWatch(QDBusConnection bus, QObject *parent) : OsdSource(parent), m_bus(std::move(bus)) {
    m_bus.connect(kUPower, kUPowerPath, kProps, QStringLiteral("PropertiesChanged"), this,
                  SLOT(onDaemon(QString, QVariantMap, QStringList)));
    m_bus.connect(kUPower, kDisplayPath, kProps, QStringLiteral("PropertiesChanged"), this,
                  SLOT(onDisplay(QString, QVariantMap, QStringList)));
    getAll(m_bus, this, kUPower, kUPowerPath, kUPower, [this](const QVariantMap &p) { takeDaemon(p); });
    getAll(m_bus, this, kUPower, kDisplayPath, QStringLiteral("org.freedesktop.UPower.Device"),
           [this](const QVariantMap &p) { takeDisplay(p); });
}

void UPowerWatch::onDaemon(const QString &, const QVariantMap &changed, const QStringList &) { takeDaemon(changed); }
void UPowerWatch::onDisplay(const QString &, const QVariantMap &changed, const QStringList &) { takeDisplay(changed); }

void UPowerWatch::takeDaemon(const QVariantMap &p) {
    const auto it = p.find(QStringLiteral("OnBattery"));
    if (it == p.end())
        return;
    const int on = it->toBool();
    const bool known = m_onBattery >= 0;
    if (on == m_onBattery)
        return;
    m_onBattery = on;
    sendLevel();
    if (known)
        emit event({OsdKind::Power, m_percent, !on, {}, {}});
}

void UPowerWatch::takeDisplay(const QVariantMap &p) {
    if (p.contains(QStringLiteral("IsPresent")) && !p.value(QStringLiteral("IsPresent")).toBool())
        m_percent = -1; // a desktop: no battery to speak of
    else if (p.contains(QStringLiteral("Percentage")))
        m_percent = qRound(p.value(QStringLiteral("Percentage")).toDouble());
    sendLevel();
    const auto it = p.find(QStringLiteral("WarningLevel"));
    if (it == p.end())
        return;
    const int w = int(it->toUInt());
    const bool rose = m_warning >= 0 && m_warning < kWarningLow && w >= kWarningLow;
    m_warning = w;
    if (rose && m_onBattery == 1)
        emit event({OsdKind::LowBattery, m_percent, false, {}, {}});
}

void UPowerWatch::sendLevel() {
    const bool charging = m_percent >= 0 && m_onBattery == 0;
    if (m_percent == m_levelSent && charging == m_chargingSent)
        return;
    m_levelSent = m_percent;
    m_chargingSent = charging;
    emit level(m_percent, charging);
}

// ---- BlueZ -----------------------------------------------------------------------------------------------------

BluezWatch::BluezWatch(QDBusConnection bus, QObject *parent) : OsdSource(parent), m_bus(std::move(bus)) {
    // any object of org.bluez: devices come and go under /org/bluez/hciN/dev_*
    m_bus.connect(kBluez, QString(), kProps, QStringLiteral("PropertiesChanged"), this,
                  SLOT(onProps(QString, QVariantMap, QStringList, QDBusMessage)));
    const QString om = QStringLiteral("org.freedesktop.DBus.ObjectManager");
    m_bus.connect(kBluez, QStringLiteral("/"), om, QStringLiteral("InterfacesAdded"), this,
                  SLOT(onAdded(QDBusMessage)));
    m_bus.connect(kBluez, QStringLiteral("/"), om, QStringLiteral("InterfacesRemoved"), this,
                  SLOT(onRemoved(QDBusObjectPath, QStringList)));
    auto msg = QDBusMessage::createMethodCall(kBluez, QStringLiteral("/"), om, QStringLiteral("GetManagedObjects"));
    auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(msg), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusMessage reply = call->reply();
        if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
            return;
        QMap<QDBusObjectPath, QMap<QString, QVariantMap>> objects;
        reply.arguments().constFirst().value<QDBusArgument>() >> objects;
        const qint64 now = nowMs();
        for (auto o = objects.cbegin(); o != objects.cend(); ++o)
            for (auto i = o->cbegin(); i != o->cend(); ++i)
                take(o.key().path(), i.key(), i.value(), true, now);
    });
}

void BluezWatch::onProps(const QString &iface, const QVariantMap &changed, const QStringList &, const QDBusMessage &msg) {
    take(msg.path(), iface, changed, false, nowMs());
}

void BluezWatch::onAdded(const QDBusMessage &msg) {
    // (o, a{sa{sv}}): read by hand, a nested map has no D-Bus metatype of its own
    const QVariantList args = msg.arguments();
    if (args.size() < 2)
        return;
    QMap<QString, QVariantMap> ifaces;
    args.at(1).value<QDBusArgument>() >> ifaces;
    const QString path = args.at(0).value<QDBusObjectPath>().path();
    for (auto i = ifaces.cbegin(); i != ifaces.cend(); ++i)
        take(path, i.key(), i.value(), true, nowMs());
}

void BluezWatch::onRemoved(const QDBusObjectPath &path, const QStringList &ifaces) {
    if (ifaces.contains(kDevice))
        m_devices.remove(path.path());
    else if (ifaces.contains(kBattery) && m_devices.contains(path.path()))
        m_devices[path.path()].percent = -1;
}

void BluezWatch::take(const QString &path, const QString &iface, const QVariantMap &p, bool baseline, qint64 now) {
    if (iface != kDevice && iface != kBattery)
        return;
    Device &d = m_devices[path];
    if (iface == kDevice) {
        if (p.contains(QStringLiteral("Alias")))
            d.name = p.value(QStringLiteral("Alias")).toString();
        else if (d.name.isEmpty() && p.contains(QStringLiteral("Name")))
            d.name = p.value(QStringLiteral("Name")).toString();
        if (p.contains(QStringLiteral("Icon")))
            d.icon = p.value(QStringLiteral("Icon")).toString();
        if (!p.contains(QStringLiteral("Connected")))
            return;
        const bool c = p.value(QStringLiteral("Connected")).toBool();
        if (c == d.connected)
            return;
        d.connected = c;
        d.connectedAt = c && !baseline ? now : 0; // already connected at start: no connect card to complete
        if (!baseline)
            emitDevice(d, OsdKind::Bluetooth);
        return;
    }
    if (!p.contains(QStringLiteral("Percentage")))
        return;
    const int before = d.percent;
    d.percent = p.value(QStringLiteral("Percentage")).toInt();
    if (!d.connected || d.name.isEmpty())
        return;
    // the level that arrives just after connecting completes the connect card; a later drop under the line is news
    if (before < 0 && d.connectedAt > 0 && now - d.connectedAt <= kBatteryAfterConnectMs)
        emitDevice(d, OsdKind::Bluetooth);
    else if (!baseline && before >= kBluetoothLow && d.percent < kBluetoothLow)
        emitDevice(d, OsdKind::BluetoothLow);
}

void BluezWatch::emitDevice(const Device &d, OsdKind kind) {
    emit event({kind, d.connected ? d.percent : -1, d.connected, d.name, d.icon});
}

} // namespace island
