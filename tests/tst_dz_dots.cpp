// The expanded island's page dots against the page ring: qml/island.js pageRing is the one list the pager, the arrows,
// the wheel and the dots walk (ExpandedView), qml/dzdots.js lays the dots out and springs them as 岛仔 does (daozai
// src/app.rs:1403, 2913, 6246-6330) and opens the dock under the pointer. One dot per visible page, dot i is page i,
// a page turn moves exactly one dot, the hover dwell is 岛仔's (src/hover_navigation.rs tests, ported).
#include <QFile>
#include <QJSEngine>
#include <QtTest>

class TstDzDots : public QObject {
    Q_OBJECT
    QJSEngine js;
    QJSValue fn(const char *name) { return js.globalObject().property(QString::fromLatin1(name)); }
    QJSValue call(const char *name, const QJSValueList &args) {
        const QJSValue r = fn(name).call(args);
        if (r.isError())
            qWarning() << name << r.toString();
        return r;
    }
    bool load(const char *path, const QString &tail = QString()) {
        QFile f(QString::fromUtf8(path));
        if (!f.open(QIODevice::ReadOnly))
            return false;
        const QString src = QString::fromUtf8(f.readAll()).replace(QStringLiteral(".pragma library"), QString()) + tail;
        const QJSValue r = js.evaluate(src, f.fileName());
        if (r.isError())
            qWarning() << r.toString();
        return !r.isError();
    }
    QJSValue obj(const char *src) { return js.evaluate(QStringLiteral("(") + QString::fromUtf8(src) + QStringLiteral(")")); }
    // the pager's ids as IslandSurface feeds them: pagerEntries over the cards, plus the tray drawer
    QStringList pagerIds(const char *cards, const char *enabled, const char *order, bool tray) {
        const QJSValue e = call("pagerEntries", {obj(cards), obj("{}"), obj("[]"), obj(enabled), obj(order)});
        QStringList ids;
        for (int i = 0; i < e.property("length").toInt(); ++i)
            ids << e.property(quint32(i)).property("id").toString();
        if (tray)
            ids << QStringLiteral("tray");
        return ids;
    }
    QStringList ring(const QStringList &ids, const char *cardById, const char *enabled, const char *order) {
        return call("pageRing", {js.toScriptValue(ids), obj(cardById), obj(enabled), obj(order)}).toVariant().toStringList();
    }
    // daozaiPages is a script const: initTestCase hands it out as allPages. Without a PageRegistry (these tests) HX 应用
    // has no card-less page of its own (island.js pagerEntries, #111)
    int visiblePages(const char *enabled) {
        return js.evaluate(QStringLiteral("allPages.filter((p, i) => pageOn(i, ") + QString::fromUtf8(enabled)
                           + QStringLiteral(") && i !== hxAppsSlot).length")).toInt();
    }

private slots:
    void initTestCase() {
        QVERIFY(load(ISLAND_JS, QStringLiteral("\n;this.allPages = daozaiPages; this.hxAppsSlot = hxAppsSlot;")));
        QVERIFY(load(DZDOTS_JS));
        QVERIFY(load(DZANIM_JS)); // 岛仔's Spring, the one the dots step
        QVERIFY(fn("pageRing").isCallable());
        QVERIFY(fn("dockLayout").isCallable());
    }

    // as many dots as pages: every visible page once, the tray drawer once, the pages turned off never
    void countIsVisiblePages_data() {
        QTest::addColumn<QByteArray>("enabled");
        QTest::addColumn<bool>("tray");
        QTest::newRow("defaults") << QByteArray("null") << false;
        QTest::newRow("defaults+tray") << QByteArray("null") << true;
        QTest::newRow("weather+mail off") << QByteArray("{\"weather\":false,\"mail\":false}") << false;
        QTest::newRow("performance on") << QByteArray("{\"performance\":true}") << true;
    }
    void countIsVisiblePages() {
        QFETCH(QByteArray, enabled);
        QFETCH(bool, tray);
        const QStringList ids = pagerIds("[]", enabled.constData(), "null", tray);
        const QStringList r = ring(ids, "{}", enabled.constData(), "null");
        QCOMPARE(r.size(), visiblePages(enabled.constData()) + (tray ? 1 : 0));
        QCOMPARE(QSet<QString>(r.begin(), r.end()).size(), r.size()); // no page twice
    }

    // lane e1's filter: only the pages PageRegistry.visiblePages lists (on AND with something to show) get a dot, and
    // the island on a page that just vanished lands on the nearest one left
    void onlyVisiblePages() {
        const char *visible = "['music','calendar','weather']";
        const QJSValue e = call("pagerEntries", {obj("[]"), obj("{}"), obj("[]"), obj("null"), obj("null"), obj(visible)});
        QStringList ids;
        for (int i = 0; i < e.property("length").toInt(); ++i)
            ids << e.property(quint32(i)).property("id").toString();
        ids << QStringLiteral("dz:mail") << QStringLiteral("tray"); // a page the pager still holds (locked while open)
        const QStringList r = call("pageRing", {js.toScriptValue(ids), obj("{}"), obj("null"), obj("null"), obj(visible)}).toVariant().toStringList();
        QCOMPARE(r, (QStringList{"dz:music", "dz:calendar", "dz:weather", "tray"}));
        // 邮箱 (slot 5) is gone: nearest in the order is 日程 (slot 7 is 2 away from 5, 音乐 0 is 5 away)
        QCOMPARE(call("ringIndex", {js.toScriptValue(r), QStringLiteral("dz:mail"), obj("{}"), obj("null")}).toInt(), 1);
    }

    // several cards on one page are ONE dot: two players on 音乐, the inbox and a code on 邮箱
    void cardsOfOnePageAreOneDot() {
        const char *cards = "[{id:'mpris/a',kind:'media'},{id:'mpris/b',kind:'media'},"
                            "{id:'otp/1',kind:'otp',provider:'otp'},{id:'notify/x',kind:'notify',provider:'notify'}]";
        const char *byId = "{'mpris/a':{id:'mpris/a',kind:'media'},'mpris/b':{id:'mpris/b',kind:'media'},"
                           "'otp/1':{id:'otp/1',kind:'otp',provider:'otp'},'notify/x':{id:'notify/x',kind:'notify',provider:'notify'}}";
        const QStringList r = ring(pagerIds(cards, "null", "null", false), byId, "null", "null");
        QCOMPARE(r.size(), visiblePages("null"));
        // the secondary card of a page shows that page's dot
        const int music = r.indexOf(QStringLiteral("mpris/a"));
        QVERIFY(music >= 0);
        QCOMPARE(call("ringIndex", {js.toScriptValue(r), QStringLiteral("mpris/b"), obj(byId)}).toInt(), music);
    }

    // dot i is page i: index of each ring entry is its own position, and the faces follow the page order
    void indexMapping() {
        const char *order = "['weather','music','calendar']";
        const QStringList r = ring(pagerIds("[]", "null", order, true), "{}", "null", order);
        QCOMPARE(r.value(0), QStringLiteral("dz:weather"));
        QCOMPARE(r.value(1), QStringLiteral("dz:music"));
        QCOMPARE(r.value(2), QStringLiteral("dz:calendar"));
        QCOMPARE(r.last(), QStringLiteral("tray"));
        for (int i = 0; i < r.size(); ++i) {
            QCOMPARE(call("ringIndex", {js.toScriptValue(r), r[i], obj("{}")}).toInt(), i);
            const QJSValue face = call("pageFace", {r[i], QJSValue(QJSValue::NullValue)});
            QCOMPARE(face.property("id").toString(), r[i]);
            QVERIFY(!face.property("name").toString().isEmpty());
            QVERIFY(face.property("icon").toString().startsWith(QStringLiteral("dz:")) || !face.property("icon").toString().isEmpty());
        }
        QCOMPARE(call("pageFace", {QStringLiteral("dz:weather"), QJSValue(QJSValue::NullValue)}).property("name").toString(), QStringLiteral("天气"));
    }

    // a page turn moves exactly one dot, either way, wrapping at the ends; a big wheel delta is still one
    void stepIsOne() {
        for (int n = 1; n <= 13; ++n)
            for (int i = 0; i < n; ++i) {
                QCOMPARE(call("ringStep", {n, i, 1}).toInt(), (i + 1) % n);
                QCOMPARE(call("ringStep", {n, i, -1}).toInt(), (i - 1 + n) % n);
                QCOMPARE(call("ringStep", {n, i, 5}).toInt(), (i + 1) % n);
            }
    }

    // 岛仔's dot spring: 4 -> 16 with k 380, ζ 0.86 settles in ~0.4 s with a small overshoot, never a jump
    void dotSpring() {
        QJSValue s = js.evaluate(QStringLiteral("({pos:4,vel:0,target:16,k:DOT_K,c:damping(DOT_K,DOT_ZETA)})"));
        double peak = 4, prev = 4;
        for (int f = 0; f < 60; ++f) { // 1 s at 60 Hz
            call("step", {s, 1.0 / 60});
            const double p = s.property("pos").toNumber();
            QVERIFY2(p - prev < 3.0, "one frame moves the dot < 3 px");
            peak = qMax(peak, p);
            prev = p;
        }
        QVERIFY(qAbs(prev - 16) < 0.01);
        QVERIFY(peak < 16.2);
        QCOMPARE(fn("DOT_K").toNumber(), 380.0);
        QCOMPARE(fn("DOT_ZETA").toNumber(), 0.86);
        QCOMPARE(call("dotTarget", {2, 2}).toInt(), 16);
        QCOMPARE(call("dotTarget", {1, 2}).toInt(), 4);
    }

    // the row: widths + gap 4, centred (daozai src/app.rs:6262): 3 pages, the middle one shown = 4+16+4 + 2·4 = 32
    void dotsRow() {
        const QJSValue l = call("dotsLayout", {obj("[4,16,4]"), 419});
        QCOMPARE(l.property("total").toNumber(), 32.0);
        QCOMPARE(l.property("x").property(0).toNumber(), (419 - 32) / 2.0);
        QCOMPARE(call("dotHit", {l, (419 - 32) / 2.0 + 4 + 4 + 8}).toInt(), 1);
        QCOMPARE(call("dotHit", {l, 10}).toInt(), -1);
    }

    // the dock's fisheye: the icon under the cursor is 1 + A, its neighbours smaller, symmetric, no cursor = flat
    void fisheye() {
        const int n = 9;
        const QJSValue flat = call("dockLayout", {n, 419, QJSValue(QJSValue::NullValue)});
        QCOMPARE(flat.property("total").toNumber(), n * 24.0);
        const double c4 = flat.property("c").property(4).toNumber();
        QCOMPARE(c4, 419 / 2.0);
        const QJSValue l = call("dockLayout", {n, 419, c4});
        const double a = fn("DOCK_A").toNumber();
        QVERIFY(qAbs(l.property("k").property(4).toNumber() - (1 + a)) < 1e-9);
        for (int i = 1; i <= 4; ++i) {
            const double left = l.property("k").property(quint32(4 - i)).toNumber();
            const double right = l.property("k").property(quint32(4 + i)).toNumber();
            QVERIFY(qAbs(left - right) < 1e-9);
            QVERIFY(left < l.property("k").property(quint32(4 - i + 1)).toNumber());
        }
        QVERIFY(l.property("k").property(0).toNumber() < 1.01);
        QCOMPARE(call("dockHit", {n, 419, c4}).toInt(), 4);
        QCOMPARE(call("dockHit", {n, 419, 5}).toInt(), -1);
        // the magnified row: the icon drawn under the cursor is the one a click opens, at every x along the row
        for (double x = flat.property("c").property(0).toNumber(); x < flat.property("c").property(quint32(n - 1)).toNumber(); x += 3) {
            const QJSValue m = call("dockLayout", {n, 419, x});
            const int i = call("dockHitAt", {m, x}).toInt();
            QVERIFY(i >= 0);
            QVERIFY(qAbs(m.property("c").property(quint32(i)).toNumber() - x) <= 24 * m.property("k").property(quint32(i)).toNumber() / 2);
        }
    }

    // daozai src/hover_navigation.rs hover_waits_and_restarts_per_target, ported
    void dwell() {
        QJSValue st = obj("{pending:null,since:0,selX:null,selY:null}");
        auto up = [&](const QJSValue &t, double x, double y, double now) { return call("dwell", {st, t, x, y, now}); };
        QCOMPARE(up("a", 1, 1, 0).property("wait").toNumber(), 0.2);
        QCOMPARE(up("b", 10, 1, 0.15).property("wait").toNumber(), 0.2);
        QVERIFY(up("b", 10, 1, 0.3).property("fire").isNull());
        QCOMPARE(up("b", 10, 1, 0.36).property("fire").toString(), QStringLiteral("b"));
        const QJSValue still = up("a", 10, 1, 0.8); // the row moved under a still cursor: no second switch
        QVERIFY(still.property("fire").isNull());
        QVERIFY(still.property("wait").isNull());
        up(QJSValue(QJSValue::NullValue), 0, 0, 0.9);
        st.setProperty("selX", QJSValue(QJSValue::NullValue)); // observe_position(None): the pointer left
        QCOMPARE(up("a", 30, 1, 1).property("wait").toNumber(), 0.2);
        QCOMPARE(up("a", 30, 1, 1.21).property("fire").toString(), QStringLiteral("a"));
    }
};

QTEST_GUILESS_MAIN(TstDzDots)
#include "tst_dz_dots.moc"
