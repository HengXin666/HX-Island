// The resident clock (qml/dzclock.js): the 通用 › 时间日期格式 rows change its text, and the bar's one timer aims at
// the next minute, or the next second only with 显示秒数 (blind review C #2/#3: no forever 1 Hz timer)
#include <QFile>
#include <QJSEngine>
#include <QtTest>

class TstDzClock : public QObject {
    Q_OBJECT
    QJSEngine js;
    QJSValue fn(const char *name) { return js.globalObject().property(QString::fromLatin1(name)); }
    QJSValue date(int h, int m, int s, int ms) { return js.evaluate(QStringLiteral("new Date(2027, 0, 1, %1, %2, %3, %4)").arg(h).arg(m).arg(s).arg(ms)); }
    QString fmt(const QJSValue &d, const char *opts) { return fn("format").call({d, js.evaluate(QStringLiteral("(%1)").arg(QLatin1String(opts)))}).toString(); }

private slots:
    void initTestCase() {
        QFile f(QStringLiteral(DZCLOCK_JS));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString src = QString::fromUtf8(f.readAll()).replace(QStringLiteral(".pragma library"), QString());
        const QJSValue r = js.evaluate(src, f.fileName());
        QVERIFY2(!r.isError(), qPrintable(r.toString()));
    }
    void formats() {
        const QJSValue d = date(14, 32, 8, 0);
        QCOMPARE(fmt(d, "{}"), QString("14:32"));
        QCOMPARE(fmt(d, "{h12: true}"), QString("2:32"));
        QCOMPARE(fmt(d, "{seconds: true}"), QString("14:32:08"));
        QCOMPARE(fmt(d, "{h12: true, period: 'ampm'}"), QString("下午 2:32"));
        QCOMPARE(fmt(date(0, 5, 0, 0), "{h12: true}"), QString("12:05"));
        QCOMPARE(fmt(date(5, 5, 0, 0), "{period: 'detail'}"), QString("凌晨 05:05"));
        QCOMPARE(fmt(date(12, 0, 0, 0), "{period: 'detail'}"), QString("中午 12:00"));
        QCOMPARE(fmt(d, "{date: 'solar'}"), QString("1月1日 14:32"));
        QCOMPARE(fmt(d, "{date: 'off'}"), QString("14:32"));
    }
    void nextTick() {
        // minutes: from 14:32:08.250 the next change is at 14:33:00 (+20 ms margin)
        QCOMPARE(fn("msToNext").call({date(14, 32, 8, 250), false}).toInt(), 51750 + 20);
        QCOMPARE(fn("msToNext").call({date(14, 32, 59, 999), false}).toInt(), 1 + 20);
        // seconds on: the next whole second
        QCOMPARE(fn("msToNext").call({date(14, 32, 8, 250), true}).toInt(), 750 + 20);
        QVERIFY(fn("msToNext").call({date(14, 32, 0, 0), false}).toInt() >= 60000);
    }
};

QTEST_GUILESS_MAIN(TstDzClock)
#include "tst_dz_clock.moc"
