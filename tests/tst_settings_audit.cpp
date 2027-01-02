// Every control of the settings window, end to end (docs/settings-audit.md is the same table): the control's write
// goes through SettingsController into config.json, then the reader the island uses sees the new value live —
// the hub property applyConfig sets, the provider made / removed / rebuilt because its config section changed, or
// the value IslandSurface reads from the controller (pref()). A key no reader sees is not in the window at all.
// The rows come from the audit table (tst_settings_audit_rows.inc).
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
#include "tst_settings_audit_rows.inc"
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
