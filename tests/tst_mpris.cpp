// mpris: what a click on the progress line asks the player (src/providers/mpris_provider.h)
#include <QDBusObjectPath>
#include <QtTest>

#include "providers/mpris_provider.h"

using namespace island;

class TstMpris : public QObject {
    Q_OBJECT
private slots:
    void seekNamesTheTrack() {
        MprisPlayer p;
        p.service = QStringLiteral("org.mpris.MediaPlayer2.studio");
        const QVariantMap meta{{QStringLiteral("mpris:trackid"), QVariant::fromValue(QDBusObjectPath("/track/7"))},
                               {QStringLiteral("mpris:length"), qlonglong(245000000)}};
        applyMprisProperties(p, {{QStringLiteral("Metadata"), meta}, {QStringLiteral("CanSeek"), true}}, 0);
        QVERIFY(p.canSeek);
        const QDBusMessage m = mprisSeekMessage(p, 60000, 0);
        QCOMPARE(m.service(), p.service);
        QCOMPARE(m.member(), QStringLiteral("SetPosition"));
        QCOMPARE(m.arguments().at(0).value<QDBusObjectPath>().path(), QStringLiteral("/track/7"));
        QCOMPARE(m.arguments().at(1).toLongLong(), 60000000LL);
    }

    void seekPastTheEndStopsAtTheEnd() {
        MprisPlayer p;
        p.trackId = QStringLiteral("/track/1");
        p.lengthUs = 1000000;
        QCOMPARE(mprisSeekMessage(p, 5000, 0).arguments().at(1).toLongLong(), 1000000LL);
    }

    void withoutATrackIdSeeksFromWhereThePlayerIs() {
        MprisPlayer p;
        p.status = QStringLiteral("Playing");
        p.positionUs = 10000000; // 10 s at t = 1000 ms, playing for 2 more seconds since
        p.positionAt = 1000;
        p.rate = 1.0;
        p.lengthUs = 100000000;
        const QDBusMessage m = mprisSeekMessage(p, 30000, 3000);
        QCOMPARE(m.member(), QStringLiteral("Seek"));
        QCOMPARE(m.arguments().at(0).toLongLong(), 18000000LL);
    }
};

QTEST_GUILESS_MAIN(TstMpris)
#include "tst_mpris.moc"
