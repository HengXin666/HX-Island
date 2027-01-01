// The island's silhouette against 岛仔's own numbers: qml/dzshape.js (DzOutline) must give the rows daozai
// src/shape.rs sections() gives for the same box and the flare / radius src/app.rs:4056-4066 picks, one outline
// whose top edge is flush with the screen, and shoulders / corners that change smoothly with the open progress.
// Golden rows: daozai's sections() printed for the same input (163×30 collapsed, 317×105 half open, 419×180 open)
#include <QFile>
#include <QJSEngine>
#include <QtTest>

class TstDzShape : public QObject {
    Q_OBJECT
    QJSEngine js;
    QJSValue fn(const char *name) { return js.globalObject().property(QString::fromLatin1(name)); }
    QJSValue params(double pc, double w, double h, bool pill = false) {
        return fn("params").call({pc, w, h, pill, 419});
    }
    QJSValue rows(double w, double h, double pc) {
        const QJSValue p = params(pc, w, h);
        const double x = 240 - w / 2;
        return fn("sections").call({x, 0, x + w, h, p.property("flare"), p.property("flareH"), p.property("radius")});
    }

private slots:
    void initTestCase() {
        QFile f(QStringLiteral(DZSHAPE_JS));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString src = QString::fromUtf8(f.readAll()).replace(QStringLiteral(".pragma library"), QString());
        const QJSValue r = js.evaluate(src, f.fileName());
        QVERIFY2(!r.isError(), qPrintable(r.toString()));
        QVERIFY(fn("sections").isCallable());
    }

    void matchesDaozai_data() {
        QTest::addColumn<double>("w");
        QTest::addColumn<double>("h");
        QTest::addColumn<double>("pc");
        QTest::addColumn<int>("row");
        QTest::addColumn<double>("y");
        QTest::addColumn<double>("left");
        QTest::addColumn<double>("right");
        const struct { double w, h, pc; int row; double y, l, r; } golden[] = {
            {163, 30, 0, 0, 0, 153.5, 326.5},       {163, 30, 0, 7, 4, 157.5527, 322.4473},
            {163, 30, 0, 14, 8, 158.5, 321.5},      {163, 30, 0, 15, 17.5, 158.5, 321.5},
            {163, 30, 0, 25, 26.3388, 162.1612, 317.8388}, {163, 30, 0, 35, 30, 171, 309},
            {317, 105, 0.5, 0, 0, 70.2, 409.8},     {317, 105, 0.5, 7, 6, 79.359, 400.641},
            {317, 105, 0.5, 14, 12, 81.5, 398.5},   {317, 105, 0.5, 15, 86.2667, 81.5, 398.5},
            {317, 105, 0.5, 25, 99.5131, 86.9869, 393.0131}, {317, 105, 0.5, 35, 105, 100.2333, 379.7667},
            {419, 180, 1, 0, 0, 12.9, 467.1},       {419, 180, 1, 7, 8, 27.1654, 452.8346},
            {419, 180, 1, 14, 16, 30.5, 449.5},     {419, 180, 1, 15, 147, 30.5, 449.5},
            {419, 180, 1, 25, 170.3345, 40.1655, 439.8345}, {419, 180, 1, 35, 180, 63.5, 416.5},
        };
        for (const auto &g : golden)
            QTest::addRow("%gx%g@%g row %d", g.w, g.h, g.pc, g.row) << g.w << g.h << g.pc << g.row << g.y << g.l << g.r;
    }
    void matchesDaozai() {
        QFETCH(double, w);
        QFETCH(double, h);
        QFETCH(double, pc);
        QFETCH(int, row);
        QFETCH(double, y);
        QFETCH(double, left);
        QFETCH(double, right);
        const QJSValue rs = rows(w, h, pc);
        QCOMPARE(rs.property("length").toInt(), 36); // 15 shoulder rows, the wall, 20 corner rows
        const QJSValue r = rs.property(quint32(row));
        QVERIFY(qAbs(r.property(0).toNumber() - y) < 1e-3);
        QVERIFY(qAbs(r.property(1).toNumber() - left) < 1e-3);
        QVERIFY(qAbs(r.property(2).toNumber() - right) < 1e-3);
    }

    // 岛仔's params: 5 × 8 shoulders and radius 12.5 collapsed, 17.6 × 16 and RAD 33 open; the 胶囊 has none
    void params() {
        QJSValue p = params(0, 163, 30);
        QCOMPARE(p.property("flare").toNumber(), 5.0);
        QCOMPARE(p.property("flareH").toNumber(), 8.0);
        QCOMPARE(p.property("radius").toNumber(), 12.5);
        p = params(1.3, 419, 200); // an overshoot is clamped
        QVERIFY(qAbs(p.property("flare").toNumber() - 17.6) < 1e-9);
        QCOMPARE(p.property("flareH").toNumber(), 16.0);
        QCOMPARE(p.property("radius").toNumber(), 33.0);
        p = params(0.5, 300, 60, true);
        QCOMPARE(p.property("flare").toNumber(), 0.0);
    }

    // no step anywhere: a tiny change of the progress moves shoulders and corners by a tiny amount
    void continuous() {
        double last[3] = {0, 0, 0};
        for (int i = 0; i <= 200; ++i) {
            const double pc = i / 200.0;
            const QJSValue p = params(pc, 163 + (419 - 163) * pc, 30 + 150 * pc);
            const double now[3] = {p.property("flare").toNumber(), p.property("flareH").toNumber(), p.property("radius").toNumber()};
            if (i)
                for (int k = 0; k < 3; ++k)
                    QVERIFY2(qAbs(now[k] - last[k]) < 0.3, qPrintable(QStringLiteral("step at pc %1").arg(pc)));
            std::copy(now, now + 3, last);
        }
    }

    // one closed polygon: both ends carried one px above the screen's top edge (no grey first row), nothing else
    // above it, and the rest pushed out by half a feather
    void bodyIsOneOutline() {
        const QJSValue p = params(1, 419, 180);
        const QJSValue pts = fn("body").call({30.5, 0, 419, 180, p, 1});
        const int n = pts.property("length").toInt();
        QCOMPARE(n, 2 * 36 + 2);
        QCOMPARE(pts.property(0).property("y").toNumber(), -1.0);
        QCOMPARE(pts.property(quint32(n - 1)).property("y").toNumber(), -1.0);
        for (int i = 1; i < n - 1; ++i)
            QVERIFY(pts.property(quint32(i)).property("y").toNumber() >= 0);
        // the bottom centre row sits half a px below the box
        QVERIFY(qAbs(pts.property(36).property("y").toNumber() - 180.5) < 1e-6);
    }

    // 胶囊: 岛仔's rounded rectangle (egui rect_filled, box snapped to whole physical px), all four corners round,
    // nothing above its top
    void capsuleIsRoundAllRound() {
        const QJSValue p = params(1, 419, 180, true);
        QCOMPARE(p.property("radius").toNumber(), 26.0);
        const QJSValue pts = fn("body").call({30.5, 6, 419, 180, p, 1, true});
        double top = 1e9, minX = 1e9;
        for (int i = 0; i < pts.property("length").toInt(); ++i) {
            top = qMin(top, pts.property(quint32(i)).property("y").toNumber());
            minX = qMin(minX, pts.property(quint32(i)).property("x").toNumber());
        }
        QCOMPARE(top, 6.0);
        QCOMPARE(minX, 31.0); // 30.5 snapped like egui
        QCOMPARE(pts.property(0).property("y").toNumber(), 6.0 + 26.0 - 26.0 * std::sin(M_PI / 2)); // starts on the top
    }

    // the shadow fades in with the progress (smoothstep 0.1..0.9) and is four grown copies when open
    void shadow() {
        QCOMPARE(fn("shadow").call({0, 0, 163, 30, params(0, 163, 30), 0, 4}).property("length").toInt(), 0);
        const QJSValue open = fn("shadow").call({30.5, 0, 419, 180, params(1, 419, 180), 1, 4});
        QCOMPARE(open.property("length").toInt(), 4 + 4 + 3 + 1);
        double sum = 0;
        for (int i = 0; i < 4; ++i)
            sum += open.property(quint32(i)).property("alpha").toNumber();
        QVERIFY(qAbs(sum - 0.035 * fn("shadowK").call().toNumber()) < 1e-9); // the outermost copy's alpha
    }
};

QTEST_MAIN(TstDzShape)
#include "tst_dz_shape.moc"
