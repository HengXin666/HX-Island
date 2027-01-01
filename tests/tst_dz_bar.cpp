// The resident bar's layout against 岛仔's own: qml/dzbar.js (ResidentBar) must place the items where daozai
// src/bar_layout.rs Layout puts them: slot widths, 12 between items, 16 at each end, the row centred, at least 96
// wide, appended items on the right, a custom order left to right with nothing overlapping.
#include <QFile>
#include <QJSEngine>
#include <QtTest>

class TstDzBar : public QObject {
    Q_OBJECT
    QJSEngine js;
    QJSValue fn(const char *name) { return js.globalObject().property(QString::fromLatin1(name)); }
    int slot(const char *name) { return fn(name).toInt(); }
    QJSValue make(bool battery, int quotas, bool music, bool focus, bool bell, bool pet, bool weather) {
        QJSValue o = js.newObject();
        o.setProperty("battery", battery); o.setProperty("quotas", quotas); o.setProperty("music", music);
        o.setProperty("focus", focus); o.setProperty("bell", bell); o.setProperty("pet", pet); o.setProperty("weather", weather);
        return fn("make").call({o});
    }
    static double x(const QJSValue &l, int s) { return l.property("x").property(quint32(s)).toNumber(); }
    static bool shown(const QJSValue &l, int s) { return !l.property("x").property(quint32(s)).isNull(); }
    // every shown item's [left, right], sorted
    static QList<QPair<double, double>> boxes(const QJSValue &l) {
        QList<QPair<double, double>> b;
        const int n = l.property("x").property("length").toInt();
        for (int i = 0; i < n; ++i)
            if (shown(l, i)) {
                const double w = l.property("widths").property(quint32(i)).toNumber();
                b.append({x(l, i) - w / 2, x(l, i) + w / 2});
            }
        std::sort(b.begin(), b.end());
        return b;
    }

private slots:
    void initTestCase() {
        QFile f(QStringLiteral(DZBAR_JS));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString src = QString::fromUtf8(f.readAll()).replace(QStringLiteral(".pragma library"), QString());
        const QJSValue r = js.evaluate(src, f.fileName());
        QVERIFY2(!r.isError(), qPrintable(r.toString()));
        QVERIFY(fn("make").isCallable());
    }

    // battery + clock: 16 | 20 | 12 | 44 | 16 = 108, centred
    void batteryAndClock() {
        const QJSValue l = make(true, 0, false, false, false, false, false);
        QCOMPARE(l.property("width").toNumber(), 108.0);
        QCOMPARE(x(l, slot("BATTERY")), -28.0);
        QCOMPARE(x(l, slot("CLOCK")), 16.0);
    }

    // nothing but the clock: still 96 wide, the clock in the middle (bar_layout.rs reordered_clock_stays_centered)
    void minimumWidth() {
        QJSValue l = make(false, 0, false, false, false, false, false);
        fn("reorder").call({l, js.toScriptValue(QStringList{"battery", "pet", "clock", "weather", "quota", "music", "focus", "performance", "wireless"})});
        QCOMPARE(l.property("width").toNumber(), 96.0);
        QCOMPARE(x(l, slot("CLOCK")), 0.0);
    }

    // bar_layout.rs bluetooth_slot_keeps_quotas_and_device_chips_separate
    void bluetoothAppended() {
        for (int quotas = 0; quotas <= 8; ++quotas) {
            QJSValue l = make(true, quotas, true, false, false, true, true);
            fn("appendBluetooth").call({l, 102});
            const auto b = boxes(l);
            for (int i = 1; i < b.size(); ++i)
                QVERIFY(b[i].first - b[i - 1].second >= 6.9);
            QVERIFY(b.last().second <= l.property("width").toNumber() / 2 - 15.9);
            QVERIFY(qAbs(b.first().first + b.last().second) < 0.01); // centred
        }
    }

    // a custom order: the listed items left to right, the same span, nothing overlapping
    void customOrder() {
        QJSValue l = make(true, 2, true, true, false, true, true);
        fn("addPerformance").call({l, 146});
        const double width = l.property("width").toNumber();
        fn("reorder").call({l, js.toScriptValue(QStringList{"clock", "music", "battery", "quota", "weather", "pet", "focus", "performance", "wireless"})});
        QCOMPARE(l.property("width").toNumber(), width);
        QVERIFY(x(l, slot("CLOCK")) < x(l, slot("MUSIC")));
        QVERIFY(x(l, slot("MUSIC")) < x(l, slot("BATTERY")));
        QVERIFY(x(l, slot("BATTERY")) < x(l, 2));
        QVERIFY(x(l, 3) < x(l, slot("WEATHER")));
        const auto b = boxes(l);
        for (int i = 1; i < b.size(); ++i)
            QVERIFY(b[i].first - b[i - 1].second >= 6.9); // the quota rings sit 7 apart inside their group
        QVERIFY(qAbs(b.first().first + b.last().second) < 0.01);
    }

    // the bell takes music's place (bar_layout.rs Layout::new: music only without the bell)
    void bellHidesMusic() {
        const QJSValue l = make(true, 0, true, false, true, false, false);
        QVERIFY(!shown(l, slot("MUSIC")));
        QVERIFY(shown(l, slot("BELL")));
    }

    void hiddenClockClosesItsGap() {
        QJSValue l = make(true, 0, false, false, false, false, true);
        fn("hideClock").call({l});
        const auto b = boxes(l);
        QCOMPARE(b.size(), 2);
        QCOMPARE(b[1].first - b[0].second, 12.0);
    }
};

QTEST_MAIN(TstDzBar)
#include "tst_dz_bar.moc"
