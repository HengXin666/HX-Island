// wireless against a fake BlueZ and a fake UPower on a private dbus-daemon (standing in for the system bus): the
// owner's real layout (a BLE mouse connected with Battery1, two paired headphones in the history, a scan result
// that is not his), a 2.4G receiver only UPower knows, then live changes (connect, battery, disconnect, unpair).
// The provider only reads: the fake records every call and nothing may be Connect / Disconnect / Set. Skipped when
// dbus-daemon is not installed
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusVirtualObject>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QSignalSpy>
#include <QTest>

#include "providers/wireless_provider.h"

using island::WirelessDevice;
using island::WirelessProvider;

using IfaceMap = QMap<QString, QVariantMap>;
using Managed = QMap<QDBusObjectPath, IfaceMap>;
Q_DECLARE_METATYPE(IfaceMap)
Q_DECLARE_METATYPE(Managed)

// one fake service: objects with interfaces and properties, answering ObjectManager, Properties and UPower's
// EnumerateDevices; every method call is recorded
class FakeService : public QDBusVirtualObject {
public:
    QDBusConnection bus;
    QMap<QString, IfaceMap> objects;
    QStringList calls;
    explicit FakeService(QDBusConnection c) : bus(std::move(c)) {}

    QString introspect(const QString &) const override { return {}; }
    bool handleMessage(const QDBusMessage &m, const QDBusConnection &) override {
        if (m.type() != QDBusMessage::MethodCallMessage)
            return false;
        calls.append(m.interface() + "." + m.member());
        if (m.member() == "GetManagedObjects") {
            Managed out;
            for (auto it = objects.begin(); it != objects.end(); ++it)
                out.insert(QDBusObjectPath(it.key()), it.value());
            bus.send(m.createReply(QVariant::fromValue(out)));
        } else if (m.member() == "EnumerateDevices") {
            QList<QDBusObjectPath> paths;
            for (auto it = objects.begin(); it != objects.end(); ++it)
                paths.append(QDBusObjectPath(it.key()));
            bus.send(m.createReply(QVariant::fromValue(paths)));
        } else if (m.member() == "GetAll") {
            bus.send(m.createReply(QVariant::fromValue(objects.value(m.path()).value(m.arguments().value(0).toString()))));
        } else {
            bus.send(m.createErrorReply("org.freedesktop.DBus.Error.UnknownMethod", "fake"));
        }
        return true;
    }
    void changed(const QString &path, const QString &iface, const QVariantMap &props) {
        for (auto it = props.begin(); it != props.end(); ++it)
            objects[path][iface].insert(it.key(), it.value());
        QDBusMessage s = QDBusMessage::createSignal(path, "org.freedesktop.DBus.Properties", "PropertiesChanged");
        s << iface << props << QStringList();
        bus.send(s);
    }
    void added(const QString &path, const IfaceMap &ifaces) {
        for (auto it = ifaces.begin(); it != ifaces.end(); ++it)
            objects[path][it.key()] = it.value();
        QDBusMessage s = QDBusMessage::createSignal("/", "org.freedesktop.DBus.ObjectManager", "InterfacesAdded");
        s << QVariant::fromValue(QDBusObjectPath(path)) << QVariant::fromValue(ifaces);
        bus.send(s);
    }
    void removed(const QString &path, const QStringList &ifaces) {
        for (const auto &i : ifaces)
            objects[path].remove(i);
        QDBusMessage s = QDBusMessage::createSignal("/", "org.freedesktop.DBus.ObjectManager", "InterfacesRemoved");
        s << QVariant::fromValue(QDBusObjectPath(path)) << ifaces;
        bus.send(s);
    }
};

static const QString kMouse = "/org/bluez/hci0/dev_C7_11_3A_12_DE_5A";
static const QString kIem = "/org/bluez/hci0/dev_5F_55_D9_03_34_1B";
static const QString kBuds = "/org/bluez/hci0/dev_48_73_CB_46_2F_0A";
static const QString kStranger = "/org/bluez/hci0/dev_11_22_33_44_55_66";

class TstWireless : public QObject {
    Q_OBJECT
    QProcess m_daemon;
    QString m_address;
    FakeService *m_bluez = nullptr;
    FakeService *m_upower = nullptr;
    QTemporaryDir m_tmp;

    QDBusConnection conn(const QString &name) { return QDBusConnection::connectToBus(m_address, name); }

    static QVariantList rows(const WirelessProvider &p) {
        const auto cards = p.cards();
        return cards.isEmpty() ? QVariantList{} : cards.first().detail.value("devices").toList();
    }
    static QVariantMap row(const WirelessProvider &p, const QString &name) {
        for (const auto &r : rows(p))
            if (r.toMap().value("name") == name)
                return r.toMap();
        return {};
    }
    static QStringList names(const WirelessProvider &p) {
        QStringList out;
        for (const auto &r : rows(p))
            out.append(r.toMap().value("name").toString());
        return out;
    }

private slots:
    void initTestCase() {
        qDBusRegisterMetaType<IfaceMap>();
        qDBusRegisterMetaType<Managed>();
        const QString exe = QStandardPaths::findExecutable("dbus-daemon");
        if (exe.isEmpty())
            QSKIP("no dbus-daemon");
        m_daemon.start(exe, {"--session", "--nofork", "--print-address"});
        QVERIFY(m_daemon.waitForReadyRead(5000));
        m_address = QString::fromUtf8(m_daemon.readLine().trimmed());

        QDBusConnection b = conn("bluez");
        m_bluez = new FakeService(b);
        m_bluez->objects[kMouse] = {{"org.bluez.Device1", {{"Address", "C7:11:3A:12:DE:5A"}, {"Alias", "TSG809 BT5.1"},
                                                           {"Icon", "input-mouse"}, {"Appearance", QVariant::fromValue(quint16(962))},
                                                           {"Paired", true}, {"Trusted", true}, {"Connected", true}}},
                                    {"org.bluez.Battery1", {{"Percentage", QVariant::fromValue(uchar(80))}}}};
        m_bluez->objects[kIem] = {{"org.bluez.Device1", {{"Address", "5F:55:D9:03:34:1B"}, {"Alias", "LoLi SIMGOT EH500"},
                                                         {"Class", QVariant::fromValue(quint32(2360324))},
                                                         {"Paired", true}, {"Connected", false}}}};
        m_bluez->objects[kBuds] = {{"org.bluez.Device1", {{"Address", "48:73:CB:46:2F:0A"}, {"Alias", "Redmi Buds 4活力版"},
                                                          {"Icon", "audio-headset"}, {"Paired", true}, {"Connected", false}}}};
        m_bluez->objects[kStranger] = {{"org.bluez.Device1", {{"Address", "11:22:33:44:55:66"}, {"Alias", "邻居的电视"},
                                                              {"Paired", false}, {"Connected", false}}}};
        QVERIFY(b.registerVirtualObject("/", m_bluez, QDBusConnection::SubPath));
        QVERIFY(b.registerService("org.bluez"));

        QDBusConnection u = conn("upower");
        m_upower = new FakeService(u);
        m_upower->objects["/org/freedesktop/UPower/devices/battery_BAT0"] = {{"org.freedesktop.UPower.Device",
            {{"NativePath", "BAT0"}, {"Type", 2u}, {"PowerSupply", true}, {"Percentage", 80.0}, {"IsPresent", true}}}};
        m_upower->objects["/org/freedesktop/UPower/devices/mouse_dev_C7_11_3A_12_DE_5A"] = {{"org.freedesktop.UPower.Device",
            {{"NativePath", kMouse}, {"Type", 5u}, {"PowerSupply", false}, {"Percentage", 100.0}, {"State", 0u}, {"IsPresent", true}}}};
        m_upower->objects["/org/freedesktop/UPower/devices/mouse_hidpp_battery_0"] = {{"org.freedesktop.UPower.Device",
            {{"NativePath", "hidpp_battery_0"}, {"Type", 5u}, {"PowerSupply", false}, {"Model", "G304 Lightspeed"},
             {"Serial", "4b-1a-2c"}, {"Percentage", 55.0}, {"State", 2u}, {"IsPresent", true}}}};
        QVERIFY(u.registerVirtualObject("/org/freedesktop/UPower", m_upower, QDBusConnection::SubPath));
        QVERIFY(u.registerService("org.freedesktop.UPower"));
    }

    void cleanupTestCase() {
        m_daemon.kill();
        m_daemon.waitForFinished(2000);
    }

    void kinds() {
        auto k = [](QString icon, quint32 cod, quint16 app, QString name = {}, quint32 up = 0) {
            WirelessDevice d;
            d.icon = icon; d.cod = cod; d.appearance = app; d.name = name; d.upType = up;
            return island::wirelessKind(d);
        };
        QCOMPARE(k("input-mouse", 0, 0), QString("mouse"));
        QCOMPARE(k("audio-headset", 0, 0, "Redmi Buds 4活力版"), QString("earbuds"));
        QCOMPARE(k("audio-headset", 0, 0, "WH-1000XM5"), QString("headset"));
        QCOMPARE(k({}, 2360324, 0, "LoLi SIMGOT EH500"), QString("headset"));
        QCOMPARE(k({}, 0x002540, 0), QString("keyboard"));
        QCOMPARE(k({}, 0, 964), QString("gamepad"));
        QCOMPARE(k({}, 0, 0, "G304", 5), QString("mouse"));
        QCOMPARE(k({}, 0, 0), QString("other"));
    }

    void readsTheOwnersDevicesThenFollowsChanges() {
        const QString state = m_tmp.filePath("wireless.json");
        WirelessProvider p(conn("island"), state);
        QTRY_COMPARE(names(p), (QStringList{"G304 Lightspeed", "TSG809 BT5.1", "LoLi SIMGOT EH500", "Redmi Buds 4活力版"}));
        const auto card = p.cards().first();
        QCOMPARE(card.id, QString("wireless/devices"));
        QCOMPARE(card.kind, QString("wireless"));
        QCOMPARE(card.value, QString("2"));
        // BlueZ's Battery1 over UPower's copy; the kinds from Icon / Appearance / Class
        QCOMPARE(row(p, "TSG809 BT5.1").value("battery").toInt(), 80);
        QCOMPARE(row(p, "TSG809 BT5.1").value("kind").toString(), QString("mouse"));
        QVERIFY(!row(p, "TSG809 BT5.1").contains("charging")); // UPower state unknown
        QCOMPARE(row(p, "LoLi SIMGOT EH500").value("kind").toString(), QString("headset"));
        QCOMPARE(row(p, "LoLi SIMGOT EH500").value("connected").toBool(), false);
        QCOMPARE(row(p, "LoLi SIMGOT EH500").value("battery").toInt(), -1);
        QCOMPARE(row(p, "Redmi Buds 4活力版").value("kind").toString(), QString("earbuds"));
        // the 2.4G receiver only UPower knows: connected, its battery, discharging
        const auto g = row(p, "G304 Lightspeed");
        QCOMPARE(g.value("receiver").toBool(), true);
        QCOMPARE(g.value("kind").toString(), QString("mouse"));
        QCOMPARE(g.value("battery").toInt(), 55);
        QCOMPARE(g.value("charging").toBool(), false);
        QCOMPARE(g.value("source").toString(), QString("2.4G 接收器"));

        // the buds connect and BlueZ adds their Battery1
        m_bluez->changed(kBuds, "org.bluez.Device1", {{"Connected", true}});
        m_bluez->added(kBuds, {{"org.bluez.Battery1", {{"Percentage", QVariant::fromValue(uchar(60))}}}});
        QTRY_COMPARE(row(p, "Redmi Buds 4活力版").value("battery").toInt(), 60);
        QCOMPARE(p.cards().first().value, QString("3"));
        QCOMPARE(names(p).last(), QString("LoLi SIMGOT EH500"));
        // battery readings move live, BlueZ and UPower
        m_bluez->changed(kMouse, "org.bluez.Battery1", {{"Percentage", QVariant::fromValue(uchar(75))}});
        QTRY_COMPARE(row(p, "TSG809 BT5.1").value("battery").toInt(), 75);
        m_upower->changed("/org/freedesktop/UPower/devices/mouse_hidpp_battery_0", "org.freedesktop.UPower.Device",
                          {{"Percentage", 54.0}, {"State", 1u}});
        QTRY_COMPARE(row(p, "G304 Lightspeed").value("battery").toInt(), 54);
        QCOMPARE(row(p, "G304 Lightspeed").value("charging").toBool(), true);
        // the mouse drops off: into the history with when it was last seen, kept in the state file
        m_bluez->changed(kMouse, "org.bluez.Device1", {{"Connected", false}});
        QTRY_COMPARE(row(p, "TSG809 BT5.1").value("connected").toBool(), false);
        QCOMPARE(row(p, "TSG809 BT5.1").value("battery").toInt(), -1);
        QVERIFY(row(p, "TSG809 BT5.1").value("lastSeen").toLongLong() > 0);
        QCOMPARE(names(p).at(2), QString("TSG809 BT5.1")); // the history's newest first
        QFile f(state);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(QJsonDocument::fromJson(f.readAll()).object().value("lastSeen").toObject().contains("C7:11:3A:12:DE:5A"));
        // unpaired (BlueZ removes the device): gone
        m_bluez->removed(kIem, {"org.bluez.Device1"});
        QTRY_VERIFY(!names(p).contains("LoLi SIMGOT EH500"));
        // a stranger nearby becoming visible is not listed
        m_bluez->changed(kStranger, "org.bluez.Device1", {{"RSSI", QVariant::fromValue(qint16(-60))}});
        QTest::qWait(100);
        QVERIFY(!names(p).contains("邻居的电视"));

        // read-only: nothing but reads reached BlueZ or UPower
        for (const auto &c : m_bluez->calls + m_upower->calls)
            QVERIFY2(c.endsWith(".GetManagedObjects") || c.endsWith(".EnumerateDevices") || c.endsWith(".GetAll")
                         || c.contains("Introspect"), qPrintable(c));
    }

    void lastSeenSurvivesARestart() {
        const QString state = m_tmp.filePath("wireless.json");
        WirelessProvider p(conn("island2"), state);
        QTRY_VERIFY(!rows(p).isEmpty());
        QTRY_VERIFY(row(p, "TSG809 BT5.1").value("lastSeen").toLongLong() > 0);
    }

    // #117: scan noise (RSSI, ManufacturerData) and the laptop battery's ticking do not rebuild the card; a burst of
    // real changes is one cardsChanged, 250 ms later
    void scanNoiseIgnoredBurstsCoalesced() {
        WirelessProvider p(conn("island4"), m_tmp.filePath("wireless4.json"));
        QTRY_VERIFY(!rows(p).isEmpty());
        QTest::qWait(400);
        QSignalSpy spy(&p, &WirelessProvider::cardsChanged);
        for (int i = 0; i < 20; ++i) {
            m_bluez->changed(kBuds, "org.bluez.Device1", {{"RSSI", QVariant::fromValue(qint16(-40 - i))},
                                                           {"ManufacturerData", QVariantMap{}}});
            m_bluez->changed(kStranger, "org.bluez.Device1", {{"RSSI", QVariant::fromValue(qint16(-60 - i))}});
            m_upower->changed("/org/freedesktop/UPower/devices/battery_BAT0", "org.freedesktop.UPower.Device",
                              {{"EnergyRate", 10.0 + i}, {"UpdateTime", quint64(1000 + i)}});
        }
        QTest::qWait(500);
        QCOMPARE(spy.count(), 0);
        // the same value again is no change either
        m_upower->changed("/org/freedesktop/UPower/devices/mouse_hidpp_battery_0", "org.freedesktop.UPower.Device",
                          {{"Percentage", 54.0}});
        QTest::qWait(400);
        QCOMPARE(spy.count(), 0);
        // a real burst: rename + battery
        m_bluez->changed(kBuds, "org.bluez.Device1", {{"Alias", "Buds"}});
        m_bluez->changed(kBuds, "org.bluez.Battery1", {{"Percentage", QVariant::fromValue(uchar(41))}});
        QTRY_COMPARE(spy.count(), 1);
        QTest::qWait(400);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(row(p, "Buds").value("battery").toInt(), 41);
        m_bluez->changed(kBuds, "org.bluez.Device1", {{"Alias", "Redmi Buds 4活力版"}});
    }

    // #117: a Bluetooth HID battery the kernel reports (hid-<mac>-battery) is the BlueZ device's, not a receiver
    void hidBatteryIsTheBluezDevice() {
        const QString hid = "/org/freedesktop/UPower/devices/mouse_dev_hid_c7";
        m_upower->objects[hid] = {{"org.freedesktop.UPower.Device",
            {{"NativePath", "hid-c7:11:3a:12:de:5a-battery"}, {"Type", 5u}, {"PowerSupply", false},
             {"Serial", "c7:11:3a:12:de:5a"}, {"Percentage", 70.0}, {"IsPresent", true}}}};
        WirelessProvider p(conn("island5"), m_tmp.filePath("wireless5.json"));
        QTRY_VERIFY(names(p).contains("TSG809 BT5.1"));
        QTest::qWait(300);
        QCOMPARE(names(p).count("TSG809 BT5.1"), 1);
        QVERIFY(!names(p).contains("2.4G 设备"));
        m_upower->objects.remove(hid);
    }

    void noBusNoCard() {
        WirelessProvider p(QDBusConnection::connectToBus("unix:path=/nonexistent/x", "none"), {});
        QTest::qWait(50);
        QVERIFY(p.cards().isEmpty());
    }
};

QTEST_MAIN(TstWireless)
#include "tst_wireless.moc"
