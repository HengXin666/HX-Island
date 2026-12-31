// net provider: real up / down rates from /proc/net/dev, only while the island is open (src/providers/net_provider.h)
#include <QTemporaryDir>
#include <QtTest>

#include "providers/net_provider.h"

using namespace island;

namespace {

QByteArray netDev(quint64 rx, quint64 tx) {
    return "Inter-|   Receive                                                |  Transmit\n"
           " face |bytes    packets errs drop fifo frame compressed multicast|bytes    packets errs drop fifo colls carrier compressed\n"
           "    lo: 999999 10 0 0 0 0 0 0 999999 10 0 0 0 0 0 0\n"
           "enp5s0: " + QByteArray::number(rx) + " 100 0 0 0 0 0 0 " + QByteArray::number(tx) + " 80 0 0 0 0 0 0\n";
}

void write(const QString &path, const QByteArray &text) {
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(text);
}

} // namespace

class TstNet : public QObject {
    Q_OBJECT
private slots:
    void parsesEveryInterface() {
        const auto all = parseNetDev(netDev(1000, 2000));
        QCOMPARE(all.size(), 2);
        QCOMPARE(all.value("enp5s0").rx, 1000ULL);
        QCOMPARE(all.value("enp5s0").tx, 2000ULL);
    }

    void cardOnlyWhileOpenWithARealRate() {
        QTemporaryDir dir;
        const QString file = dir.filePath("dev");
        write(file, netDev(0, 0));
        NetProvider p(nullptr, file, {"enp5s0"});
        QVERIFY(p.cards().isEmpty()); // collapsed: nothing read
        p.setExpanded(true);
        QVERIFY(p.cards().isEmpty()); // one sample is not a rate
        QTest::qWait(100); // before the quick second sample
        write(file, netDev(4 * 1024 * 1024, 64 * 1024));
        p.sample();
        const auto cards = p.cards();
        QCOMPARE(cards.size(), 1);
        QCOMPARE(cards.first().subtitle, QStringLiteral("enp5s0")); // lo is not counted
        QVERIFY(cards.first().value.contains(QStringLiteral("MB/s")));
        QCOMPARE(cards.first().value, QStringLiteral("↑%1  ↓%2").arg(cards.first().detail.value(QStringLiteral("up")).toString(),
                                                                   cards.first().detail.value(QStringLiteral("down")).toString()));
        p.setExpanded(false);
        QVERIFY(p.cards().isEmpty()); // a stale rate is never shown
    }

    void counterGoingBackwardsShowsNoBogusRate() {
        QTemporaryDir dir;
        const QString file = dir.filePath("dev");
        write(file, netDev(5000000, 5000000));
        NetProvider p(nullptr, file, {"enp5s0"});
        p.setExpanded(true);
        QTest::qWait(50);
        write(file, netDev(10, 10));
        p.sample();
        QVERIFY(p.cards().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstNet)
#include "tst_net.moc"
