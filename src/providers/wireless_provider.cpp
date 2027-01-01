// wireless provider: BlueZ + UPower over the system bus, read-only (wireless_provider.h)
#include "wireless_provider.h"

#include <QDBusArgument>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <algorithm>

namespace island {

namespace {

const QString kBluez = QStringLiteral("org.bluez");
const QString kDevice1 = QStringLiteral("org.bluez.Device1");
const QString kBattery1 = QStringLiteral("org.bluez.Battery1");
const QString kObjectManager = QStringLiteral("org.freedesktop.DBus.ObjectManager");
const QString kProperties = QStringLiteral("org.freedesktop.DBus.Properties");
const QString kUpower = QStringLiteral("org.freedesktop.UPower");
const QString kUpowerPath = QStringLiteral("/org/freedesktop/UPower");
const QString kUpowerDevice = QStringLiteral("org.freedesktop.UPower.Device");

// a{sv} that may still be a QDBusArgument
QVariantMap toMap(const QVariant &v) {
    if (v.canConvert<QDBusArgument>())
        return qdbus_cast<QVariantMap>(v.value<QDBusArgument>());
    return v.toMap();
}

// a{sa{sv}}
QHash<QString, QVariantMap> interfaces(const QVariant &v) {
    QHash<QString, QVariantMap> out;
    if (!v.canConvert<QDBusArgument>())
        return out;
    const QDBusArgument arg = v.value<QDBusArgument>();
    arg.beginMap();
    while (!arg.atEnd()) {
        QString iface;
        QVariantMap props;
        arg.beginMapEntry();
        arg >> iface >> props;
        arg.endMapEntry();
        out.insert(iface, props);
    }
    arg.endMap();
    return out;
}

QString plain(const QVariant &v) { return v.canConvert<QDBusVariant>() ? v.value<QDBusVariant>().variant().toString() : v.toString(); }

// UPower Type for devices that are not the machine's own supply
bool peripheralType(quint32 t) { return t >= 5 && t != 11 && t != 15 && t != 16; }

} // namespace

QString wirelessKind(const WirelessDevice &d) {
    static const QRegularExpression buds(QStringLiteral("buds|airpods|pods|tws|耳机|earbud|freeclip"),
                                         QRegularExpression::CaseInsensitiveOption);
    const QString icon = d.icon;
    auto audio = [&]() { return buds.match(d.name).hasMatch() ? QStringLiteral("earbuds") : QStringLiteral("headset"); };
    if (icon == QLatin1String("audio-headset") || icon == QLatin1String("audio-headphones"))
        return audio();
    if (icon == QLatin1String("input-keyboard"))
        return QStringLiteral("keyboard");
    if (icon == QLatin1String("input-mouse"))
        return QStringLiteral("mouse");
    if (icon == QLatin1String("input-gaming"))
        return QStringLiteral("gamepad");
    if (icon == QLatin1String("audio-speakers") || icon == QLatin1String("audio-card"))
        return QStringLiteral("speaker");
    if (icon == QLatin1String("phone"))
        return QStringLiteral("phone");
    // GAP Appearance (Bluetooth Assigned Numbers 2.6)
    if (d.appearance) {
        const int a = d.appearance;
        if (a == 961) return QStringLiteral("keyboard");
        if (a == 962) return QStringLiteral("mouse");
        if (a == 963 || a == 964) return QStringLiteral("gamepad");
        if (a == 0x0941) return QStringLiteral("earbuds");
        if (a >= 0x0940 && a <= 0x097f) return audio();
        if (a >= 0x00c0 && a <= 0x00ff) return QStringLiteral("watch");
        if (a >= 0x0040 && a <= 0x007f) return QStringLiteral("phone");
    }
    // Class of Device: major (bits 8-12), minor
    if (d.cod) {
        const quint32 major = (d.cod >> 8) & 0x1f;
        if (major == 4) {
            const quint32 minor = (d.cod >> 2) & 0x3f;
            if (minor == 1 || minor == 2 || minor == 6) return audio();
            if (minor == 5) return QStringLiteral("speaker");
        }
        if (major == 5) {
            const quint32 kb = (d.cod >> 6) & 3;
            if (kb == 1 || kb == 3) return QStringLiteral("keyboard");
            if (kb == 2) return QStringLiteral("mouse");
            const quint32 sub = (d.cod >> 2) & 0xf;
            if (sub == 1 || sub == 2) return QStringLiteral("gamepad");
        }
        if (major == 2) return QStringLiteral("phone");
        if (major == 7) return QStringLiteral("watch");
    }
    switch (d.upType) { // UPower Type (receivers and devices BlueZ has no class for)
    case 5: return QStringLiteral("mouse");
    case 6: return QStringLiteral("keyboard");
    case 12: return QStringLiteral("gamepad");
    case 17: case 19: return audio();
    case 18: return QStringLiteral("speaker");
    case 8: return QStringLiteral("phone");
    case 26: return QStringLiteral("watch");
    default: break;
    }
    return QStringLiteral("other");
}

QVariantList wirelessRows(const QList<WirelessDevice> &devices) {
    QList<WirelessDevice> sorted = devices;
    std::stable_sort(sorted.begin(), sorted.end(), [](const WirelessDevice &a, const WirelessDevice &b) {
        if (a.connected != b.connected)
            return a.connected;
        if (!a.connected && a.lastSeen != b.lastSeen)
            return a.lastSeen > b.lastSeen;
        return a.name.localeAwareCompare(b.name) < 0;
    });
    QVariantList rows;
    for (const auto &d : sorted) {
        const int battery = d.battery >= 0 ? d.battery : d.upBattery;
        QVariantMap row{{QStringLiteral("id"), d.address.isEmpty() ? d.path : d.address},
                        {QStringLiteral("name"), d.name},
                        {QStringLiteral("address"), d.address},
                        {QStringLiteral("kind"), wirelessKind(d)},
                        {QStringLiteral("battery"), d.connected ? battery : -1},
                        {QStringLiteral("connected"), d.connected},
                        {QStringLiteral("paired"), d.paired},
                        {QStringLiteral("receiver"), d.receiver},
                        {QStringLiteral("source"), d.receiver ? QStringLiteral("2.4G 接收器") : QStringLiteral("蓝牙")},
                        {QStringLiteral("lastSeen"), d.lastSeen}};
        if (d.connected && d.upCharging >= 0)
            row.insert(QStringLiteral("charging"), d.upCharging == 1);
        rows.append(row);
    }
    return rows;
}

WirelessProvider::WirelessProvider(QDBusConnection bus, QString stateFile, QObject *parent)
    : Provider(parent), m_bus(std::move(bus)), m_stateFile(std::move(stateFile)) {
    m_coalesce.setSingleShot(true);
    m_coalesce.setInterval(kCoalesceMs);
    connect(&m_coalesce, &QTimer::timeout, this, &WirelessProvider::publish);
    loadState();
    if (!m_bus.isConnected()) {
        m_bluezReady = true;
        return;
    }
    m_bus.connect(kBluez, QStringLiteral("/"), kObjectManager, QStringLiteral("InterfacesAdded"), this,
                  SLOT(onInterfacesAdded(QDBusMessage)));
    m_bus.connect(kBluez, QStringLiteral("/"), kObjectManager, QStringLiteral("InterfacesRemoved"), this,
                  SLOT(onInterfacesRemoved(QDBusMessage)));
    m_bus.connect(kBluez, QString(), kProperties, QStringLiteral("PropertiesChanged"), this,
                  SLOT(onBluezProperties(QDBusMessage)));
    m_bus.connect(kUpower, kUpowerPath, kUpower, QStringLiteral("DeviceAdded"), this, SLOT(onUpowerAdded(QDBusMessage)));
    m_bus.connect(kUpower, kUpowerPath, kUpower, QStringLiteral("DeviceRemoved"), this, SLOT(onUpowerRemoved(QDBusMessage)));
    m_bus.connect(kUpower, QString(), kProperties, QStringLiteral("PropertiesChanged"), this,
                  SLOT(onUpowerProperties(QDBusMessage)));
    auto *watch = new QDBusServiceWatcher(this);
    watch->setConnection(m_bus);
    watch->addWatchedService(kBluez);
    watch->addWatchedService(kUpower);
    connect(watch, &QDBusServiceWatcher::serviceRegistered, this, [this](const QString &s) {
        s == kBluez ? loadBluez() : loadUpower();
    });
    connect(watch, &QDBusServiceWatcher::serviceUnregistered, this, [this](const QString &s) {
        if (s == kBluez)
            m_bluez.clear();
        else
            m_upower.clear();
        changed();
    });
    loadBluez();
    loadUpower();
}

void WirelessProvider::loadBluez() {
    const QDBusMessage call = QDBusMessage::createMethodCall(kBluez, QStringLiteral("/"), kObjectManager,
                                                             QStringLiteral("GetManagedObjects"));
    auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(call, 5000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w]() {
        w->deleteLater();
        const QDBusMessage reply = w->reply();
        m_bluezReady = true;
        if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
            changed();
            return;
        }
        m_bluez.clear();
        const QDBusArgument arg = reply.arguments().first().value<QDBusArgument>();
        arg.beginMap();
        while (!arg.atEnd()) {
            QDBusObjectPath path;
            arg.beginMapEntry();
            arg >> path;
            QHash<QString, QVariantMap> ifaces;
            arg.beginMap();
            while (!arg.atEnd()) {
                QString iface;
                QVariantMap props;
                arg.beginMapEntry();
                arg >> iface >> props;
                arg.endMapEntry();
                ifaces.insert(iface, props);
            }
            arg.endMap();
            arg.endMapEntry();
            if (ifaces.contains(kDevice1))
                applyDevice1(path.path(), ifaces.value(kDevice1));
            if (ifaces.contains(kBattery1) && m_bluez.contains(path.path()))
                m_bluez[path.path()].battery = ifaces.value(kBattery1).value(QStringLiteral("Percentage")).toInt();
        }
        arg.endMap();
        changed();
    });
}

void WirelessProvider::loadUpower() {
    const QDBusMessage call = QDBusMessage::createMethodCall(kUpower, kUpowerPath, kUpower, QStringLiteral("EnumerateDevices"));
    auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(call, 5000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w]() {
        w->deleteLater();
        const QDBusPendingReply<QList<QDBusObjectPath>> reply = *w;
        if (reply.isError())
            return;
        m_upower.clear();
        for (const auto &p : reply.value())
            readUpowerDevice(p.path());
    });
}

void WirelessProvider::readUpowerDevice(const QString &path) {
    QDBusMessage call = QDBusMessage::createMethodCall(kUpower, path, kProperties, QStringLiteral("GetAll"));
    call << kUpowerDevice;
    auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(call, 5000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, path]() {
        w->deleteLater();
        const QDBusPendingReply<QVariantMap> reply = *w;
        if (reply.isError())
            return;
        applyUpower(path, reply.value());
    });
}

void WirelessProvider::applyDevice1(const QString &path, const QVariantMap &p) {
    WirelessDevice &d = m_bluez[path];
    d.path = path;
    const bool wasConnected = d.connected;
    if (p.contains(QStringLiteral("Address"))) d.address = p.value(QStringLiteral("Address")).toString();
    if (p.contains(QStringLiteral("Alias"))) d.name = p.value(QStringLiteral("Alias")).toString();
    else if (p.contains(QStringLiteral("Name")) && d.name.isEmpty()) d.name = p.value(QStringLiteral("Name")).toString();
    if (p.contains(QStringLiteral("Icon"))) d.icon = p.value(QStringLiteral("Icon")).toString();
    if (p.contains(QStringLiteral("Class"))) d.cod = p.value(QStringLiteral("Class")).toUInt();
    if (p.contains(QStringLiteral("Appearance"))) d.appearance = quint16(p.value(QStringLiteral("Appearance")).toUInt());
    if (p.contains(QStringLiteral("Paired"))) d.paired = p.value(QStringLiteral("Paired")).toBool();
    if (p.contains(QStringLiteral("Bonded"))) d.paired = d.paired || p.value(QStringLiteral("Bonded")).toBool();
    if (p.contains(QStringLiteral("Trusted"))) d.trusted = p.value(QStringLiteral("Trusted")).toBool();
    if (p.contains(QStringLiteral("Connected"))) d.connected = p.value(QStringLiteral("Connected")).toBool();
    if (d.name.isEmpty()) d.name = d.address;
    if (!d.address.isEmpty()) {
        // a device seen connected now, or dropping off: remember when (the history's 上次连接)
        if (d.connected || (wasConnected && !d.connected)) {
            m_lastSeen.insert(d.address, nowMs());
            if (wasConnected != d.connected)
                saveState();
        }
        d.lastSeen = m_lastSeen.value(d.address);
    }
}

void WirelessProvider::applyUpower(const QString &path, const QVariantMap &props) {
    // only what devices() reads; UpdateTime, EnergyRate, Voltage, TimeToEmpty ... of the laptop battery are not shown
    static const QStringList shown{QStringLiteral("NativePath"), QStringLiteral("Type"), QStringLiteral("PowerSupply"),
                                   QStringLiteral("IsPresent"), QStringLiteral("Serial"), QStringLiteral("Model"),
                                   QStringLiteral("Vendor"), QStringLiteral("Percentage"), QStringLiteral("State")};
    const bool known = m_upower.contains(path);
    QVariantMap &m = m_upower[path];
    bool any = !known;
    for (auto it = props.begin(); it != props.end(); ++it) {
        if (!shown.contains(it.key()))
            continue;
        if (!m.contains(it.key()) || m.value(it.key()) != it.value()) {
            m.insert(it.key(), it.value());
            any = true;
        }
    }
    if (any)
        changed();
}

void WirelessProvider::onInterfacesAdded(const QDBusMessage &msg) {
    const auto args = msg.arguments();
    if (args.size() < 2)
        return;
    const QString path = args[0].value<QDBusObjectPath>().path();
    const auto ifaces = interfaces(args[1]);
    if (ifaces.contains(kDevice1))
        applyDevice1(path, ifaces.value(kDevice1));
    if (ifaces.contains(kBattery1) && m_bluez.contains(path))
        m_bluez[path].battery = ifaces.value(kBattery1).value(QStringLiteral("Percentage")).toInt();
    if (ifaces.contains(kDevice1) || ifaces.contains(kBattery1))
        changed();
}

void WirelessProvider::onInterfacesRemoved(const QDBusMessage &msg) {
    const auto args = msg.arguments();
    if (args.size() < 2)
        return;
    const QString path = args[0].value<QDBusObjectPath>().path();
    const QStringList ifaces = args[1].toStringList();
    if (ifaces.contains(kDevice1)) {
        if (m_bluez.remove(path))
            changed();
    } else if (ifaces.contains(kBattery1) && m_bluez.contains(path)) {
        m_bluez[path].battery = -1;
        changed();
    }
}

void WirelessProvider::onBluezProperties(const QDBusMessage &msg) {
    const auto args = msg.arguments();
    if (args.size() < 2)
        return;
    const QString iface = args[0].toString();
    const QString path = msg.path();
    const QVariantMap props = toMap(args[1]);
    if (iface == kDevice1) {
        // RSSI, ManufacturerData, ServiceData, UUIDs, ServicesResolved, TxPower stream in during a scan: nothing the
        // page shows (#117)
        static const QStringList shown{QStringLiteral("Address"), QStringLiteral("Alias"), QStringLiteral("Name"),
                                       QStringLiteral("Icon"), QStringLiteral("Class"), QStringLiteral("Appearance"),
                                       QStringLiteral("Paired"), QStringLiteral("Bonded"), QStringLiteral("Trusted"),
                                       QStringLiteral("Connected")};
        if (std::none_of(shown.cbegin(), shown.cend(), [&](const QString &k) { return props.contains(k); }))
            return;
        if (!m_bluez.contains(path) && !props.contains(QStringLiteral("Address")))
            return; // a device we never saw whole: wait for InterfacesAdded
        applyDevice1(path, props);
        changed();
    } else if (iface == kBattery1 && m_bluez.contains(path) && props.contains(QStringLiteral("Percentage"))) {
        m_bluez[path].battery = props.value(QStringLiteral("Percentage")).toInt();
        changed();
    }
}

void WirelessProvider::onUpowerAdded(const QDBusMessage &msg) {
    if (!msg.arguments().isEmpty())
        readUpowerDevice(msg.arguments().first().value<QDBusObjectPath>().path());
}

void WirelessProvider::onUpowerRemoved(const QDBusMessage &msg) {
    if (!msg.arguments().isEmpty() && m_upower.remove(msg.arguments().first().value<QDBusObjectPath>().path()))
        changed();
}

void WirelessProvider::onUpowerProperties(const QDBusMessage &msg) {
    const auto args = msg.arguments();
    if (args.size() < 2 || args[0].toString() != kUpowerDevice || !m_upower.contains(msg.path()))
        return;
    applyUpower(msg.path(), toMap(args[1]));
}

QList<WirelessDevice> WirelessProvider::devices() const {
    QHash<QString, QString> byNative; // BlueZ path -> UPower path
    QHash<QString, QString> byAddress; // BlueZ address (upper case) -> BlueZ path
    for (auto it = m_bluez.begin(); it != m_bluez.end(); ++it)
        if (!it.value().address.isEmpty())
            byAddress.insert(it.value().address.toUpper(), it.key());
    static const QRegularExpression mac(QStringLiteral("([0-9A-Fa-f]{2}(?::[0-9A-Fa-f]{2}){5})"));
    QList<WirelessDevice> out;
    QList<WirelessDevice> receivers;
    for (auto it = m_upower.begin(); it != m_upower.end(); ++it) {
        const QVariantMap &u = it.value();
        const QString native = plain(u.value(QStringLiteral("NativePath")));
        if (native.startsWith(QLatin1String("/org/bluez/"))) {
            byNative.insert(native, it.key());
            continue;
        }
        // a Bluetooth HID battery the kernel reports (hid-<mac>-battery, ps-controller-battery-<mac>): the BlueZ
        // device's battery, not a second 2.4G receiver (#117)
        QString bluezPath;
        for (const QString &text : {native, plain(u.value(QStringLiteral("Serial")))}) {
            const auto m = mac.match(text);
            if (m.hasMatch() && byAddress.contains(m.captured(1).toUpper())) {
                bluezPath = byAddress.value(m.captured(1).toUpper());
                break;
            }
        }
        if (!bluezPath.isEmpty()) {
            if (!byNative.contains(bluezPath))
                byNative.insert(bluezPath, it.key());
            continue;
        }
        const quint32 type = u.value(QStringLiteral("Type")).toUInt();
        if (u.value(QStringLiteral("PowerSupply")).toBool() || !peripheralType(type))
            continue;
        if (u.contains(QStringLiteral("IsPresent")) && !u.value(QStringLiteral("IsPresent")).toBool())
            continue;
        WirelessDevice d;
        d.path = it.key();
        d.receiver = true;
        d.connected = true;
        d.upType = type;
        d.address = plain(u.value(QStringLiteral("Serial")));
        d.name = plain(u.value(QStringLiteral("Model")));
        if (d.name.isEmpty())
            d.name = plain(u.value(QStringLiteral("Vendor")));
        if (d.name.isEmpty())
            d.name = QStringLiteral("2.4G 设备");
        receivers.append(d);
    }
    auto battery = [](WirelessDevice &d, const QVariantMap &u) {
        // BatteryLevel 1 = None: Percentage is a real reading; coarse levels still give an approximate Percentage
        if (u.contains(QStringLiteral("Percentage")))
            d.upBattery = qRound(u.value(QStringLiteral("Percentage")).toDouble());
        const quint32 state = u.value(QStringLiteral("State")).toUInt();
        d.upCharging = state == 1 || state == 4 ? 1 : state == 2 ? 0 : -1;
        if (!d.upType)
            d.upType = u.value(QStringLiteral("Type")).toUInt();
    };
    for (auto it = m_bluez.begin(); it != m_bluez.end(); ++it) {
        WirelessDevice d = it.value();
        if (!d.paired && !d.connected)
            continue; // scan results nearby are not the owner's devices
        if (byNative.contains(d.path))
            battery(d, m_upower.value(byNative.value(d.path)));
        out.append(d);
    }
    for (auto &r : receivers) {
        for (auto it = m_upower.begin(); it != m_upower.end(); ++it)
            if (it.key() == r.path)
                battery(r, it.value());
        out.append(r);
    }
    return out;
}

QList<Card> WirelessProvider::cards() const {
    // no device at all (no bus, no BlueZ, nothing paired): no card, the page shows 岛仔's empty state
    const QList<WirelessDevice> all = devices();
    if (all.isEmpty())
        return {};
    Card c;
    c.id = QStringLiteral("wireless/devices");
    c.provider = id();
    c.kind = QStringLiteral("wireless");
    c.title = QStringLiteral("无线设备");
    c.icon = QStringLiteral("bluetooth");
    int connected = 0;
    for (const auto &d : all)
        connected += d.connected ? 1 : 0;
    c.value = QString::number(connected);
    c.subtitle = connected ? QStringLiteral("已连接 %1 台").arg(connected) : QStringLiteral("没有连接的设备");
    c.updatedAt = m_updatedAt;
    c.detail = {{QStringLiteral("devices"), wirelessRows(all)}, {QStringLiteral("ready"), m_bluezReady}};
    return {c};
}

void WirelessProvider::changed() {
    // one check per burst (a reconnect sends Connected, ServicesResolved, Battery1 and UPower in a row): single shot,
    // nothing runs while the devices are quiet
    m_coalesce.start();
}

void WirelessProvider::publish() {
    const QVariantList rows = wirelessRows(devices());
    if (m_published && rows == m_lastRows && m_bluezReady == m_lastReady)
        return; // nothing the page shows changed
    m_published = true;
    m_lastRows = rows;
    m_lastReady = m_bluezReady;
    m_updatedAt = nowMs();
    emit cardsChanged();
}

void WirelessProvider::loadState() {
    if (m_stateFile.isEmpty())
        return;
    QFile f(m_stateFile);
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("lastSeen")).toObject();
    for (auto it = o.begin(); it != o.end(); ++it)
        m_lastSeen.insert(it.key(), qint64(it.value().toDouble()));
}

void WirelessProvider::saveState() {
    if (m_stateFile.isEmpty())
        return;
    QJsonObject seen;
    for (auto it = m_lastSeen.begin(); it != m_lastSeen.end(); ++it)
        seen.insert(it.key(), double(it.value()));
    QDir().mkpath(QFileInfo(m_stateFile).absolutePath());
    QSaveFile f(m_stateFile);
    if (!f.open(QIODevice::WriteOnly))
        return;
    f.write(QJsonDocument(QJsonObject{{QStringLiteral("lastSeen"), seen}}).toJson(QJsonDocument::Compact));
    f.commit();
}

} // namespace island
