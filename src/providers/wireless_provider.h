// wireless provider: the owner's Bluetooth and 2.4G devices for 岛仔's 无线设备 page and the resident bar
// (daozai src/bluetooth_ui.rs). Reads BlueZ over the SYSTEM bus as a plain client (ObjectManager GetManagedObjects,
// InterfacesAdded / InterfacesRemoved, PropertiesChanged on org.bluez.Device1 and org.bluez.Battery1) and UPower
// for the batteries BlueZ does not expose and for 2.4G receivers (UPower mouse / keyboard / … with no BlueZ path).
// Read-only: it never pairs, connects or disconnects anything.
//
// One card "wireless/devices" (kind wireless) with detail.devices, connected first then the paired history:
//   {id, name, address, kind, battery (0-100, -1 unknown), charging (bool, absent unknown), connected, paired,
//    source ("蓝牙" | "2.4G 接收器"), receiver (bool), lastSeen (ms since epoch, 0 unknown)}
// kind: headset | earbuds | keyboard | mouse | gamepad | speaker | phone | watch | other
#pragma once

#include <QDBusConnection>
#include <QDBusMessage>
#include <QHash>
#include <QTimer>
#include <QVariantMap>

#include "../core/provider.h"

namespace island {

struct WirelessDevice {
    QString path;    // BlueZ object path or UPower device path
    QString address;
    QString name;
    QString icon;    // BlueZ Icon
    quint32 cod = 0; // Class of Device
    quint16 appearance = 0;
    bool connected = false;
    bool paired = false;
    bool trusted = false;
    int battery = -1;       // BlueZ Battery1.Percentage
    int upBattery = -1;     // UPower Percentage
    int upCharging = -1;    // -1 unknown, 0 no, 1 yes
    quint32 upType = 0;     // UPower Type
    bool receiver = false;  // UPower only, not on BlueZ (2.4G dongle)
    qint64 lastSeen = 0;
};

// BlueZ Icon / Class / Appearance / name (+ UPower Type for receivers) -> the page's kind
QString wirelessKind(const WirelessDevice &d);
// detail.devices, connected first, then paired history (newest lastSeen first, then name)
QVariantList wirelessRows(const QList<WirelessDevice> &devices);

class WirelessProvider : public Provider {
    Q_OBJECT
public:
    // bus: the system bus in the app; tests pass a private bus. stateFile keeps the history's last-seen times
    explicit WirelessProvider(QDBusConnection bus = QDBusConnection::systemBus(), QString stateFile = {},
                              QObject *parent = nullptr);

    QString id() const override { return QStringLiteral("wireless"); }
    QList<Card> cards() const override;
    void activate(const QString &, const QString &) override {}

    bool ready() const { return m_bluezReady; } // public for tests
    QList<WirelessDevice> devices() const;

private slots:
    void onInterfacesAdded(const QDBusMessage &m);
    void onInterfacesRemoved(const QDBusMessage &m);
    void onBluezProperties(const QDBusMessage &m);
    void onUpowerAdded(const QDBusMessage &m);
    void onUpowerRemoved(const QDBusMessage &m);
    void onUpowerProperties(const QDBusMessage &m);

private:
    void loadBluez();
    void loadUpower();
    void readUpowerDevice(const QString &path);
    void applyDevice1(const QString &path, const QVariantMap &props);
    void applyUpower(const QString &path, const QVariantMap &props);
    void loadState();
    void saveState();
    void changed(); // schedules publish()
    void publish(); // cardsChanged when the rows changed

    QDBusConnection m_bus;
    QString m_stateFile;
    bool m_bluezReady = false;
    QHash<QString, WirelessDevice> m_bluez;            // by BlueZ device path
    QHash<QString, QVariantMap> m_upower;              // by UPower path: raw properties
    QHash<QString, qint64> m_lastSeen;                 // by address
    qint64 m_updatedAt = 0;
    static constexpr int kCoalesceMs = 250;
    QTimer m_coalesce;
    QVariantList m_lastRows;
    bool m_lastReady = false;
    bool m_published = false;
};

} // namespace island
