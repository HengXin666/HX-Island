// HX 应用 (岛仔's 工作台 slot): the owner's HX apps' cards go to it, not to 专注 / 健康 / 系统性能 alone; the page has
// content while at least one HX app runs; C++ (page_registry.cpp) and QML (island.js) route the same way.
#include <QFile>
#include <QJSEngine>
#include <QtTest>

#include "ui/page_registry.h"

using namespace island;

namespace {

QVariantMap card(const QString &id, const QString &provider, const QString &kind, QVariantMap extra = {}) {
    extra.insert(QStringLiteral("id"), id);
    extra.insert(QStringLiteral("provider"), provider);
    extra.insert(QStringLiteral("kind"), kind);
    return extra;
}

// HX-IDM's own cards (HX-IDM src/island/cards.cpp): a download in progress is kind "progress"
QVariantMap idmActive() {
    return card("dbus:hxidm/active", "dbus:hxidm", "progress",
                {{"title", "HX-IDM 下载中 2 个"}, {"value", "↓ 12.4 MB/s  ↑ 0 B/s"}, {"progress", 0.62}, {"active", true}});
}
QVariantMap idmFailed() { return card("dbus:hxidm/failed", "dbus:hxidm", "reminder", {{"urgency", 2}}); }
QVariantMap tokei() { return card("dbus:tokei/today", "dbus:tokei", "stat", {{"title", "今日"}, {"value", "6 小时 22 分"}}); }
QVariantMap pxy() { return card("pxy/main", "pxy", "toggle", {{"subtitle", "香港 02 · 38 ms"}, {"active", true}}); }
QVariantMap hako() { return card("hako/backup", "hako", "stat"); }
QVariantMap hakoCapture() { return card("hako/capture", "hako", "progress", {{"progress", 0.4}, {"active", true}}); }
QVariantMap webx() { return card("webx/services", "webx", "stat"); }
QVariantMap webxReminder() { return card("webx/reminder/water", "webx", "reminder", {{"urgency", 3}}); }
QVariantMap top() { return card("top/system", "top", "stat", {{"detail", QVariantMap{{"cpu", 12}, {"problems", 2}}}}); }
QVariantMap focusRun() { return card("agenda/focus", "agenda", "focus", {{"active", true}}); }

} // namespace

class TstHxApps : public QObject {
    Q_OBJECT
    QJSEngine js;
    QJSValue fn(const char *name) { return js.globalObject().property(QString::fromLatin1(name)); }
    // island.js daozaiIndex -> the page key (daozaiPages[i].key), "" for cards with no page
    QString jsPage(const QVariantMap &c) {
        const int i = fn("daozaiIndex").call({js.toScriptValue(c)}).toInt();
        const QJSValue keys = fn("pageKeys_").call();
        return i < keys.property("length").toInt() ? keys.property(quint32(i)).toString() : QString();
    }

private slots:
    void initTestCase() {
        QFile f(QStringLiteral(ISLAND_JS));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString src = QString::fromUtf8(f.readAll()).replace(QStringLiteral(".pragma library"), QString())
                            + QStringLiteral("\nfunction pageKeys_() { return daozaiPages.map(p => p.key) }\n");
        const QJSValue r = js.evaluate(src, f.fileName());
        QVERIFY2(!r.isError(), qPrintable(r.toString()));
    }

    void hxAppCardsGoToHxApps_data() {
        QTest::addColumn<QVariantMap>("card");
        QTest::addColumn<QString>("page");
        QTest::newRow("idm download is not a focus timer") << idmActive() << "hx-apps";
        QTest::newRow("idm failure is not a health reminder") << idmFailed() << "hx-apps";
        QTest::newRow("tokei") << tokei() << "hx-apps";
        QTest::newRow("pxy (had no page)") << pxy() << "hx-apps";
        QTest::newRow("hako") << hako() << "hx-apps";
        QTest::newRow("hako backup progress") << hakoCapture() << "hx-apps";
        QTest::newRow("webx") << webx() << "hx-apps";
        QTest::newRow("webx water reminder stays on health") << webxReminder() << "health";
        QTest::newRow("hx-top keeps its performance overview") << top() << "performance";
        QTest::newRow("a real focus run stays on focus") << focusRun() << "focus";
    }
    void hxAppCardsGoToHxApps() {
        QFETCH(QVariantMap, card);
        QFETCH(QString, page);
        QCOMPARE(pageOfCard(card), page);
        QCOMPARE(jsPage(card), page); // island.js daozaiIndex says the same
    }

    void hasContentWhileAnHxAppRuns() {
        QVERIFY(contentPages({}).isEmpty());
        QVERIFY(contentPages({webxReminder()}) == QSet<QString>({"health"})); // a reminder is not webx running
        QVERIFY(contentPages({idmActive()}) == QSet<QString>({"hx-apps"}));
        // HX-Top alone: HX 应用 shows it and it keeps 系统性能's content (that page itself is off by default)
        QVERIFY(contentPages({top()}) == (QSet<QString>{"hx-apps", "performance"}));
        QVERIFY(!visiblePages({top()}, {}, {}).contains("performance"));
        // HX 应用 shows (its empty state) with no HX app running; turned off it never does (#174)
        QVERIFY(visiblePages({}, {}, {}).contains("hx-apps"));
        QVERIFY(!visiblePages({idmActive()}, {{"hx-apps", false}}, {}).contains("hx-apps"));
    }

    void firstInTheDefaultOrderLikeTheWorkbench() {
        QCOMPARE(pageOrder({}).first(), "hx-apps"); // daozai model.rs:575 page_order [12, 0, ...]
        QCOMPARE(pageOrder({}).at(1), "music");
        QCOMPARE(fn("pagePos").call({12, QJSValue::NullValue}).toInt(), 0);
        QCOMPARE(fn("pagePos").call({0, QJSValue::NullValue}).toInt(), 1);
    }

    void rowsListEveryRunningAppOnceInOrder() {
        const QVariantList cards{top(), webxReminder(), idmActive(), idmFailed(), pxy(), card("mpris/a", "mpris", "media")};
        const QJSValue rows = fn("hxAppRows").call({js.toScriptValue(cards)});
        QCOMPARE(rows.property("length").toInt(), 3);
        QCOMPARE(rows.property(0).property("app").property("key").toString(), "pxy");
        QCOMPARE(rows.property(1).property("app").property("key").toString(), "idm");
        QCOMPARE(rows.property(1).property("cards").property("length").toInt(), 2);
        QCOMPARE(rows.property(2).property("app").property("key").toString(), "top");
        // each row carries the app's own icon from the owner's icon theme (HX-Home wiki/shared/app-icons.md)
        QCOMPARE(rows.property(2).property("app").property("icon").toString(), "com.hengxin666.HXTop");
        for (const QVariant &c : cards)
            QCOMPARE(hxAppOf(c.toMap()).isEmpty(), fn("hxAppOf").call({js.toScriptValue(c.toMap())}).isNull());
    }
};

QTEST_GUILESS_MAIN(TstHxApps)
#include "tst_hx_apps.moc"
