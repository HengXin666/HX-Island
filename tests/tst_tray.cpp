// tray: item addresses, SNI pixmaps, GetAll properties, dbusmenu entries, the model and its backend calls, and the
// Plasma takeover scripts; no bus (the sandbox and CI have no dbus-daemon), so the bus side is covered by the
// parsers it feeds
#include <QCoreApplication>
#include <QFileInfo>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTest>

#include "core/app_lookup.h"
#include "core/tray_model.h"
#include "core/tray_parse.h"
#include "core/tray_plasma.h"

using namespace island;

namespace {

// Plasma's desktop scripting API as these scripts use it: panels() -> widgets(type), desktopById(), and per object
// readConfig / writeConfig / reloadConfig on the group named by currentConfigGroup. Each script gets fresh wrappers
// (config group back at the root), as in plasmashell. print() lands in `log`
const char *kFakePlasma = R"JS(
var log = [];
function print(s) { log.push(String(s)); }
function Obj(id, cfg) { this.id = id; this.cfg = cfg; this.currentConfigGroup = []; }
Obj.prototype.group = function () {
  var k = this.currentConfigGroup.join("/");
  if (!this.cfg[k]) this.cfg[k] = {};
  return this.cfg[k];
};
Obj.prototype.readConfig = function (k) { return this.group()[k]; };
Obj.prototype.writeConfig = function (k, v) { this.group()[k] = v; };
Obj.prototype.reloadConfig = function () {};
var desktops = {};
function desktopById(id) { var d = desktops[id]; if (d) d.currentConfigGroup = []; return d || null; }
var trays = [];
function panels() {
  return [{ widgets: function (t) {
    if (t !== "org.kde.plasma.systemtray") return [];
    trays.forEach(function (w) { w.currentConfigGroup = []; });
    return trays;
  } }];
}
function general(o) { var g = o.cfg["General"] || {}; return JSON.stringify([g.hiddenItems, g.shownItems, g.showAllItems, g.disabledStatusNotifiers]); }
)JS";

QString run(QJSEngine &js, const QString &script) {
    const QJSValue r = js.evaluate(script);
    if (r.isError())
        qWarning() << r.toString();
    return js.evaluate(QStringLiteral("log[log.length - 1]")).toString();
}

struct FakeBackend : TrayBackend {
    QStringList calls;
    TrayModel *model = nullptr;
    DbusMenuLayout layout;
    void click(const TrayItem &i, Click c, int x, int y) override {
        calls << QStringLiteral("click %1 %2 %3,%4").arg(i.id).arg(int(c)).arg(x).arg(y);
    }
    void scroll(const TrayItem &i, int d, const QString &o) override { calls << QStringLiteral("scroll %1 %2 %3").arg(i.id).arg(d).arg(o); }
    void openMenu(const TrayItem &i) override {
        calls << QStringLiteral("menu %1").arg(i.id);
        model->setMenu(i.key, layout);
    }
    void menuEvent(const TrayItem &i, int id) override { calls << QStringLiteral("event %1 %2").arg(i.id).arg(id); }
    void menuAboutToShow(const TrayItem &i, int id) override { calls << QStringLiteral("show %1 %2").arg(i.id).arg(id); }
    void menuClosed(const TrayItem &i) override { calls << QStringLiteral("closed %1").arg(i.id); }
};

DbusMenuLayout node(int id, QVariantMap props, QList<DbusMenuLayout> children = {}) {
    DbusMenuLayout n;
    n.id = id;
    n.props = std::move(props);
    n.children = std::move(children);
    return n;
}

TrayItem item(const QString &key, const QString &id) {
    TrayItem t;
    t.key = key;
    t.id = id;
    t.title = id;
    return t;
}

} // namespace

class TstTray : public QObject {
    Q_OBJECT
private slots:
    void splitsAddresses() {
        QCOMPARE(tray::splitAddress("org.kde.StatusNotifierItem-12-1/StatusNotifierItem"),
                 qMakePair(QString("org.kde.StatusNotifierItem-12-1"), QString("/StatusNotifierItem")));
        QCOMPARE(tray::splitAddress(":1.45/org/ayatana/NotificationItem/x"),
                 qMakePair(QString(":1.45"), QString("/org/ayatana/NotificationItem/x")));
        QCOMPARE(tray::splitAddress("org.kde.StatusNotifierItem-3-1").second, QString("/StatusNotifierItem"));
    }

    void convertsPixmapsFromNetworkOrder() {
        SniPixmap p{2, 1, QByteArray::fromHex("ff102030" "80ffffff")};
        const QImage img = tray::pixmapToImage(p);
        QCOMPARE(img.size(), QSize(2, 1));
        QCOMPARE(img.pixel(0, 0), qRgba(0x10, 0x20, 0x30, 0xff));
        QCOMPARE(qAlpha(img.pixel(1, 0)), 0x80);
        QVERIFY(tray::pixmapToImage(SniPixmap{2, 2, QByteArray(4, 0)}).isNull()); // short data
    }

    void picksTheBestPixmap() {
        const SniPixmapList list{{16, 16, QByteArray(16 * 16 * 4, 0)}, {48, 48, QByteArray(48 * 48 * 4, 0)},
                                 {32, 32, QByteArray(32 * 32 * 4, 0)}, {64, 64, QByteArray(3, 0)}};
        QCOMPARE(tray::bestPixmap(list, 22)->width, 32);
        QCOMPARE(tray::bestPixmap(list, 44)->width, 48);
        QCOMPARE(tray::bestPixmap(list, 100)->width, 48); // the broken 64 is skipped
        QVERIFY(!tray::bestPixmap({}, 22));
    }

    void paintsMonochromeIconsWhite() {
        // a Breeze-light symbolic glyph: #232629 strokes on transparent -> white strokes, same alpha
        QImage dark(4, 4, QImage::Format_ARGB32);
        dark.fill(Qt::transparent);
        dark.setPixel(1, 1, qRgba(0x23, 0x26, 0x29, 0xff));
        dark.setPixel(2, 2, qRgba(0x23, 0x26, 0x29, 0x80));
        const QImage w = tray::forBlackBackground(dark, false);
        QCOMPARE(w.pixel(1, 1), qRgba(255, 255, 255, 0xff));
        QCOMPARE(qAlpha(w.pixel(2, 2)), 0x80);
        QCOMPARE(qAlpha(w.pixel(0, 0)), 0);
        // a colour app icon stays as it is
        QImage colour(4, 4, QImage::Format_ARGB32);
        colour.fill(qRgba(0x20, 0x90, 0xe0, 0xff));
        QCOMPARE(tray::forBlackBackground(colour, false).pixel(0, 0), qRgba(0x20, 0x90, 0xe0, 0xff));
        // a mid grey glyph (hx-pxy's bars) would be lost on black too: white
        QImage grey(2, 2, QImage::Format_ARGB32);
        grey.fill(qRgba(0x80, 0x80, 0x80, 0xff));
        QCOMPARE(tray::forBlackBackground(grey, false).pixel(0, 0), qRgba(255, 255, 255, 0xff));
        // a near white glyph only changes when its name says it is symbolic
        QImage light(2, 2, QImage::Format_ARGB32);
        light.fill(qRgba(0xe0, 0xe0, 0xe0, 0xff));
        QCOMPARE(tray::forBlackBackground(light, false).pixel(0, 0), qRgba(0xe0, 0xe0, 0xe0, 0xff));
        QCOMPARE(tray::forBlackBackground(light, true).pixel(0, 0), qRgba(255, 255, 255, 0xff));
    }

    void drawsPixmapIconsAtDeviceSize() {
        // a 2x screen asks for 44 px: the 48 px pixmap is scaled to exactly 44, blue stays blue (no byte swap)
        QByteArray px;
        for (int i = 0; i < 48 * 48; ++i)
            px.append(QByteArray::fromHex("ff2060e0"));
        TrayModel m;
        TrayItem t = item("t1", "blue");
        t.iconPixmap = {{16, 16, QByteArray(16 * 16 * 4, 0)}, {48, 48, px}};
        m.upsert(t);
        const QImage img = m.icon("t1/0", 44);
        QCOMPARE(img.size(), QSize(44, 44));
        const QRgb c = img.pixel(22, 22);
        QVERIFY(qBlue(c) > 200 && qRed(c) < 60 && qAlpha(c) == 255);
        // an overlay badge lands in the bottom-right quarter
        QByteArray red;
        for (int i = 0; i < 22 * 22; ++i)
            red.append(QByteArray::fromHex("ffff0000"));
        t.overlayPixmap = {{22, 22, red}};
        m.upsert(t);
        const QImage withBadge = m.icon("t1/1", 44);
        QVERIFY(qRed(withBadge.pixel(40, 40)) > 200);
        QVERIFY(qBlue(withBadge.pixel(4, 4)) > 200);
    }

    void appliesItemProperties() {
        TrayItem t;
        SniToolTip tip{QString(), {}, "Telegram", "3 条<b>未读</b><br/>消息 &amp; 通知"};
        tray::applyProperties(t, {{"Id", "TelegramDesktop"}, {"Title", "Telegram"}, {"Status", "NeedsAttention"},
                                  {"IconName", "telegram-attention"}, {"Menu", "/MenuBar"}, {"ItemIsMenu", false},
                                  {"ToolTip", QVariant::fromValue(tip)},
                                  {"IconPixmap", QVariant::fromValue(SniPixmapList{{1, 1, QByteArray(4, 1)}})}});
        QCOMPARE(t.id, QString("TelegramDesktop"));
        QVERIFY(t.attention());
        QCOMPARE(t.menuPath, QString("/MenuBar"));
        QCOMPARE(t.iconPixmap.size(), 1);
        QCOMPARE(t.tooltipTitle, QString("Telegram"));
        QCOMPARE(t.tooltipText, QString("3 条未读\n消息 & 通知"));
        tray::applyProperties(t, {{"Status", "Active"}, {"Menu", "/"}});
        QVERIFY(!t.attention());
        QVERIFY(t.menuPath.isEmpty()); // "/" means no menu
        QCOMPARE(t.title, QString("Telegram")); // untouched keys stay
    }

    void buildsMenuEntries() {
        const DbusMenuLayout root = node(0, {}, {
            node(1, {{"type", "separator"}}), // leading separator dropped
            node(2, {{"label", "_Open"}, {"icon-name", "document-open"}, {"shortcut", "Control+o"}}),
            node(3, {{"label", "hidden"}, {"visible", false}}),
            node(4, {{"type", "separator"}}), node(5, {{"type", "separator"}}), // doubled separator collapses
            node(6, {{"label", "Mute"}, {"toggle-type", "checkmark"}, {"toggle-state", 1}}),
            node(7, {{"label", "Status"}, {"children-display", "submenu"}},
                 {node(71, {{"label", "Online"}, {"toggle-type", "radio"}, {"toggle-state", 0}})}),
            node(8, {{"label", "Later"}, {"children-display", "submenu"}}), // children arrive on AboutToShow
            node(9, {{"label", "Quit"}, {"enabled", false}}),
            node(10, {{"type", "separator"}})}); // trailing separator dropped
        const QVariantList e = tray::menuEntries(root, [](int id, const QVariantMap &p) {
            return p.contains("icon-name") ? QString("icon:%1").arg(id) : QString();
        });
        QCOMPARE(e.size(), 6);
        QCOMPARE(e[0].toMap().value("label").toString(), QString("_Open")); // MenuPopup drops the mnemonic
        QCOMPARE(e[0].toMap().value("shortcut").toString(), QString("Ctrl+O"));
        QCOMPARE(e[0].toMap().value("iconSource").toString(), QString("icon:2"));
        QVERIFY(e[1].toMap().value("separator").toBool());
        QCOMPARE(e[2].toMap().value("toggle").toString(), QString("checkmark"));
        QVERIFY(e[2].toMap().value("checked").toBool());
        QCOMPARE(e[3].toMap().value("children").toList().size(), 1);
        QVERIFY(e[4].toMap().contains("children"));
        QCOMPARE(e[4].toMap().value("children").toList().size(), 0);
        QVERIFY(!e[5].toMap().value("enabled").toBool());
    }

    void modelRowsAndPins() {
        TrayModel m;
        QSignalSpy pins(&m, &TrayModel::pinnedChanged);
        m.setPinnedIds({"steam"});
        m.upsert(item("t1", "telegram"));
        m.upsert(item("t2", "steam"));
        QCOMPARE(m.count(), 2);
        QCOMPARE(m.pinned().size(), 1);
        QCOMPARE(m.pinned().first().toMap().value("key").toString(), QString("t2"));
        TrayItem again = item("t2", "steam");
        again.iconName = "steam"; // not installed here: the app's icon draws
        again.appIcon = QStringLiteral(ISLAND_TEST_ICON);
        m.upsert(again);
        QCOMPARE(m.count(), 2);
        QCOMPARE(m.find("t2")->revision, 1);
        QCOMPARE(m.data(m.index(1), TrayModel::IconSourceRole).toString(), QString("image://tray/t2/1"));
        QVERIFY(m.data(m.index(0), TrayModel::IconSourceRole).toString().isEmpty()); // nothing to draw
        m.remove("t2");
        QCOMPARE(m.count(), 1);
        QVERIFY(m.pinned().isEmpty());
        QVERIFY(pins.count() >= 3);
    }

    void routesClicksAndMenus() {
        TrayModel m;
        FakeBackend b;
        b.model = &m;
        b.layout = node(0, {}, {node(5, {{"label", "Quit"}})});
        m.setBackend(&b);
        TrayItem plain = item("t1", "plain");
        TrayItem withMenu = item("t2", "menu");
        withMenu.menuPath = "/MenuBar";
        TrayItem menuOnly = withMenu;
        menuOnly.key = "t3";
        menuOnly.id = "menuonly";
        menuOnly.itemIsMenu = true;
        m.upsert(plain);
        m.upsert(withMenu);
        m.upsert(menuOnly);
        m.activate("t1", 10, 20);
        m.secondaryActivate("t1", 1, 2);
        m.contextMenu("t1", 3, 4);  // no dbusmenu: the app's own ContextMenu
        m.scroll("t1", -120, "vertical");
        m.activate("t3", 0, 0);     // ItemIsMenu: left click opens the menu
        QCOMPARE(m.menuKey(), QString("t3"));
        m.contextMenu("t2", 0, 0);
        QCOMPARE(m.menuKey(), QString("t2"));
        QCOMPARE(m.menu().size(), 1);
        m.menuAboutToShow(5);
        m.menuEvent(5);
        m.closeMenu();
        QVERIFY(m.menu().isEmpty());
        QCOMPARE(b.calls, QStringList({"click plain 0 10,20", "click plain 1 1,2", "click plain 2 3,4",
                                       "scroll plain -120 vertical", "menu menuonly", "menu menu", "show menu 5",
                                       "event menu 5", "closed menu"}));
    }

    void plasmaScripts() {
        const QString hide = plasma::hideScript({"TelegramDesktop", "steam"}, {"steam"});
        QVERIFY(hide.contains(R"(var ids = ["TelegramDesktop","steam"];)"));
        QVERIFY(hide.contains(R"(var keep = ["steam"];)"));
        QVERIFY(hide.contains("org.kde.plasma.systemtray"));
        QVERIFY(hide.contains("SystrayContainmentId"));
        QVERIFY(hide.contains(R"(writeConfig("hiddenItems")"));
        QVERIFY(hide.contains(R"(writeConfig("disabledStatusNotifiers")"));
        QVERIFY(plasma::backupScript().contains("print(JSON.stringify(out))"));
        const QByteArray backup = R"([{"containment":42,"hiddenItems":["a"],"shownItems":[],"showAllItems":"false"}])";
        const QString restore = plasma::restoreScript(backup);
        QVERIFY(restore.contains(R"("containment":42)"));
        QVERIFY(plasma::restoreScript("{}").isEmpty());
        QVERIFY(plasma::restoreScript(R"([{"x":1}])").isEmpty());
        QVERIFY(plasma::backupPath().endsWith("/hx-island/plasma-tray-backup.json"));
    }

    // Plasma 6.8: the tray applet keeps hiddenItems in its own General group (no SystrayContainmentId); older Plasma
    // keeps them in an inner containment the applet names by SystrayContainmentId. Both are hidden (disabled, so
    // Plasma 6.4+ shows them nowhere, and hidden for older Plasma), then restored, the user's disabled list included
    void plasmaTakeoverBothLayouts() {
        QJSEngine js;
        js.evaluate(QString::fromLatin1(kFakePlasma));
        js.evaluate(QStringLiteral(R"JS(
var applet = new Obj(137, { "General": { hiddenItems: "Fcitx5 Tray Window", knownItems: "org.kde.plasma.volume",
                                         disabledStatusNotifiers: "Discover" } });
var old = new Obj(10, { "": { SystrayContainmentId: "11" } });
desktops[11] = new Obj(11, { "General": { hiddenItems: ["x"], shownItems: ["steam", "TelegramDesktop"], showAllItems: true } });
trays = [applet, old];
)JS"));
        const QString backup = run(js, plasma::backupScript());
        const QJsonArray saved = QJsonDocument::fromJson(backup.toUtf8()).array();
        QCOMPARE(saved.size(), 2);
        QCOMPARE(saved[0].toObject().value("containment").toInt(), 137);
        QCOMPARE(saved[0].toObject().value("hiddenItems").toArray(), QJsonArray({"Fcitx5 Tray Window"}));
        QCOMPARE(saved[1].toObject().value("containment").toInt(), 11);
        QCOMPARE(saved[1].toObject().value("shownItems").toArray(), QJsonArray({"steam", "TelegramDesktop"}));
        QCOMPARE(saved[1].toObject().value("showAllItems").toString(), QStringLiteral("true"));
        QCOMPARE(saved[0].toObject().value("disabledStatusNotifiers").toArray(), QJsonArray({"Discover"}));
        QCOMPARE(saved[1].toObject().value("disabledStatusNotifiers").toArray(), QJsonArray());

        QCOMPARE(run(js, plasma::hideScript({"TelegramDesktop", "steam"}, {"steam"})), QStringLiteral("2"));
        QCOMPARE(js.evaluate("general(applet)").toString(), QStringLiteral(R"([["Fcitx5 Tray Window","TelegramDesktop"],[],false,["Discover","TelegramDesktop"]])"));
        QCOMPARE(js.evaluate("general(desktops[11])").toString(), QStringLiteral(R"([["x","TelegramDesktop"],["steam"],false,["TelegramDesktop"]])"));
        QVERIFY(js.evaluate("old.cfg.General === undefined").toBool());

        QCOMPARE(run(js, plasma::restoreScript(backup.toUtf8())), QStringLiteral("2"));
        QCOMPARE(js.evaluate("general(applet)").toString(), QStringLiteral(R"([["Fcitx5 Tray Window"],[],false,["Discover"]])"));
        QCOMPARE(js.evaluate("general(desktops[11])").toString(), QStringLiteral(R"([["x"],["steam","TelegramDesktop"],true,[]])"));
        QCOMPARE(js.evaluate("applet.cfg.General.knownItems").toString(), QStringLiteral("org.kde.plasma.volume"));
    }

    // a backup written before disabled lists were saved: hide completes it with the list Plasma has now (still the
    // user's own), so restore gives that list back; restoring it as it was leaves the list alone
    void plasmaOldBackupGetsTheDisabledList() {
        const QByteArray old = R"([{"containment":137,"hiddenItems":["Fcitx5 Tray Window"],"shownItems":[],"showAllItems":""}])";
        const QByteArray live = R"([{"containment":137,"hiddenItems":[],"shownItems":[],"showAllItems":"","disabledStatusNotifiers":["Discover"]}])";
        const QByteArray done = plasma::withDisabled(old, live);
        QCOMPARE(QJsonDocument::fromJson(done).array()[0].toObject().value("disabledStatusNotifiers").toArray(), QJsonArray({"Discover"}));
        QCOMPARE(QJsonDocument::fromJson(done).array()[0].toObject().value("hiddenItems").toArray(), QJsonArray({"Fcitx5 Tray Window"}));
        QCOMPARE(plasma::withDisabled(done, R"([{"containment":137,"disabledStatusNotifiers":["x"]}])"), done);
        QCOMPARE(QJsonDocument::fromJson(plasma::withDisabled(old, "[]")).array()[0].toObject().value("disabledStatusNotifiers").toArray(), QJsonArray());

        QJSEngine js;
        js.evaluate(QString::fromLatin1(kFakePlasma));
        js.evaluate(QStringLiteral(R"JS(
var applet = new Obj(137, { "General": { hiddenItems: ["steam"], disabledStatusNotifiers: ["steam"] } });
trays = [applet];
)JS"));
        QCOMPARE(run(js, plasma::restoreScript(old)), QStringLiteral("1"));
        QCOMPARE(js.evaluate("general(applet)").toString(), QStringLiteral(R"([["Fcitx5 Tray Window"],[],false,["steam"]])"));
        QCOMPARE(run(js, plasma::restoreScript(done)), QStringLiteral("1"));
        QCOMPARE(js.evaluate("general(applet)").toString(), QStringLiteral(R"([["Fcitx5 Tray Window"],[],false,["Discover"]])"));
    }

    // with no system tray the backup is an empty array, which is not a backup: nothing to restore from it
    void plasmaEmptyBackupIsNotABackup() {
        QJSEngine js;
        js.evaluate(QString::fromLatin1(kFakePlasma));
        const QString backup = run(js, plasma::backupScript());
        QCOMPARE(backup, QStringLiteral("[]"));
        QVERIFY(plasma::restoreScript(backup.toUtf8()).isEmpty());
        QCOMPARE(run(js, plasma::hideScript({"steam"})), QStringLiteral("0"));
    }

    // what hovering an item names it (#36), as the owner's real tray had them: its Title, unless that only repeats
    // the Id; else its ToolTip's title; else its app's desktop entry Name; else its process; else its Id. Never empty
    void namesEveryItem() {
        TrayItem rog; // Title of its own
        rog.id = QStringLiteral("ROG Control Center");
        rog.title = QStringLiteral("ROG: gpu mode = Ultimate");
        rog.appName = QStringLiteral("ROG 控制中心");
        QCOMPARE(rog.name(), rog.title);
        QCOMPARE(rog.hoverText(), QStringLiteral("ROG: gpu mode = Ultimate\nROG 控制中心"));

        TrayItem magpie; // no Title: the ToolTip's title
        magpie.id = QStringLiteral("magpie");
        magpie.tooltipTitle = QStringLiteral("magpie");
        magpie.tooltipText = QStringLiteral("今天 1830 万 token");
        magpie.program = QStringLiteral("magpie-linux-amd64");
        QCOMPARE(magpie.name(), QStringLiteral("magpie"));
        QCOMPARE(magpie.hoverText(), QStringLiteral("magpie\n今天 1830 万 token"));

        TrayItem pxy; // a Title that is only the Id gives way to the ToolTip's title
        pxy.id = pxy.title = QStringLiteral("hx-pxy-client");
        pxy.tooltipTitle = QStringLiteral("HX-Pxy · 规则模式");
        QCOMPARE(pxy.name(), QStringLiteral("HX-Pxy · 规则模式"));

        TrayItem chrome; // nothing but an Id: the process, then its app, beat an internal Id
        chrome.id = QStringLiteral("chrome_status_icon_1");
        QCOMPARE(chrome.name(), QStringLiteral("chrome_status_icon_1"));
        chrome.program = QStringLiteral("chrome");
        QCOMPARE(chrome.name(), QStringLiteral("chrome"));
        chrome.appName = QStringLiteral("Google Chrome");
        QCOMPARE(chrome.name(), QStringLiteral("Google Chrome"));
        QCOMPARE(chrome.initial(), QStringLiteral("G"));

        TrayItem bare; // the bus told nothing yet
        QVERIFY(!bare.name().isEmpty());
        QVERIFY(!bare.hoverText().isEmpty());

        TrayModel m;
        rog.key = QStringLiteral("t9");
        m.upsert(rog);
        QCOMPARE(m.data(m.index(0), TrayModel::NameRole).toString(), rog.title);
        QCOMPARE(m.data(m.index(0), TrayModel::TooltipRole).toString(), rog.hoverText());
    }

    // the process name of an item's owner when no desktop entry names it: its AppImage, else its executable
    void namesTheProcess() {
        QCOMPARE(appImageName(QStringLiteral("/home/hx/Apps/HX-Pxy-0.3.18-x86_64.AppImage")), QStringLiteral("HX-Pxy"));
        QCOMPARE(appImageName(QStringLiteral("QQ_3.2.23_260108_x86_64_01.AppImage")), QStringLiteral("QQ"));
        QCOMPARE(appImageMountName(QStringLiteral("/tmp/.mount_HX-PxyAhJaPD/usr/bin/x")), QStringLiteral("HX-Pxy"));
        QVERIFY(appImageMountName(QStringLiteral("/usr/bin/botark")).isEmpty());
        const AppInfo self = appForProcess(QCoreApplication::applicationPid(), QString());
        QCOMPARE(self.program, QFileInfo(QCoreApplication::applicationFilePath()).fileName());
    }

    void findsTheAppOfAProcess() {
        const QString zh = QStringLiteral("zh_CN");
        const QList<DesktopEntry> entries{
            parseDesktopEntry(QStringLiteral("botark"), "[Desktop Entry]\nName=BotArk\nIcon=botark\nExec=/opt/BotArk/botark %U\n", zh),
            parseDesktopEntry(QStringLiteral("rog-control-center"),
                              "[Desktop Entry]\nName=ROG Control Center\nName[zh_CN]=ROG 控制中心\nExec=rog-control-center\nIcon=rog-control-center\n[Desktop Action x]\nName=Other\n", zh),
            parseDesktopEntry(QStringLiteral("org.kde.discover.notifier"),
                              "[Desktop Entry]\nName=Discover\nName[zh]=发现\nExec=env A=1 DiscoverNotifier\nIcon=plasmadiscover\n", zh),
            parseDesktopEntry(QStringLiteral("magpie"), "[Desktop Entry]\nName=Magpie\nIcon=magpie\nExec=magpie-linux-amd64\n", zh)};
        QCOMPARE(appFromEntries(entries, {"botark"}), (AppInfo{"BotArk", "botark", {}}));
        QCOMPARE(appFromEntries(entries, {"rog-control-center"}).name, QStringLiteral("ROG 控制中心"));
        QCOMPARE(appFromEntries(entries, {"DiscoverNotifier"}).name, QStringLiteral("发现"));
        QCOMPARE(appFromEntries(entries, {"nothing", "magpie"}).icon, QStringLiteral("magpie"));
        QVERIFY(appFromEntries(entries, {"plasmashell"}).name.isEmpty());
    }

    // an item whose own icon draws nothing shows its app's icon
    void fallsBackToTheAppIcon() {
        TrayModel m;
        TrayItem t = item("t1", "noicon");
        t.iconName.clear();
        t.iconPixmap.clear();
        m.upsert(t);
        QCOMPARE(m.data(m.index(0), TrayModel::IconSourceRole).toString(), QString());
        t.appIcon = QStringLiteral(ISLAND_TEST_ICON);
        m.upsert(t);
        QVERIFY(!m.data(m.index(0), TrayModel::IconSourceRole).toString().isEmpty());
        QVERIFY(!m.icon("t1/1", 22).isNull());
    }
};

QTEST_MAIN(TstTray) // QIcon (the app icon fallback) draws only in a GUI app
#include "tst_tray.moc"
