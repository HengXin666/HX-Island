// config.json read / write round trip (what the settings window writes), the pages keys, the live watcher and the
// live apply onto a hub
#include <QDir>
#include <QFile>
#include <QPointer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "core/bootstrap.h"
#include "core/config.h"

using namespace island;

class TstConfig : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;

    QString write(const char *name, const QByteArray &json) {
        const QString p = m_dir.filePath(QLatin1String(name));
        QFile f(p);
        f.open(QIODevice::WriteOnly | QIODevice::Truncate);
        f.write(json);
        return p;
    }

private slots:
    void dottedPaths() {
        QJsonObject root;
        Config::setValueAt(root, "providers.weather.city", QStringLiteral("杭州"));
        Config::setValueAt(root, "providers.weather.lat", 30.29);
        QCOMPARE(Config::valueAt(root, "providers.weather.city").toString(), QStringLiteral("杭州"));
        QCOMPARE(Config::valueAt(root, "providers.weather.lat").toDouble(), 30.29);
        QVERIFY(Config::valueAt(root, "providers.nope.city").isUndefined());
        QVERIFY(Config::valueAt(root, "providers.weather.city.deeper").isUndefined());
        Config::setValueAt(root, "providers.weather.lat", QJsonValue(QJsonValue::Undefined));
        QVERIFY(!root["providers"][QStringLiteral("weather")].toObject().contains("lat"));
        Config::setValueAt(root, "", 1); // ignored
        Config::setValueAt(root, "a..b", 1);
        QCOMPARE(root.keys(), QStringList({"providers"}));
    }

    void roundTripKeepsUnknownKeys() {
        const QString p = write("rt.json", R"({"mine": {"x": 1}, "order": ["weather"],
            "providers": {"weather": {"city": "", "secret_note": "keep"}, "pxy": {"ports": [1]}}})");
        QJsonObject root = Config::readRaw(p);
        Config::setValueAt(root, "providers.weather.city", QStringLiteral("上海"));
        Config::setValueAt(root, "general.hover_switch", true);
        QVERIFY(Config::writeRaw(root, p));
        const QJsonObject back = Config::readRaw(p);
        QCOMPARE(back["mine"][QStringLiteral("x")].toInt(), 1);
        QCOMPARE(back["order"].toArray().size(), 1);
        QCOMPARE(back["providers"][QStringLiteral("weather")][QStringLiteral("secret_note")].toString(), QStringLiteral("keep"));
        QCOMPARE(back["providers"][QStringLiteral("pxy")][QStringLiteral("ports")].toArray().first().toInt(), 1);
        QCOMPARE(back["providers"][QStringLiteral("weather")][QStringLiteral("city")].toString(), QStringLiteral("上海"));
        const Config c = Config::load(p);
        QCOMPARE(c.string("weather", "city"), QStringLiteral("上海"));
        QVERIFY(c.hoverSwitch());
        QCOMPARE(c.orderOf("weather"), 0);
        QVERIFY(c.enabled("weather"));
        QCOMPARE(c.integer("weather", "rain_lead_min", 0), 60); // defaults still under the file
        QCOMPARE(QFile(p).permissions() & (QFileDevice::ReadGroup | QFileDevice::ReadOther), QFileDevice::Permissions());
    }

    void writeIsAtomicAndMakesTheDirectory() {
        const QString p = m_dir.filePath("new/dir/config.json");
        QJsonObject root{{"providers", QJsonObject{{"weather", QJsonObject{{"city", "x"}}}}}};
        QVERIFY(Config::writeRaw(root, p));
        QCOMPARE(Config::readRaw(p), root);
        // nothing but the file itself is left in the directory (QSaveFile renamed its temp file over it)
        QCOMPARE(QDir(m_dir.filePath("new/dir")).entryList(QDir::Files), QStringList({"config.json"}));
        QVERIFY(Config::readRaw(m_dir.filePath("missing.json")).isEmpty());
        QVERIFY(Config::readRaw(write("broken.json", "{not json")).isEmpty());
    }

    void pagesKeys() {
        const Config c = Config::fromJson(R"({"pages": {"order": ["weather", "media", "weather", 3, ""],
                                                       "enabled": {"clip": false, "media": true}}})");
        QCOMPARE(c.pageOrder(), QStringList({"weather", "media"}));
        QVERIFY(!c.pageEnabled("clip"));
        QVERIFY(c.pageEnabled("media"));
        QVERIFY(c.pageEnabled("never-listed"));
        QVERIFY(!Config::defaults().hoverSwitch());
        QVERIFY(Config::defaults().pageOrder().isEmpty());
    }

    // settings 外观 形状: 刘海 unless the file says 胶囊; anything else is the 刘海 too
    void islandShape() {
        QCOMPARE(Config::defaults().islandShape(), QStringLiteral("notch"));
        QCOMPARE(Config::fromJson(R"({"appearance": {"shape": "capsule"}})").islandShape(), QStringLiteral("capsule"));
        QCOMPARE(Config::fromJson(R"({"appearance": {"shape": "lens"}})").islandShape(), QStringLiteral("notch"));
        QVERIFY(!(Config::fromJson(R"({"appearance": {"shape": "capsule"}})") == Config::defaults()));
    }

    void weatherMigration() {
        // what the old settings window left (#152): a lost list, IP locating on, no city -> the list fixed, IP gone,
        // nothing turned on in its place
        QJsonObject root = QJsonDocument::fromJson("{\"hand\": 1, \"providers\": {\"weather\": {\"cities\": null, \"city\": \"\", \"ip_locate\": true, \"ip_urls\": [\"https://ipwho.is/\"], \"units\": \"celsius\"}}}").object();
        QVERIFY(Config::migrateWeather(root));
        QJsonObject w = root["providers"][QStringLiteral("weather")].toObject();
        QVERIFY(!w.contains("ip_locate") && !w.contains("ip_urls") && !w.contains("auto_locate"));
        QCOMPARE(w["cities"], QJsonValue(QJsonArray{}));
        QCOMPARE(root["hand"].toInt(), 1);
        QVERIFY(!Config::migrateWeather(root)); // once only
        // a selected city that is not in the list joins it (first), with its coordinates
        root = QJsonDocument::fromJson("{\"providers\": {\"weather\": {\"city\": \"宁波\", \"lat\": 29.87, \"lon\": 121.55, \"cities\": [{\"name\": \"杭州\", \"lat\": 30.29, \"lon\": 120.16}]}}}").object();
        QVERIFY(Config::migrateWeather(root));
        w = root["providers"][QStringLiteral("weather")].toObject();
        QCOMPARE(w["cities"].toArray().size(), 2);
        QCOMPARE(w["cities"][0][QStringLiteral("name")].toString(), QStringLiteral("宁波"));
        QCOMPARE(w["cities"][0][QStringLiteral("lat")].toDouble(), 29.87);
        QCOMPARE(w["city"].toString(), QStringLiteral("宁波"));
        // already right: untouched, and the file is not rewritten
        QVERIFY(!Config::migrateWeather(root));
        const QString p = write("migrate.json", "{\"providers\": {\"weather\": {\"cities\": null, \"ip_locate\": true}}}");
        Config::migrateFile(p);
        QCOMPARE(Config::readRaw(p)["providers"][QStringLiteral("weather")].toObject(), QJsonObject({{"cities", QJsonArray{}}}));
    }

    void watcherReloadsOnlyOnRealChanges() {
        const QString p = write("watch.json", R"({"providers": {"weather": {"city": "a"}}})");
        ConfigWatcher w(Config::load(p), p);
        QSignalSpy spy(&w, &ConfigWatcher::changed);
        QJsonObject root = Config::readRaw(p);
        Config::setValueAt(root, "providers.weather.city", QStringLiteral("b"));
        QVERIFY(Config::writeRaw(root, p)); // atomic replace: the file watch is lost, the directory watch fires
        QTRY_COMPARE_WITH_TIMEOUT(spy.size(), 1, 3000);
        QCOMPARE(spy[0][0].value<Config>().string("weather", "city"), QStringLiteral("b"));
        QCOMPARE(spy[0][1].value<Config>().string("weather", "city"), QStringLiteral("a"));
        // same content rewritten (whitespace only): no signal
        write("watch.json", QJsonDocument(Config::readRaw(p)).toJson(QJsonDocument::Compact));
        QTest::qWait(600);
        QCOMPARE(spy.size(), 1);
        // a half-written file keeps the old config
        write("watch.json", "{\"providers\": {");
        QTest::qWait(600);
        QCOMPARE(spy.size(), 1);
        QCOMPARE(w.current().string("weather", "city"), QStringLiteral("b"));
        root = Config::readRaw(p);
        write("watch.json", R"({"providers": {"weather": {"city": "c"}}})");
        QTRY_COMPARE_WITH_TIMEOUT(spy.size(), 2, 3000);
    }

    void applyConfigRebuildsOnlyWhatChanged() {
        // providers that need no bus or files: net, shelf, weather
        const QByteArray base = R"({"order": ["net", "weather", "shelf"], "pages": {"enabled": {"shelf": true}}, "providers": {
            "mpris": {"enabled": false}, "pxy": {"enabled": false}, "voice": {"enabled": false}, "webx": {"enabled": false},
            "hako": {"enabled": false}, "top": {"enabled": false}, "dbus": {"enabled": false}, "agenda": {"enabled": false},
            "notify": {"enabled": false}, "clip": {"enabled": false}, "aiquota": {"enabled": false}, "osd": {"enabled": false},
            "shelf": {"file": "/nonexistent/shelf.json"}, "weather": {"cache_file": "/nonexistent/w.json"}}})";
        const Config a = Config::fromJson(base);
        ProviderHub *hub = createHub(a, this);
        QVERIFY(hub->provider("net") && hub->provider("weather") && hub->provider("shelf"));
        QVERIFY(hub->pagesOrder().isEmpty()); // no pages.order: 岛仔's default order (island.js pagePos)
        QCOMPARE(hub->islandShape(), QStringLiteral("notch"));
        QPointer<Provider> net = hub->provider("net"), weather = hub->provider("weather"), shelf = hub->provider("shelf");

        QJsonObject root = QJsonDocument::fromJson(base).object();
        Config::setValueAt(root, "providers.weather.city", QStringLiteral("杭州"));
        Config::setValueAt(root, "providers.net.enabled", false);
        Config::setValueAt(root, "general.hover_switch", true);
        // settings 页面管理: the order and the on / off switches reach the island live
        Config::setValueAt(root, "pages.order", QJsonArray{QStringLiteral("weather"), QStringLiteral("music")});
        Config::setValueAt(root, "pages.enabled.health", false);
        Config::setValueAt(root, "appearance.shape", QStringLiteral("capsule"));
        const Config b = Config::fromJson(QJsonDocument(root).toJson());
        applyConfig(hub, b, a);
        QVERIFY(!net);                      // turned off: gone
        QVERIFY(!hub->provider("net"));
        QVERIFY(!weather);                  // its section changed: rebuilt
        QVERIFY(hub->provider("weather"));
        QCOMPARE(hub->provider("shelf"), shelf.data()); // untouched
        QVERIFY(hub->hoverSwitch());
        QCOMPARE(hub->pagesOrder(), (QStringList{QStringLiteral("weather"), QStringLiteral("music")}));
        QCOMPARE(hub->pagesEnabled().value(QStringLiteral("health")), QVariant(false));
        QCOMPARE(hub->islandShape(), QStringLiteral("capsule")); // 外观 形状, live

        Config::setValueAt(root, "providers.net.enabled", true);
        applyConfig(hub, Config::fromJson(QJsonDocument(root).toJson()), b);
        QVERIFY(hub->provider("net"));     // back on
        delete hub;
    }
};

QTEST_GUILESS_MAIN(TstConfig)
#include "tst_config.moc"
