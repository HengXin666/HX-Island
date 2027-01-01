// createHub with every provider against nothing (no bus, no daemons) and the Island.Hub QML singleton
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QTemporaryDir>
#include <QTest>

#include "core/bootstrap.h"
#include "fake_provider.h"

class TstBootstrap : public QObject {
    Q_OBJECT
    QTemporaryDir m_home;

private slots:
    void initTestCase() {
        QVERIFY(m_home.isValid());
        qputenv("XDG_CONFIG_HOME", m_home.filePath("config").toUtf8());
        qputenv("XDG_STATE_HOME", m_home.filePath("state").toUtf8());
        qputenv("XDG_CACHE_HOME", m_home.filePath("cache").toUtf8());
        qputenv("XDG_DATA_HOME", m_home.filePath("data").toUtf8());
        qputenv("XDG_RUNTIME_DIR", m_home.path().toUtf8());
    }

    void configMergesOverDefaults() {
        const auto cfg = island::Config::fromJson(
            "{\"order\":[\"top\",\"mpris\"],\"providers\":{\"top\":{\"enabled\":false},\"webx\":{\"poll_ms\":30000}}}");
        QVERIFY(!cfg.enabled("top"));
        QVERIFY(cfg.enabled("mpris"));
        QCOMPARE(cfg.integer("webx", "poll_ms", 0), 30000);
        QCOMPARE(cfg.string("webx", "url"), QString("http://127.0.0.1:36000"));
        QCOMPARE(cfg.orderOf("mpris"), 1);
        QCOMPARE(cfg.orderOf("voice"), 2);
        QCOMPARE(island::expandPath("$XDG_RUNTIME_DIR/x.sock"), m_home.filePath("x.sock"));
    }

    void compactDefaultsToLiveActivities() {
        // the pill never idles on a stat (webx 在线/总数, pxy nodes): only live activities, Apple's priority
        const auto def = island::Config::fromJson("{}");
        QCOMPARE(def.compact, QStringList({"approval", "otp", "voice", "reminder", "media", "progress", "quota", "notify"}));
        QVERIFY(!def.compact.contains("stat"));
        QVERIFY(!def.compact.contains("proxy"));
        const auto over = island::Config::fromJson("{\"compact\":[\"media\",\"stat\"]}");
        QCOMPARE(over.compact, QStringList({"media", "stat"}));
        island::ProviderHub hub;
        QCOMPARE(hub.compact(), def.compact);
    }

    void pagesFollowConfig() {
        // 岛仔's pages merged into seven (HX-Island#80): enabled ones in the configured order, at most eight
        const QStringList all = {"music", "workbench", "focus", "weather", "quota", "stat", "tray"};
        QCOMPARE(island::Config::fromJson("{}").pages, all);
        QVERIFY(!island::Config::fromJson("{}").pageHoverSwitch);
        const auto ordered = island::Config::fromJson(R"({"pages":{"order":["tray","focus","nope"],"hoverSwitch":true}})");
        QCOMPARE(ordered.pages, QStringList({"tray", "focus", "music", "workbench", "weather", "quota", "stat"}));
        QVERIFY(ordered.pageHoverSwitch);
        const auto some = island::Config::fromJson(R"({"pages":{"order":["stat","music"],"enabled":["music","stat","x"]}})");
        QCOMPARE(some.pages, QStringList({"stat", "music"}));
        const auto off = island::Config::fromJson(R"({"pages":{"enabled":{"tray":false,"quota":false}}})");
        QCOMPARE(off.pages, QStringList({"music", "workbench", "focus", "weather", "stat"}));
        // nothing enabled is not a page-less island: the defaults come back
        QCOMPARE(island::Config::fromJson(R"({"pages":{"enabled":[]}})").pages, all);
        island::ProviderHub hub;
        QCOMPARE(hub.pages(), all);
        QCOMPARE(hub.battery(), -1);
    }

    void allProvidersStartAgainstNothing() {
        QJsonObject providers{{"pxy", QJsonObject{{"ports", QJsonArray{1}}}},
                              {"webx", QJsonObject{{"url", "http://127.0.0.1:1"}}},
                              {"hako", QJsonObject{{"command", "/nonexistent/hako"}}},
                              {"top", QJsonObject{{"command", "/nonexistent/hx-top"}}},
                              {"weather", QJsonObject{{"forecast_url", "http://127.0.0.1:1/forecast"},
                                                      {"ip_urls", QJsonArray{"http://127.0.0.1:1/ip"}}}},
                              {"aiquota", QJsonObject{{"claude_status_files", QJsonArray{"/nonexistent/claude.json"}},
                                                      {"claude_dir", "/nonexistent/.claude"},
                                                      {"codex_dir", "/nonexistent/.codex"}}},
                              {"osd", QJsonObject{{"pactl", "/nonexistent/pactl"}}}};
        auto cfg = island::Config::fromJson(QJsonDocument(QJsonObject{{"providers", providers}}).toJson());
        QObject owner;
        island::ProviderHub *hub = island::createHub(cfg, &owner);
        QCOMPARE(hub->providers().size(), 15);
        hub->setExpanded(true);
        const QString local = m_home.filePath("config/hx-island/reminders.json");
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(local), 5000);
        QFile f(local);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const auto items = QJsonDocument::fromJson(f.readAll()).object().value("reminders").toArray();
        QCOMPARE(items.size(), 1);
        QVERIFY(!items[0].toObject().value("enabled").toBool(true));
        hub->setExpanded(false);
        QTest::qWait(200);
        // nothing is happening: the only card is the agenda's page (urgency 0, never in the pill)
        QCOMPARE(hub->count(), 1);
        QCOMPARE(hub->get(0).value("id").toString(), QString("agenda/today"));
        QCOMPARE(hub->get(0).value("urgency").toInt(), 0);
    }

    void hubIsAQmlSingleton() {
        island::ProviderHub hub;
        auto *a = new FakeProvider("a");
        hub.addProvider(a);
        a->set({makeCard("a/1", 2, 1, "你好")});
        island::registerHubSingleton(&hub);
        QQmlEngine engine;
        QQmlComponent c(&engine);
        c.setData("import QtQml\nimport Island\nQtObject { property int n: Hub.count; property string t: Hub.top.title;"
                  " Component.onCompleted: Hub.setExpanded(true) }",
                  QUrl("inline.qml"));
        std::unique_ptr<QObject> obj(c.create());
        QVERIFY2(obj, qPrintable(c.errorString()));
        QCOMPARE(obj->property("n").toInt(), 1);
        QCOMPARE(obj->property("t").toString(), QString("你好"));
        QVERIFY(a->lastExpanded);
    }
};

QTEST_GUILESS_MAIN(TstBootstrap)
#include "tst_bootstrap.moc"
