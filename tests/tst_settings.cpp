// The settings window's controller: key writes land in config.json with everything else kept, the city search
// against a loopback geocoding API, the pick stored as city + lat / lon, the page list and its order
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

#include "core/config.h"
#include "providers/weather_provider.h"
#include "ui/settings_controller.h"

using namespace island;

namespace {

class FakeGeocode : public QTcpServer {
public:
    QStringList queries;
    FakeGeocode() {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *s = nextPendingConnection())
                connect(s, &QTcpSocket::readyRead, s, [this, s] {
                    queries << QString::fromLatin1(s->readAll().split(' ').value(1));
                    const QByteArray body = R"({"results": [
                        {"name": "杭州", "latitude": 30.29365, "longitude": 120.16142, "country": "中国", "admin1": "浙江省"},
                        {"name": "杭州湾", "latitude": 30.4, "longitude": 121.1, "country": "中国"},
                        {"name": "bad", "latitude": 0, "longitude": 0}]})";
                    s->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: " +
                             QByteArray::number(body.size()) + "\r\n\r\n" + body);
                    s->disconnectFromHost();
                });
        });
    }
    QString url() const { return QStringLiteral("http://127.0.0.1:%1/v1/search").arg(serverPort()); }
};

} // namespace

class TstSettings : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;

private slots:
    // 开机启动: the switch enables / disables the systemd user unit, not only the config key (blind review C #2)
    void autostartRunsSystemctl() {
        SettingsController c(m_dir.filePath("autostart.json"));
        QStringList seen;
        c.launch = [&](const QString &prog, const QStringList &args) { seen = QStringList{prog} + args; };
        QVERIFY(c.setValue("general.autostart", true));
        QCOMPARE(seen, (QStringList{"systemctl", "--user", "enable", "hx-island.service"}));
        QVERIFY(c.setValue("general.autostart", false));
        QCOMPARE(seen, (QStringList{"systemctl", "--user", "disable", "hx-island.service"}));
        seen.clear();
        QVERIFY(c.setValue("general.hover_switch", true));
        QVERIFY(seen.isEmpty());
    }
    void writesOneKeyAndKeepsTheRest() {
        const QString p = m_dir.filePath("a.json");
        QFile f(p);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(R"({"hand": "edit", "providers": {"weather": {"rain_lead_min": 30}}})");
        f.close();
        SettingsController c(p);
        QCOMPARE(c.value("providers.weather.rain_lead_min").toInt(), 30);
        QCOMPARE(c.value("providers.weather.rain_threshold").toInt(), 50); // default shows through
        QCOMPARE(c.value("providers.weather.auto_locate").toBool(), false);
        const int rev = c.revision();
        QVERIFY(c.setValue("providers.weather.auto_locate", true));
        QVERIFY(c.revision() > rev);
        QVERIFY(c.setValue("providers.aiquota.alert_pct", 70));
        QVERIFY(c.setValue("general.hover_switch", true));
        const QJsonObject raw = Config::readRaw(p);
        QCOMPARE(raw["hand"].toString(), QStringLiteral("edit"));
        QCOMPARE(raw["providers"][QStringLiteral("weather")][QStringLiteral("rain_lead_min")].toInt(), 30);
        QVERIFY(raw["providers"][QStringLiteral("weather")][QStringLiteral("auto_locate")].toBool());
        QCOMPARE(raw["providers"][QStringLiteral("aiquota")][QStringLiteral("alert_pct")].toInt(), 70);
        QVERIFY(Config::load(p).hoverSwitch());
        // null removes the key: the default applies again
        QVERIFY(c.setValue("providers.aiquota.alert_pct", QVariant()));
        QVERIFY(!Config::readRaw(p)["providers"][QStringLiteral("aiquota")].toObject().contains("alert_pct"));
        QCOMPARE(c.value("providers.aiquota.alert_pct").toInt(), 80);
        QVERIFY(c.saveError().isEmpty());
    }

    void writesSeveralKeysAtOnce() {
        const QString p = m_dir.filePath("many.json");
        QFile f(p);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(R"({"hand": "edit", "providers": {"weather": {"rain_lead_min": 30, "city": "北京"}}})");
        f.close();
        SettingsController c(p);
        QSignalSpy changed(&c, &SettingsController::changed);
        // a city pick: city + lat / lon in one write, an unknown general.* key kept as written, null removes a key
        QVERIFY(c.setValues({{"providers.weather.city", QStringLiteral("杭州")},
                             {"providers.weather.lat", 30.29},
                             {"providers.weather.lon", 120.16},
                             {"general.settings_theme", QStringLiteral("light")},
                             {"providers.weather.rain_lead_min", QVariant()}}));
        QCOMPARE(changed.size(), 1); // one write, one change
        const QJsonObject raw = Config::readRaw(p);
        const QJsonObject w = raw["providers"][QStringLiteral("weather")].toObject();
        QCOMPARE(raw["hand"].toString(), QStringLiteral("edit"));
        QCOMPARE(w["city"].toString(), QStringLiteral("杭州"));
        QCOMPARE(w["lat"].toDouble(), 30.29);
        QCOMPARE(w["lon"].toDouble(), 120.16);
        QVERIFY(!w.contains("rain_lead_min"));
        QCOMPARE(raw["general"][QStringLiteral("settings_theme")].toString(), QStringLiteral("light"));
        // read back: the window's own keys as written, removed keys show their default again
        QCOMPARE(c.value("general.settings_theme").toString(), QStringLiteral("light"));
        QCOMPARE(c.value("providers.weather.city").toString(), QStringLiteral("杭州"));
        QCOMPARE(c.value("providers.weather.rain_lead_min").toInt(), Config::defaults().integer("weather", "rain_lead_min", -1));
        QVERIFY(c.saveError().isEmpty());
    }

    void aCityListFromQmlIsKept() {
        // 添加城市 hands a JS array of JS objects over (a QJSValue): it used to land as "cities": null (#152)
        const QString p = m_dir.filePath("qml-cities.json");
        SettingsController c(p);
        QJSEngine js;
        const QJSValue list = js.evaluate(QStringLiteral(
            "[{name: '宁波', label: '浙江省 · 中国', lat: 29.8683, lon: 121.544}, {name: '杭州', lat: 30.2937, lon: 120.1614}]"));
        QVERIFY(list.isArray());
        QVERIFY(c.setValue("providers.weather.cities", QVariant::fromValue(list)));
        QVERIFY(c.setValues({{"providers.weather.city", QStringLiteral("杭州")}, {"providers.weather.lat", 30.2937},
                             {"providers.weather.lon", 120.1614},
                             {"providers.weather.auto_locate", QVariant::fromValue(js.toScriptValue(false))}}));
        const QJsonObject w = Config::readRaw(p)["providers"][QStringLiteral("weather")].toObject();
        QVERIFY2(w["cities"].isArray(), QJsonDocument(w).toJson().constData());
        QCOMPARE(w["cities"].toArray().size(), 2);
        QCOMPARE(w["cities"][0][QStringLiteral("name")].toString(), QStringLiteral("宁波"));
        QCOMPARE(w["cities"][0][QStringLiteral("lat")].toDouble(), 29.8683);
        QCOMPARE(w["auto_locate"], QJsonValue(false));
        QCOMPARE(c.value("providers.weather.cities").toList().size(), 2);
    }

    void aSettingsWriteReloadsTheProvider() {
        // the window writes config.json, the watcher picks it up, the weather provider rebuilt from it uses the city
        const QString p = m_dir.filePath("live.json");
        QVERIFY(Config::writeRaw(QJsonObject{{"providers", QJsonObject{{"weather", QJsonObject{{"auto_locate", true}}}}}}, p));
        ConfigWatcher watcher(Config::load(p), p);
        QSignalSpy spy(&watcher, &ConfigWatcher::changed);
        {
            WeatherProvider before(watcher.current());
            QVERIFY(before.autoLocating());
        }
        SettingsController c(p);
        QJSEngine js;
        QVERIFY(c.setValues({{"providers.weather.cities",
                              QVariant::fromValue(js.evaluate(QStringLiteral("[{name: '宁波', lat: 29.8683, lon: 121.544}]")))},
                             {"providers.weather.city", QStringLiteral("宁波")}, {"providers.weather.lat", 29.8683},
                             {"providers.weather.lon", 121.544}, {"providers.weather.auto_locate", false}}));
        QTRY_COMPARE_WITH_TIMEOUT(spy.size(), 1, 3000);
        const Config next = spy[0][0].value<Config>();
        QCOMPARE(next.string("weather", "city"), QStringLiteral("宁波"));
        WeatherProvider after(next);
        int asked = 0;
        after.setLocator([&asked](auto done) { ++asked; done(std::nullopt); });
        QVERIFY(!after.unset());
        QVERIFY(!after.autoLocating());
        // the city only in the list (nothing selected) is still a city: never located
        QVERIFY(c.setValues({{"providers.weather.city", QVariant()}, {"providers.weather.lat", QVariant()},
                             {"providers.weather.lon", QVariant()}, {"providers.weather.auto_locate", true}}));
        QTRY_COMPARE_WITH_TIMEOUT(spy.size(), 2, 3000);
        WeatherProvider listed(spy[1][0].value<Config>());
        QVERIFY(!listed.unset());
        QVERIFY(!listed.autoLocating());
        QCOMPARE(asked, 0);
    }

    void citySearchGoesDirect() {
        // the window's own geocoding search never goes through the proxy either
        FakeGeocode geo;
        SettingsController c(m_dir.filePath("direct.json"));
        QVERIFY(c.setValue("providers.weather.geocode_url", geo.url()));
        c.searchCity(QStringLiteral("杭州"));
        QTRY_VERIFY(!c.searching());
        auto *nam = c.findChild<QNetworkAccessManager *>();
        QVERIFY(nam);
        QCOMPARE(nam->proxy().type(), QNetworkProxy::NoProxy);
    }

    void citySearchAndPick() {
        FakeGeocode geo;
        const QString p = m_dir.filePath("city.json");
        SettingsController c(p);
        QVERIFY(c.setValue("providers.weather.geocode_url", geo.url()));
        QSignalSpy spy(&c, &SettingsController::searchChanged);
        c.searchCity(QStringLiteral("杭州"));
        QVERIFY(c.searching());
        QTRY_VERIFY(!c.searching());
        QCOMPARE(geo.queries.size(), 1);
        QVERIFY(QUrl::fromPercentEncoding(geo.queries[0].toUtf8()).contains(QStringLiteral("name=杭州")));
        QVERIFY(geo.queries[0].contains(QLatin1String("language=zh")));
        QCOMPARE(c.cityResults().size(), 2); // the 0,0 one is dropped
        const QVariantMap first = c.cityResults().first().toMap();
        QCOMPARE(first.value("label").toString(), QStringLiteral("浙江省 · 中国"));
        QVERIFY(c.pickCity(0));
        const QJsonObject w = Config::readRaw(p)["providers"][QStringLiteral("weather")].toObject();
        QCOMPARE(w["city"].toString(), QStringLiteral("杭州"));
        QCOMPARE(w["lat"].toDouble(), 30.2937);
        QCOMPARE(w["lon"].toDouble(), 120.1614);
        QVERIFY(!c.pickCity(5));
        QVERIFY(c.clearCity());
        const QJsonObject cleared = Config::readRaw(p)["providers"][QStringLiteral("weather")].toObject();
        QVERIFY(cleared["city"].toString().isEmpty());
        QVERIFY(!cleared.contains("lat") && !cleared.contains("lon"));
        c.searchCity(QStringLiteral("  ")); // empty: no request
        QCOMPARE(geo.queries.size(), 1);
        QVERIFY(!c.searching());
    }

    void pagesInOrderWithSwitches() {
        const QString p = m_dir.filePath("pages.json");
        SettingsController c(p);
        const QVariantList before = c.pages();
        QCOMPARE(before.size(), pageCatalog().size());
        QCOMPARE(before.first().toMap().value("id").toString(), QStringLiteral("media"));
        QVERIFY(c.setPages({"weather", "media"}, {{"clip", false}}));
        const QVariantList after = c.pages();
        QCOMPARE(after.size(), before.size());
        QCOMPARE(after[0].toMap().value("id").toString(), QStringLiteral("weather"));
        QCOMPARE(after[1].toMap().value("id").toString(), QStringLiteral("media"));
        for (const QVariant &v : after)
            // clip turned off here; 置物架 is off until turned on (Config::pageOnByDefault)
            QCOMPARE(v.toMap().value("enabled").toBool(), v.toMap().value("id").toString() != QLatin1String("clip") &&
                                                             v.toMap().value("id").toString() != QLatin1String("shelf"));
        const Config cfg = Config::load(p);
        QCOMPARE(cfg.pageOrder(), QStringList({"weather", "media"}));
        QVERIFY(!cfg.pageEnabled("clip"));
        // providers: every one listed, the switch reads providers.<id>.enabled
        QVERIFY(c.setValue("providers.top.enabled", false));
        bool sawTop = false;
        for (const QVariant &v : c.providers())
            if (v.toMap().value("id") == QLatin1String("top")) {
                sawTop = true;
                QVERIFY(!v.toMap().value("enabled").toBool());
            }
        QVERIFY(sawTop);
    }

    void unwritableSaysSo() {
        SettingsController c(QStringLiteral("/proc/hx-island-cannot/config.json"));
        QVERIFY(!c.setValue("general.hover_switch", true));
        QVERIFY(!c.saveError().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstSettings)
#include "tst_settings.moc"
