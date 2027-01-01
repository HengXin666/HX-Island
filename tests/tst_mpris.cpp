// mpris: what a click on the progress line or the volume button asks the player, and Studio's lyric lines on the card
// (src/providers/mpris_provider.h, studio_lyrics.h)
#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QSignalSpy>
#include <QLocalServer>
#include <QLocalSocket>
#include <QtTest>

#include "providers/media_kind.h"
#include "providers/mpris_provider.h"

using namespace island;

namespace {
std::optional<Action> findAction(const Card &c, const char *id) {
    for (const Action &a : c.actions)
        if (a.id == QLatin1String(id))
            return a;
    return std::nullopt;
}
} // namespace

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

    // a player with Volume and CanControl gets the volume button; a click mutes and goes back, the wheel steps
    void volumeFollowsThePlayer() {
        MprisPlayer p;
        p.service = QStringLiteral("org.mpris.MediaPlayer2.hxloli_studio");
        p.status = QStringLiteral("Playing");
        QVERIFY(!findAction(mprisCard(p, nullptr), "volume"));
        QCOMPARE(mprisVolumeTarget(p, QStringLiteral("volume")), std::nullopt);

        QVERIFY(applyMprisProperties(p, {{QStringLiteral("Volume"), 0.6}, {QStringLiteral("CanControl"), true}}, 0));
        Card c = mprisCard(p, nullptr);
        const auto vol = findAction(c, "volume");
        QVERIFY(vol);
        QCOMPARE(vol->label, QStringLiteral("音量 60%"));
        QCOMPARE(vol->icon, QStringLiteral("volume-2"));
        QCOMPARE(c.detail.value(QStringLiteral("volume")).toDouble(), 0.6);

        QCOMPARE(*mprisVolumeTarget(p, QStringLiteral("volume")), 0.0);
        QCOMPARE(*mprisVolumeTarget(p, QStringLiteral("volume:+5")), 0.65);
        QCOMPARE(*mprisVolumeTarget(p, QStringLiteral("volume:-100")), 0.0);
        QCOMPARE(*mprisVolumeTarget(p, QStringLiteral("volume:+80")), 1.0);
        QCOMPARE(*mprisVolumeTarget(p, QStringLiteral("volume:40")), 0.4);
        QCOMPARE(mprisVolumeTarget(p, QStringLiteral("volume:loud")), std::nullopt);

        applyMprisProperties(p, {{QStringLiteral("Volume"), 0.0}}, 0);
        QCOMPARE(findAction(mprisCard(p, nullptr), "volume")->icon, QStringLiteral("volume-x"));
        QCOMPARE(*mprisVolumeTarget(p, QStringLiteral("volume")), 0.6); // unmute: back to where it was

        const QDBusMessage m = mprisVolumeMessage(p, 0.25);
        QCOMPARE(m.service(), p.service);
        QCOMPARE(m.interface(), QStringLiteral("org.freedesktop.DBus.Properties"));
        QCOMPARE(m.member(), QStringLiteral("Set"));
        QCOMPARE(m.arguments().at(0).toString(), QStringLiteral("org.mpris.MediaPlayer2.Player"));
        QCOMPARE(m.arguments().at(1).toString(), QStringLiteral("Volume"));
        QCOMPARE(m.arguments().at(2).value<QDBusVariant>().variant().toDouble(), 0.25);

        applyMprisProperties(p, {{QStringLiteral("CanControl"), false}}, 0);
        QVERIFY(!findAction(mprisCard(p, nullptr), "volume"));
    }

    // the lines Studio sings land in card.detail.lyrics as the music page reads them
    void cardCarriesTheSungLines() {
        MprisPlayer p;
        p.service = QStringLiteral("org.mpris.MediaPlayer2.hxloli_studio");
        p.status = QStringLiteral("Paused");
        QVERIFY(isStudio(p.service));
        QVERIFY(!isStudio(QStringLiteral("org.mpris.MediaPlayer2.mpv")));
        const StudioLyricLines l = StudioLyricLines::fromJson(
            R"({"title":"春日影","prev":"悴んだ心 ふるえる眼差し","line":"世界で 僕は ひとりぼっちだった","next":"散ることしか知らない春は","translation":"在这世界上 我曾孤身一人"})");
        QCOMPARE(l.title, QStringLiteral("春日影"));
        const QVariantMap lyrics = mprisCard(p, &l).detail.value(QStringLiteral("lyrics")).toMap();
        QCOMPARE(lyrics.value(QStringLiteral("prev")).toString(), QStringLiteral("悴んだ心 ふるえる眼差し"));
        QCOMPARE(lyrics.value(QStringLiteral("line")).toString(), QStringLiteral("世界で 僕は ひとりぼっちだった"));
        QCOMPARE(lyrics.value(QStringLiteral("next")).toString(), QStringLiteral("散ることしか知らない春は"));
        QCOMPARE(lyrics.value(QStringLiteral("translation")).toString(), QStringLiteral("在这世界上 我曾孤身一人"));
        const StudioLyricLines none = StudioLyricLines::fromJson("{}");
        QVERIFY(none.empty());
        QVERIFY(!mprisCard(p, &none).detail.contains(QStringLiteral("lyrics")));
        QVERIFY(!mprisCard(p, nullptr).detail.contains(QStringLiteral("lyrics")));
    }

    // a fake Studio: the island subscribes once, reads each pushed line, and clears when Studio goes away
    void studioPushesLines() {
        QLocalServer studio;
        const QString name = QStringLiteral("island-tst-lyrics-%1").arg(QCoreApplication::applicationPid());
        QLocalServer::removeServer(name);
        QVERIFY(studio.listen(name));
        QPointer<QLocalSocket> peer;
        QByteArray asked;
        int connections = 0;
        connect(&studio, &QLocalServer::newConnection, &studio, [&] {
            peer = studio.nextPendingConnection();
            ++connections;
            connect(peer, &QLocalSocket::readyRead, peer, [&] {
                asked += peer->readAll();
                peer->write(R"({"title":"春日影","prev":"","line":"一","next":"二"})" "\n");
            });
        });
        StudioLyrics lyrics(name);
        QSignalSpy spy(&lyrics, &StudioLyrics::changed);
        lyrics.watch();
        lyrics.watch(); // already connecting: no second connection
        QTRY_COMPARE(lyrics.lines().line, QStringLiteral("一"));
        QCOMPARE(asked, QByteArray("lyrics watch\n"));
        QCOMPARE(connections, 1);
        QVERIFY(lyrics.watching());
        peer->write(R"({"title":"春日影","prev":"一","line":"二","next":"三"})" "\n");
        QTRY_COMPARE(lyrics.lines().line, QStringLiteral("二"));
        QCOMPARE(lyrics.lines().prev, QStringLiteral("一"));
        peer->write(R"({"title":"春日影","prev":"一","line":"二","next":"三"})" "\n"); // same line again: no event
        QTest::qWait(50);
        QCOMPARE(spy.count(), 2);
        peer->disconnectFromServer(); // Studio quit
        QTRY_VERIFY(!lyrics.watching());
        QVERIFY(lyrics.lines().empty());
        QCOMPARE(spy.count(), 3);
    }

    // a Studio from before lyrics watch hangs up without a word: not asked again until a new Studio appears
    void olderStudioIsAskedOnce() {
        QLocalServer studio;
        const QString name = QStringLiteral("island-tst-oldstudio-%1").arg(QCoreApplication::applicationPid());
        QLocalServer::removeServer(name);
        QVERIFY(studio.listen(name));
        int connections = 0;
        connect(&studio, &QLocalServer::newConnection, &studio, [&] {
            QLocalSocket *c = studio.nextPendingConnection();
            ++connections;
            connect(c, &QLocalSocket::readyRead, c, [c] {
                c->readAll();
                c->disconnectFromServer();
            });
        });
        StudioLyrics lyrics(name);
        lyrics.watch();
        QTRY_COMPARE(connections, 1);
        QTRY_VERIFY(!lyrics.watching());
        lyrics.watch();
        QTest::qWait(50);
        QCOMPARE(connections, 1);
        lyrics.forget();
        lyrics.watch();
        QTRY_COMPARE(connections, 2);

        // nobody listening yet (Studio's socket comes up after its bus name): a later watch() tries again
        StudioLyrics early(name + QStringLiteral("-later"));
        early.watch();
        QTRY_VERIFY(!early.watching());
        QLocalServer late;
        QLocalServer::removeServer(name + QStringLiteral("-later"));
        QVERIFY(late.listen(name + QStringLiteral("-later")));
        early.watch();
        QTRY_VERIFY(late.hasPendingConnections());
    }
};

QTEST_GUILESS_MAIN(TstMpris)
#include "tst_mpris.moc"
