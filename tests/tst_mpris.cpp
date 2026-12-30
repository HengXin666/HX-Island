// mpris: what a click on the progress line asks the player (src/providers/mpris_provider.h)
#include <QDBusObjectPath>
#include <QLocalServer>
#include <QLocalSocket>
#include <QtTest>

#include "providers/media_kind.h"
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

    void videoOrMusic_data() {
        QTest::addColumn<QString>("player");
        QTest::addColumn<QString>("identity");
        QTest::addColumn<QString>("url");
        QTest::addColumn<bool>("video");
        QTest::newRow("mpv film") << "mpv" << "mpv" << "file:///home/hx/v/a.mkv" << true;
        QTest::newRow("mpv song") << "mpv" << "mpv" << "file:///home/hx/m/a.flac" << false;
        QTest::newRow("mpv no url") << "mpv.instance42" << "mpv Media Player" << "" << true;
        QTest::newRow("studio") << "hxloli_studio" << "HXLoLi Studio" << "" << false;
        QTest::newRow("spotify") << "spotify" << "Spotify" << "https://open.spotify.com/track/1" << false;
        QTest::newRow("bilibili") << "firefox.instance_1_9" << "Mozilla Firefox" << "https://www.bilibili.com/video/BV1x" << true;
        QTest::newRow("yt music") << "chromium.instance7" << "Chromium" << "https://music.youtube.com/watch?v=1" << false;
        QTest::newRow("netease web") << "firefox.instance_1_2" << "Mozilla Firefox" << "https://music.163.com/#/song?id=1" << false;
        QTest::newRow("browser page") << "plasma-browser-integration" << "Plasma Browser Integration" << "https://example.org/x" << true;
        QTest::newRow("miru") << "hx_miru" << "HX-Miru" << "" << true;
        QTest::newRow("elisa") << "elisa" << "Elisa" << "file:///m/b.mp3" << false;
        QTest::newRow("unknown") << "someplayer" << "Some Player" << "" << false;
    }
    void videoOrMusic() {
        QFETCH(QString, player);
        QFETCH(QString, identity);
        QFETCH(QString, url);
        QFETCH(bool, video);
        QCOMPARE(isVideo({player, identity, QString(), url}), video);
    }

    // the card says so: kind video with the film glyph, kind media with the note
    void cardKindFollowsTheTrack() {
        MprisPlayer p;
        p.service = QStringLiteral("org.mpris.MediaPlayer2.mpv");
        const QVariantMap meta{{QStringLiteral("xesam:url"), QStringLiteral("file:///v/ep12.mkv")},
                               {QStringLiteral("xesam:title"), QStringLiteral("ep12")}};
        applyMprisProperties(p, {{QStringLiteral("Metadata"), meta}}, 0);
        QCOMPARE(p.url, QStringLiteral("file:///v/ep12.mkv"));
        QVERIFY(isVideo({QStringLiteral("mpv"), p.identity, p.desktopEntry, p.url}));
    }

    // only HXLoLi Studio sends hxloli:lyricsShown; a track without it (another player, an older Studio) has no switch
    void studioSaysWhetherLyricsAreOn() {
        MprisPlayer p;
        const auto meta = [](const QVariant &lyrics) {
            QVariantMap m{{QStringLiteral("xesam:title"), QStringLiteral("春日影")}};
            if (lyrics.isValid())
                m.insert(QStringLiteral("hxloli:lyricsShown"), lyrics);
            return QVariantMap{{QStringLiteral("Metadata"), m}};
        };
        QVERIFY(applyMprisProperties(p, meta(true), 0));
        QCOMPARE(p.lyricsShown, std::optional<bool>(true));
        QVERIFY(applyMprisProperties(p, meta(false), 0));
        QCOMPARE(p.lyricsShown, std::optional<bool>(false));
        QVERIFY(!applyMprisProperties(p, meta(false), 0));
        QVERIFY(applyMprisProperties(p, meta(QVariant()), 0));
        QCOMPARE(p.lyricsShown, std::nullopt);
    }

    // the switch's command reaches Studio's socket as one line; nobody listening is a warning, not a hang
    void localCommandReachesTheSocket() {
        QLocalServer studio;
        const QString name = QStringLiteral("island-tst-mpris-%1").arg(QCoreApplication::applicationPid());
        QLocalServer::removeServer(name);
        QVERIFY(studio.listen(name));
        QByteArray got;
        connect(&studio, &QLocalServer::newConnection, &studio, [&] {
            QLocalSocket *c = studio.nextPendingConnection();
            connect(c, &QLocalSocket::readyRead, c, [&, c] {
                got += c->readAll();
                c->write("off\n");
                c->disconnectFromServer();
            });
        });
        QObject owner;
        sendLocalCommand(name, "lyrics off", &owner);
        QTRY_COMPARE(got, QByteArray("lyrics off\n"));
        QTRY_VERIFY(owner.findChildren<QLocalSocket *>().isEmpty()); // the island's end is gone once Studio answered

        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("island-tst-nobody")));
        sendLocalCommand(QStringLiteral("island-tst-nobody"), "lyrics on", &owner);
        QTRY_VERIFY(owner.findChildren<QLocalSocket *>().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstMpris)
#include "tst_mpris.moc"
