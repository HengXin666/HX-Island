// Every control of the settings window, end to end (docs/settings-audit.md is the same table): the control's write
// goes through SettingsController into config.json, then the reader the island uses sees the new value live —
// the hub property applyConfig sets, the provider made / removed / rebuilt because its config section changed, or
// the value IslandSurface reads from the controller (pref()). A key no reader sees is not in the window at all.
// The rows are the audit table's (addRows below).
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPointer>
#include <QTemporaryDir>
#include <QTest>

#include "core/bootstrap.h"
#include "core/config.h"
#include "core/provider_hub.h"
#include "ui/settings_controller.h"

using namespace island;

namespace {

// what a writer of `v` puts into config.json: the controller gets the QVariant QML would pass
QVariant qmlValue(const QJsonValue &v) { return v.isUndefined() ? QVariant() : v.toVariant(); }

QJsonValue at(const QJsonObject &o, const QString &dotted) { return Config::valueAt(o, dotted); }

// the providers none of these tests may start (they need a bus, files or the network); shelf / clip / weather /
// net are made by createHub where a row asks for it
const QByteArray kQuiet = R"({"providers": {
    "mpris": {"enabled": false}, "pxy": {"enabled": false}, "voice": {"enabled": false}, "webx": {"enabled": false},
    "hako": {"enabled": false}, "top": {"enabled": false}, "dbus": {"enabled": false}, "agenda": {"enabled": false},
    "notify": {"enabled": false}, "aiquota": {"enabled": false}, "osd": {"enabled": false}, "net": {"enabled": false},
    "wireless": {"enabled": false}, "weather": {"enabled": false},
    "shelf": {"file": "/nonexistent/shelf.json"}, "clip": {"pins_file": "/nonexistent/pins.json"}}})";

// a JSON value from "[value]" (the rows are generated from docs/settings-audit.md's table)
QJsonValue j(const char *array) { return QJsonDocument::fromJson(QByteArray(array)).array().at(0); }

void addRows() {
    // generated with docs/settings-audit.md from one table: keep them together
    QTest::newRow("00 general.settings_theme") << QStringLiteral("general.settings_theme") << j("[\"system\"]") << j("[\"dark\"]") << QStringLiteral("prefs");
    QTest::newRow("01 general.clock_12h") << QStringLiteral("general.clock_12h") << j("[false]") << j("[true]") << QStringLiteral("prefs");
    QTest::newRow("02 general.period") << QStringLiteral("general.period") << j("[\"none\"]") << j("[\"detail\"]") << QStringLiteral("prefs");
    QTest::newRow("03 general.show_seconds") << QStringLiteral("general.show_seconds") << j("[false]") << j("[true]") << QStringLiteral("prefs");
    QTest::newRow("04 general.resident_date") << QStringLiteral("general.resident_date") << j("[\"off\"]") << j("[\"solar\"]") << QStringLiteral("prefs");
    QTest::newRow("05 general.autostart") << QStringLiteral("general.autostart") << j("[false]") << j("[true]") << QStringLiteral("autostart");
    QTest::newRow("06 general.hide_fullscreen") << QStringLiteral("general.hide_fullscreen") << j("[true]") << j("[false]") << QStringLiteral("general");
    QTest::newRow("07 general.expand_speed") << QStringLiteral("general.expand_speed") << j("[\"normal\"]") << j("[\"fast\"]") << QStringLiteral("general");
    QTest::newRow("08 general.hover_switch") << QStringLiteral("general.hover_switch") << j("[false]") << j("[true]") << QStringLiteral("hover");
    QTest::newRow("09 appearance.shape") << QStringLiteral("appearance.shape") << j("[\"notch\"]") << j("[\"capsule\"]") << QStringLiteral("shape");
    QTest::newRow("10 position.display") << QStringLiteral("position.display") << QJsonValue(QJsonValue::Undefined) << j("[\"primary\"]") << QStringLiteral("position");
    QTest::newRow("11 pages.enabled.weather") << QStringLiteral("pages.enabled.weather") << QJsonValue(QJsonValue::Undefined) << j("[false]") << QStringLiteral("pages");
    QTest::newRow("12 pages.order") << QStringLiteral("pages.order") << QJsonValue(QJsonValue::Undefined) << j("[[\"weather\", \"music\"]]") << QStringLiteral("order");
    QTest::newRow("13 pages.enabled.shelf") << QStringLiteral("pages.enabled.shelf") << QJsonValue(QJsonValue::Undefined) << j("[true]") << QStringLiteral("shelf");
    QTest::newRow("14 general.show_clock") << QStringLiteral("general.show_clock") << j("[true]") << j("[false]") << QStringLiteral("general");
    QTest::newRow("15 general.show_battery") << QStringLiteral("general.show_battery") << j("[true]") << j("[false]") << QStringLiteral("general");
    QTest::newRow("16 general.show_weather") << QStringLiteral("general.show_weather") << j("[true]") << j("[false]") << QStringLiteral("general");
    QTest::newRow("17 general.show_quota") << QStringLiteral("general.show_quota") << j("[true]") << j("[false]") << QStringLiteral("general");
    QTest::newRow("18 general.show_performance") << QStringLiteral("general.show_performance") << j("[true]") << j("[false]") << QStringLiteral("general");
    QTest::newRow("19 general.show_wireless") << QStringLiteral("general.show_wireless") << j("[true]") << j("[false]") << QStringLiteral("general");
    QTest::newRow("20 general.resident_order") << QStringLiteral("general.resident_order") << QJsonValue(QJsonValue::Undefined) << j("[[\"clock\", \"battery\"]]") << QStringLiteral("general");
    QTest::newRow("21 providers.notify.enabled") << QStringLiteral("providers.notify.enabled") << j("[true]") << j("[false]") << QStringLiteral("exists:notify");
    QTest::newRow("22 providers.notify.takeover") << QStringLiteral("providers.notify.takeover") << j("[false]") << j("[true]") << QStringLiteral("provider:notify");
    QTest::newRow("23 providers.notify.show_body") << QStringLiteral("providers.notify.show_body") << j("[false]") << j("[true]") << QStringLiteral("provider:notify");
    QTest::newRow("24 notify.enabled") << QStringLiteral("notify.enabled") << j("[true]") << j("[false]") << QStringLiteral("prefs");
    QTest::newRow("25 providers.notify.banner") << QStringLiteral("providers.notify.banner") << j("[\"auto\"]") << j("[true]") << QStringLiteral("provider:notify");
    QTest::newRow("26 providers.notify.banner_s") << QStringLiteral("providers.notify.banner_s") << j("[4.5]") << j("[12]") << QStringLiteral("provider:notify");
    QTest::newRow("27 providers.notify.dnd") << QStringLiteral("providers.notify.dnd") << j("[false]") << j("[true]") << QStringLiteral("provider:notify");
    QTest::newRow("28 providers.notify.otp") << QStringLiteral("providers.notify.otp") << j("[true]") << j("[false]") << QStringLiteral("provider:notify");
    QTest::newRow("29 providers.notify.otp_hide_s") << QStringLiteral("providers.notify.otp_hide_s") << j("[60]") << j("[120]") << QStringLiteral("provider:notify");
    QTest::newRow("30 providers.osd.enabled") << QStringLiteral("providers.osd.enabled") << j("[true]") << j("[false]") << QStringLiteral("exists:osd");
    QTest::newRow("31 providers.osd.input_method") << QStringLiteral("providers.osd.input_method") << j("[true]") << j("[false]") << QStringLiteral("provider:osd");
    QTest::newRow("32 providers.osd.bluetooth") << QStringLiteral("providers.osd.bluetooth") << j("[true]") << j("[false]") << QStringLiteral("provider:osd");
    QTest::newRow("33 providers.osd.power") << QStringLiteral("providers.osd.power") << j("[true]") << j("[false]") << QStringLiteral("provider:osd");
    QTest::newRow("34 music.ambient.enabled") << QStringLiteral("music.ambient.enabled") << j("[true]") << j("[false]") << QStringLiteral("prefs");
    QTest::newRow("35 music.ambient.placement") << QStringLiteral("music.ambient.placement") << j("[\"island\"]") << j("[\"edges\"]") << QStringLiteral("prefs");
    QTest::newRow("36 music.ambient.style") << QStringLiteral("music.ambient.style") << j("[\"ring\"]") << j("[\"ripple\"]") << QStringLiteral("prefs");
    QTest::newRow("37 music.ambient.intensity") << QStringLiteral("music.ambient.intensity") << j("[0.7]") << j("[0.3]") << QStringLiteral("prefs");
    QTest::newRow("38 music.ambient.color") << QStringLiteral("music.ambient.color") << j("[\"art\"]") << j("[\"custom\"]") << QStringLiteral("prefs");
    QTest::newRow("39 music.ambient.custom_color") << QStringLiteral("music.ambient.custom_color") << j("[\"#8b6cff\"]") << j("[\"#3ad0ff\"]") << QStringLiteral("prefs");
    QTest::newRow("40 providers.agenda.focus_work_min") << QStringLiteral("providers.agenda.focus_work_min") << j("[25]") << j("[50]") << QStringLiteral("provider:agenda");
    QTest::newRow("41 providers.agenda.focus_break_min") << QStringLiteral("providers.agenda.focus_break_min") << j("[5]") << j("[10]") << QStringLiteral("provider:agenda");
    QTest::newRow("42 providers.agenda.water_enabled") << QStringLiteral("providers.agenda.water_enabled") << j("[false]") << j("[true]") << QStringLiteral("provider:agenda");
    QTest::newRow("43 providers.agenda.water_interval_min") << QStringLiteral("providers.agenda.water_interval_min") << j("[40]") << j("[60]") << QStringLiteral("provider:agenda");
    QTest::newRow("44 providers.agenda.water_goal") << QStringLiteral("providers.agenda.water_goal") << j("[8]") << j("[10]") << QStringLiteral("provider:agenda");
    QTest::newRow("45 providers.agenda.water_from") << QStringLiteral("providers.agenda.water_from") << j("[\"09:00\"]") << j("[\"10:00\"]") << QStringLiteral("provider:agenda");
    QTest::newRow("46 providers.agenda.water_to") << QStringLiteral("providers.agenda.water_to") << j("[\"22:00\"]") << j("[\"21:00\"]") << QStringLiteral("provider:agenda");
    QTest::newRow("47 providers.agenda.sit_enabled") << QStringLiteral("providers.agenda.sit_enabled") << j("[false]") << j("[true]") << QStringLiteral("provider:agenda");
    QTest::newRow("48 providers.agenda.sit_min") << QStringLiteral("providers.agenda.sit_min") << j("[60]") << j("[45]") << QStringLiteral("provider:agenda");
    QTest::newRow("49 providers.agenda.nap_quiet") << QStringLiteral("providers.agenda.nap_quiet") << j("[true]") << j("[false]") << QStringLiteral("provider:agenda");
    QTest::newRow("50 providers.agenda.nap_from") << QStringLiteral("providers.agenda.nap_from") << j("[720]") << j("[750]") << QStringLiteral("provider:agenda");
    QTest::newRow("51 providers.agenda.nap_to") << QStringLiteral("providers.agenda.nap_to") << j("[810]") << j("[840]") << QStringLiteral("provider:agenda");
    QTest::newRow("52 providers.clip.enabled") << QStringLiteral("providers.clip.enabled") << j("[true]") << j("[false]") << QStringLiteral("exists:clip");
    QTest::newRow("53 providers.aiquota.deepseek_key_file") << QStringLiteral("providers.aiquota.deepseek_key_file") << QJsonValue(QJsonValue::Undefined) << j("[\"/tmp/x\"]") << QStringLiteral("provider:aiquota");
    QTest::newRow("54 providers.aiquota.claude_dir") << QStringLiteral("providers.aiquota.claude_dir") << QJsonValue(QJsonValue::Undefined) << j("[\"/tmp/x\"]") << QStringLiteral("provider:aiquota");
    QTest::newRow("55 providers.aiquota.codex_dir") << QStringLiteral("providers.aiquota.codex_dir") << QJsonValue(QJsonValue::Undefined) << j("[\"/tmp/x\"]") << QStringLiteral("provider:aiquota");
    QTest::newRow("56 providers.aiquota.magpie_dir") << QStringLiteral("providers.aiquota.magpie_dir") << QJsonValue(QJsonValue::Undefined) << j("[\"/tmp/x\"]") << QStringLiteral("provider:aiquota");
    QTest::newRow("57 providers.aiquota.ccswitch_db") << QStringLiteral("providers.aiquota.ccswitch_db") << QJsonValue(QJsonValue::Undefined) << j("[\"/tmp/x\"]") << QStringLiteral("provider:aiquota");
    QTest::newRow("58 providers.aiquota.local") << QStringLiteral("providers.aiquota.local") << QJsonValue(QJsonValue::Undefined) << j("[false]") << QStringLiteral("provider:aiquota");
    QTest::newRow("59 providers.agenda.meeting_lead_min") << QStringLiteral("providers.agenda.meeting_lead_min") << j("[5]") << j("[15]") << QStringLiteral("provider:agenda");
    QTest::newRow("60 providers.agenda.caldav_url") << QStringLiteral("providers.agenda.caldav_url") << QJsonValue(QJsonValue::Undefined) << j("[\"https://dav.example/cal/\"]") << QStringLiteral("provider:agenda");
    QTest::newRow("61 providers.agenda.ics") << QStringLiteral("providers.agenda.ics") << QJsonValue(QJsonValue::Undefined) << j("[[\"/tmp/a.ics\"]]") << QStringLiteral("provider:agenda");
    QTest::newRow("62 providers.weather.auto_locate") << QStringLiteral("providers.weather.auto_locate") << j("[false]") << j("[true]") << QStringLiteral("provider:weather");
    QTest::newRow("63 providers.weather.city") << QStringLiteral("providers.weather.city") << QJsonValue(QJsonValue::Undefined) << j("[\"\\u676d\\u5dde\"]") << QStringLiteral("provider:weather");
    QTest::newRow("64 providers.weather.cities") << QStringLiteral("providers.weather.cities") << QJsonValue(QJsonValue::Undefined) << j("[[{\"name\": \"\\u676d\\u5dde\", \"lat\": 30.29, \"lon\": 120.16}]]") << QStringLiteral("provider:weather");
    QTest::newRow("65 messenger.rail") << QStringLiteral("messenger.rail") << j("[true]") << j("[false]") << QStringLiteral("prefs");
    QTest::newRow("66 messenger.edge_light") << QStringLiteral("messenger.edge_light") << j("[true]") << j("[false]") << QStringLiteral("prefs");
    QTest::newRow("67 messenger.exclude") << QStringLiteral("messenger.exclude") << QJsonValue(QJsonValue::Undefined) << j("[[\"org.kde.powerdevil\", \"org.qbittorrent.qBittorrent\"]]") << QStringLiteral("prefs");
}

void seed(const QString &path) {
    QFile f(path);
    if (f.open(QIODevice::WriteOnly))
        f.write(kQuiet);
}

} // namespace

class TstSettingsAudit : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;

private slots:
    void wiredLive_data() {
        QTest::addColumn<QString>("key");
        QTest::addColumn<QJsonValue>("before");
        QTest::addColumn<QJsonValue>("after");
        QTest::addColumn<QString>("kind");
        addRows();
    }

    void wiredLive() {
        QFETCH(QString, key);
        QFETCH(QJsonValue, before);
        QFETCH(QJsonValue, after);
        QFETCH(QString, kind);
        static int n = 0;
        const QString path = m_dir.filePath(QStringLiteral("c%1.json").arg(++n));
        seed(path);
        SettingsController c(path);
        c.launch = [](const QString &, const QStringList &) {}; // 开机启动: never run systemctl here
        if (kind == QLatin1String("exists:clip")) // 记录剪贴板 is on the 置物架 page: shown only while that page is on
            QVERIFY(c.setValue(QStringLiteral("pages.enabled.shelf"), true));
        if (!before.isUndefined())
            QVERIFY(c.setValue(key, qmlValue(before)));
        const Config prev = Config::load(path);
        const int rev = c.revision();

        // the control writes
        QVERIFY2(c.setValue(key, qmlValue(after)), qPrintable(key));
        QVERIFY(c.revision() > rev); // the window and IslandSurface's pref() re-read on revision
        const Config next = Config::load(path);
        QCOMPARE(QJsonValue::fromVariant(c.value(key)), after);

        const QString leaf = key.section(QLatin1Char('.'), -1);
        if (kind == QLatin1String("prefs") || kind == QLatin1String("autostart")) {
            // read through the controller (IslandSurface.prefs / this window): the value above is what it sees
            return;
        }
        if (kind.startsWith(QLatin1String("exists:"))) {
            const QString id = kind.mid(7);
            QCOMPARE(prev.enabled(id), true);
            QCOMPARE(next.enabled(id), false); // applyConfig removes the provider
            return;
        }
        if (kind.startsWith(QLatin1String("provider:"))) {
            const QString id = kind.mid(9);
            // applyConfig rebuilds a provider whose section changed, and the provider reads cfg.section(id)[leaf]
            QVERIFY(next.section(id) != prev.section(id));
            QCOMPARE(at(next.section(id), key.section(QLatin1Char('.'), 2)), after);
            return;
        }
        // the hub-side readers, applied the way ConfigWatcher applies a change (every provider here stays off)
        ProviderHub hub;
        applyConfig(&hub, prev, Config::fromJson(kQuiet));
        const QVariantMap general0 = hub.general();
        applyConfig(&hub, next, prev);
        if (kind == QLatin1String("general")) {
            QCOMPARE(QJsonValue::fromVariant(hub.general().value(key.section(QLatin1Char('.'), 1))), after);
            QVERIFY(hub.general() != general0);
        } else if (kind == QLatin1String("hover")) {
            QCOMPARE(hub.hoverSwitch(), after.toBool());
        } else if (kind == QLatin1String("shape")) {
            QCOMPARE(hub.islandShape(), after.toString());
        } else if (kind == QLatin1String("position")) {
            QCOMPARE(hub.position().value(leaf).toString(), after.toString());
        } else if (kind == QLatin1String("pages")) {
            QCOMPARE(hub.pagesEnabled().value(leaf), after.toVariant());
        } else if (kind == QLatin1String("order")) {
            QCOMPARE(QJsonArray::fromStringList(hub.pagesOrder()), after.toArray());
        } else if (kind == QLatin1String("shelf")) {
            QVERIFY(!prev.enabled(QStringLiteral("shelf")) && !prev.enabled(QStringLiteral("clip")));
            QVERIFY(next.enabled(QStringLiteral("shelf")) && next.enabled(QStringLiteral("clip")));
            QCOMPARE(hub.pagesEnabled().value(leaf), QVariant(true));
        } else {
            QFAIL(qPrintable(QStringLiteral("unknown kind ") + kind));
        }
    }

    // 不显示在消息栏的应用 opens pre-filled with the system's notifiers; an edited list (also an empty one) is kept as is
    void messengerExcludeDefault() {
        const QString path = m_dir.filePath(QStringLiteral("exclude.json"));
        seed(path);
        SettingsController c(path);
        const QStringList def = c.value(QStringLiteral("messenger.exclude")).toStringList();
        QCOMPARE(def, Config::defaultMessengerExclude());
        QVERIFY(def.contains(QStringLiteral("org.kde.powerdevil")));
        QVERIFY(!def.contains(QStringLiteral("wechat")));
        QVERIFY(c.setValue(QStringLiteral("messenger.exclude"), QVariantList{}));
        QCOMPARE(c.value(QStringLiteral("messenger.exclude")).toList().size(), 0);
        QVERIFY(c.setValue(QStringLiteral("messenger.rail"), false));
        QCOMPARE(c.value(QStringLiteral("messenger.rail")), QVariant(false)); // the other messenger.* keys as written
    }

    // 置物架 is off until turned on: no shelf / clip provider, and turning it on (or off) makes (removes) them live
    void shelfOffByDefaultAndLive() {
        const QString path = m_dir.filePath(QStringLiteral("shelf.json"));
        seed(path);
        const Config off = Config::load(path);
        QVERIFY(!off.pageEnabled(QStringLiteral("shelf")));
        QVERIFY(off.pageEnabled(QStringLiteral("music")));
        ProviderHub *hub = createHub(off, this);
        QVERIFY(!hub->provider(QStringLiteral("shelf")));
        QVERIFY(!hub->provider(QStringLiteral("clip")));

        SettingsController c(path);
        QVERIFY(c.setValue(QStringLiteral("pages.enabled"), QVariantMap{{QStringLiteral("shelf"), true}}));
        const Config on = Config::load(path);
        applyConfig(hub, on, off);
        QVERIFY(hub->provider(QStringLiteral("shelf")));
        QVERIFY(hub->provider(QStringLiteral("clip")));
        QPointer<Provider> shelf = hub->provider(QStringLiteral("shelf"));

        QVERIFY(c.setValue(QStringLiteral("pages.enabled.shelf"), false));
        applyConfig(hub, Config::load(path), on);
        QVERIFY(!shelf);
        QVERIFY(!hub->provider(QStringLiteral("clip")));
        QCOMPARE(hub->pagesEnabled().value(QStringLiteral("shelf")), QVariant(false));
        delete hub;
    }
};

QTEST_GUILESS_MAIN(TstSettingsAudit)
#include "tst_settings_audit.moc"
