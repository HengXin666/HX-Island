// The song's play / pause button, clicked with the mouse through the real island (IslandSurface -> ExpandedView ->
// MediaPage) while a fake MPRIS player sits on a private session bus and the real MprisProvider + ProviderHub read it.
// Each click must reach the player as exactly one PlayPause, in both directions, and the button must follow the
// player's state. The player also announces its position every 100 ms, as busy players do.
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QLocalServer>
#include <QLocalSocket>
#include <QProcess>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

#include "core/provider_hub.h"
#include "providers/mpris_provider.h"
#include "ui/page_focus.h"

using namespace island;

namespace {
const QString kService = QStringLiteral("org.mpris.MediaPlayer2.fake");
const QString kPath = QStringLiteral("/org/mpris/MediaPlayer2");
} // namespace

class FakePlayer;

class FakeRoot : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(QString Identity READ identity)
    Q_PROPERTY(bool CanRaise READ canRaise)
public:
    explicit FakeRoot(QObject *parent) : QDBusAbstractAdaptor(parent) {}
    QString identity() const { return QStringLiteral("Fake"); }
    bool canRaise() const { return false; }
};

class FakePlayerAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ status)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(double Rate READ rate)
    Q_PROPERTY(bool CanGoNext READ yes)
    Q_PROPERTY(bool CanGoPrevious READ yes)
    Q_PROPERTY(bool CanSeek READ yes)
    Q_PROPERTY(bool CanPlay READ yes)
    Q_PROPERTY(bool CanPause READ yes)
    Q_PROPERTY(bool CanControl READ yes)
public:
    explicit FakePlayerAdaptor(FakePlayer *p);
    QString status() const;
    QVariantMap metadata() const;
    qlonglong position() const;
    double rate() const { return 1.0; }
    bool yes() const { return true; }
public slots:
    void PlayPause();
    void Play();
    void Pause();
    void Next();
    void Previous();
    void SetPosition(const QDBusObjectPath &track, qlonglong us);
    void Seek(qlonglong us);

private:
    FakePlayer *m_player;
};

class FakePlayer : public QObject {
    Q_OBJECT
public:
    FakePlayer(QDBusConnection bus, QString status) : m_bus(std::move(bus)), status(std::move(status)) {
        new FakeRoot(this);
        new FakePlayerAdaptor(this);
        m_bus.registerObject(kPath, this, QDBusConnection::ExportAdaptors);
        m_bus.registerService(kService);
        m_tick.setInterval(100);
        connect(&m_tick, &QTimer::timeout, this, [this] {
            if (this->status == QLatin1String("Playing"))
                positionUs += 100000;
            announce({{QStringLiteral("Position"), positionUs}});
        });
        m_tick.start();
    }
    void call(const QString &method) {
        calls << method;
        const QString before = status;
        if (method == QLatin1String("PlayPause"))
            status = status == QLatin1String("Playing") ? QStringLiteral("Paused") : QStringLiteral("Playing");
        else if (method == QLatin1String("Play"))
            status = QStringLiteral("Playing");
        else if (method == QLatin1String("Pause"))
            status = QStringLiteral("Paused");
        if (status != before)
            announce({{QStringLiteral("PlaybackStatus"), status}});
    }
    void announce(const QVariantMap &changed) {
        QDBusMessage m = QDBusMessage::createSignal(kPath, QStringLiteral("org.freedesktop.DBus.Properties"),
                                                    QStringLiteral("PropertiesChanged"));
        m << QStringLiteral("org.mpris.MediaPlayer2.Player") << changed << QStringList();
        m_bus.send(m);
    }
    QVariantMap metadata() const;

    QDBusConnection m_bus;
    QString status;
    qint64 positionUs = 30000000;
    QStringList calls;
    std::optional<bool> lyrics; // set: the player is HXLoLi Studio and says whether its desktop lyrics are on

private:
    QTimer m_tick;
};

FakePlayerAdaptor::FakePlayerAdaptor(FakePlayer *p) : QDBusAbstractAdaptor(p), m_player(p) {}
QString FakePlayerAdaptor::status() const { return m_player->status; }
QVariantMap FakePlayerAdaptor::metadata() const { return m_player->metadata(); }
QVariantMap FakePlayer::metadata() const {
    QVariantMap m{{QStringLiteral("xesam:title"), QStringLiteral("オラシオン")},
            {QStringLiteral("xesam:artist"), QStringList{QStringLiteral("茅野愛衣")}},
            {QStringLiteral("mpris:trackid"), QVariant::fromValue(QDBusObjectPath("/fake/track/1"))},
            {QStringLiteral("mpris:length"), qlonglong(277865000)}};
    if (lyrics)
        m.insert(QStringLiteral("hxloli:lyricsShown"), *lyrics);
    return m;
}
qlonglong FakePlayerAdaptor::position() const { return m_player->positionUs; }
void FakePlayerAdaptor::PlayPause() { m_player->call(QStringLiteral("PlayPause")); }
void FakePlayerAdaptor::Play() { m_player->call(QStringLiteral("Play")); }
void FakePlayerAdaptor::Pause() { m_player->call(QStringLiteral("Pause")); }
void FakePlayerAdaptor::Next() { m_player->call(QStringLiteral("Next")); }
void FakePlayerAdaptor::Previous() { m_player->call(QStringLiteral("Previous")); }
void FakePlayerAdaptor::SetPosition(const QDBusObjectPath &, qlonglong us) {
    m_player->calls << QStringLiteral("SetPosition");
    m_player->positionUs = us;
}
void FakePlayerAdaptor::Seek(qlonglong) { m_player->calls << QStringLiteral("Seek"); }

class TstMediaClick : public QObject {
    Q_OBJECT
private:
    QProcess m_daemon;
    QString m_address;
    QTemporaryDir m_dir;

    // a private session bus for this test
    bool startBus() {
        m_daemon.start(QStringLiteral("dbus-daemon"),
                       {QStringLiteral("--session"), QStringLiteral("--nofork"), QStringLiteral("--print-address")});
        if (!m_daemon.waitForStarted(5000) || !m_daemon.waitForReadyRead(5000))
            return false;
        m_address = QString::fromUtf8(m_daemon.readLine()).trimmed();
        return !m_address.isEmpty();
    }

    struct Rig {
        QString tag;
        ~Rig() {
            view.reset();
            hub.reset();
            player.reset();
            QDBusConnection::disconnectFromBus(QStringLiteral("player-") + tag);
            QDBusConnection::disconnectFromBus(QStringLiteral("island-") + tag);
        }
        std::unique_ptr<FakePlayer> player;
        std::unique_ptr<ProviderHub> hub;
        MprisProvider *mpris = nullptr;
        std::unique_ptr<PageFocus> pager;
        std::unique_ptr<QQuickView> view;
        QQuickItem *island = nullptr;
    };

    std::unique_ptr<Rig> rig(const QString &status, const QString &tag, std::optional<bool> lyrics = std::nullopt) {
        auto r = std::make_unique<Rig>();
        r->tag = tag;
        r->player = std::make_unique<FakePlayer>(QDBusConnection::connectToBus(m_address, QStringLiteral("player-") + tag),
                                                 status);
        r->player->lyrics = lyrics;
        r->hub = std::make_unique<ProviderHub>();
        r->mpris = new MprisProvider(QDBusConnection::connectToBus(m_address, QStringLiteral("island-") + tag), nullptr);
        r->hub->addProvider(r->mpris);
        r->pager = std::make_unique<PageFocus>(m_dir.filePath(tag + QStringLiteral(".conf")));
        r->view = std::make_unique<QQuickView>();
        r->view->engine()->addImportPath(QStringLiteral(ISLAND_QML_IMPORT));
        r->view->setInitialProperties({{QStringLiteral("hub"), QVariant::fromValue<QObject *>(r->hub.get())},
                                       {QStringLiteral("pager"), QVariant::fromValue<QObject *>(r->pager.get())},
                                       {QStringLiteral("settings"), QVariantMap{{QStringLiteral("hoverHoldMs"), 300}}}});
        r->view->setResizeMode(QQuickView::SizeRootObjectToView);
        r->view->resize(480, 640);
        r->view->loadFromModule("IslandUi", "IslandSurface");
        r->island = r->view->rootObject();
        r->view->show();
        return r;
    }

    static QQuickItem *find(QQuickItem *root, const QString &name) {
        if (!root)
            return nullptr;
        if (root->objectName() == name && root->isVisible())
            return root;
        for (QQuickItem *c : root->childItems())
            if (QQuickItem *f = find(c, name))
                return f;
        return nullptr;
    }

    // the pointer arrives at the top of the island and rests there, as a person opening it would, until the shape
    // has stopped growing (a person clicks a button once it sits still)
    static bool hoverOpen(Rig &r) {
        QTest::mouseMove(r.view.get(), QPoint(240, 620)); // from below, so the move into the edge is a real one
        QTest::mouseMove(r.view.get(), QPoint(240, 2));
        QQuickItem *shell = r.island->findChild<QQuickItem *>(QStringLiteral("islandShell"));
        return shell && QTest::qWaitFor([&] { return r.island->property("shown").toString() == QLatin1String("expanded")
                                                     && find(r.island, QStringLiteral("playPause"))
                                                     && !shell->property("morphing").toBool(); }, 3000);
    }

    static QPoint centre(QQuickItem *item) {
        return item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
    }

    // 岛仔's 「岛上歌词」 capsule: on, its tooltip offers to turn the lyrics off
    static bool lyricsOn(QQuickItem *pill) {
        return pill->property("tipText").toString() == QStringLiteral("关闭桌面歌词");
    }

    static bool cardActive(Rig &r, bool active) {
        return QTest::qWaitFor([&] { return r.hub->count() == 1 && r.hub->rows().first().active == active; }, 3000);
    }

private slots:
    void init() { QTest::failOnWarning(QRegularExpression(QStringLiteral("Binding loop"))); }

    void initTestCase() {
        QVERIFY(m_dir.isValid());
        if (!startBus())
            QSKIP("no dbus-daemon");
    }
    void cleanupTestCase() {
        m_daemon.kill();
        m_daemon.waitForFinished();
    }

    void pauseThenPlay_data() {
        QTest::addColumn<QString>("start");
        QTest::newRow("playing") << QStringLiteral("Playing");
        QTest::newRow("paused") << QStringLiteral("Paused");
    }

    void pauseThenPlay() {
        QFETCH(QString, start);
        auto r = rig(start, QString::fromLatin1(QTest::currentDataTag()));
        QVERIFY2(r->island, "IslandSurface did not load");
        const bool playing = start == QLatin1String("Playing");
        QVERIFY(cardActive(*r, playing));
        QVERIFY(hoverOpen(*r));

        for (int round = 0; round < 4; ++round) {
            const bool was = round % 2 == 0 ? playing : !playing;
            QQuickItem *button = find(r->island, QStringLiteral("playPause"));
            QVERIFY(button);
            // 岛仔's play / pause is drawn (bars or a triangle); its tooltip is the action's label: 暂停 while playing
            QCOMPARE(button->property("tipText").toString(), was ? QStringLiteral("暂停") : QStringLiteral("播放"));
            r->player->calls.clear();
            QTest::mouseMove(r->view.get(), centre(button));
            QTest::qWait(150);
            QTest::mouseClick(r->view.get(), Qt::LeftButton, {}, centre(button));
            QTRY_COMPARE_WITH_TIMEOUT(r->player->calls, QStringList{QStringLiteral("PlayPause")}, 2000);
            QVERIFY(cardActive(*r, !was));
            QTRY_COMPARE_WITH_TIMEOUT(find(r->island, QStringLiteral("playPause"))->property("tipText").toString(),
                                      was ? QStringLiteral("播放") : QStringLiteral("暂停"), 2000);
            QCOMPARE(r->island->property("shown").toString(), QStringLiteral("expanded"));
            QTest::qWait(300); // no late second call
            QCOMPARE(r->player->calls, QStringList{QStringLiteral("PlayPause")});
        }
        // the pointer leaves: the island folds back (a song playing: the pill; paused: out of sight) and opens again
        for (int round = 0; round < 2; ++round) {
            QTest::mouseMove(r->view.get(), QPoint(240, 620));
            QTRY_VERIFY_WITH_TIMEOUT(r->island->property("shown").toString() != QLatin1String("expanded"), 3000);
            QTRY_VERIFY_WITH_TIMEOUT(!r->island->property("closing").toBool(), 3000);
            QVERIFY(hoverOpen(*r));
            QTest::qWait(500);
        }
    }

    // the progress line just above the buttons seeks and never toggles playback
    void seekLineDoesNotToggle() {
        auto r = rig(QStringLiteral("Playing"), QStringLiteral("seek"));
        QVERIFY(cardActive(*r, true));
        QVERIFY(hoverOpen(*r));
        QTest::qWait(800); // the morph and the page's fade-in are over
        QQuickItem *line = find(r->island, QStringLiteral("seekLine"));
        QVERIFY(line);
        r->player->calls.clear();
        QTest::mouseMove(r->view.get(), centre(line));
        QTest::qWait(150);
        QTest::mouseClick(r->view.get(), Qt::LeftButton, {}, centre(line));
        QTRY_COMPARE_WITH_TIMEOUT(r->player->calls, QStringList{QStringLiteral("SetPosition")}, 2000);
        QCOMPARE(r->player->status, QStringLiteral("Playing"));
    }

    // the silhouette is 岛仔's one outline on the shell's box: flush with the screen's top edge, 5 × 8 shoulders and
    // radius 12.5 on the pill, 17.6 × 16 and RAD 33 once open (daozai src/app.rs:4056-4066)
    void outlineFollowsTheShell() {
        auto r = rig(QStringLiteral("Playing"), QStringLiteral("outline"));
        QVERIFY(cardActive(*r, true));
        QQuickItem *shell = r->island->findChild<QQuickItem *>(QStringLiteral("islandShell"));
        QQuickItem *outline = r->island->findChild<QQuickItem *>(QStringLiteral("islandOutline"));
        QVERIFY(shell && outline);
        QTRY_VERIFY_WITH_TIMEOUT(!shell->property("morphing").toBool(), 3000);
        QCOMPARE(shell->y(), 0.0);
        QVariantMap p = outline->property("params").toMap();
        QCOMPARE(p.value(QStringLiteral("flare")).toDouble(), 5.0);
        QCOMPARE(p.value(QStringLiteral("radius")).toDouble(), 12.5);
        QVERIFY(hoverOpen(*r));
        QCOMPARE(outline->property("shapeW").toDouble(), shell->width());
        QCOMPARE(outline->property("shapeH").toDouble(), shell->height());
        p = outline->property("params").toMap();
        QVERIFY(qAbs(p.value(QStringLiteral("flare")).toDouble() - 17.6) < 0.05);
        QVERIFY(qAbs(p.value(QStringLiteral("flareH")).toDouble() - 16.0) < 0.05);
        QVERIFY(qAbs(p.value(QStringLiteral("radius")).toDouble() - 33.0) < 0.1);
        QCOMPARE(shell->y(), 0.0);
    }

    // a player without hxloli:lyricsShown (not HXLoLi Studio) has no lyrics switch
    void noLyricsSwitchForOtherPlayers() {
        auto r = rig(QStringLiteral("Playing"), QStringLiteral("other"));
        QVERIFY(cardActive(*r, true));
        QVERIFY(hoverOpen(*r));
        QVERIFY(!find(r->island, QStringLiteral("lyricsToggle")));
    }

    // a paused HXLoLi Studio keeps its 「歌词」 switch: lyrics can be turned on before pressing play
    void lyricsSwitchWhilePaused() {
        auto r = rig(QStringLiteral("Paused"), QStringLiteral("lyricsp"), false);
        QVERIFY(cardActive(*r, false));
        QVERIFY(hoverOpen(*r));
        QQuickItem *pill = find(r->island, QStringLiteral("lyricsToggle"));
        QVERIFY(pill);
        QVERIFY(!lyricsOn(pill));
        QVERIFY(pill->width() > 0 && pill->height() > 0);
    }

    // HXLoLi Studio's card: the 「歌词」 pill shows its state, a click writes "lyrics off" / "lyrics on" to Studio's
    // socket, and the pill follows Studio's PropertiesChanged, never the click by itself
    void lyricsSwitchTalksToStudio() {
        auto r = rig(QStringLiteral("Playing"), QStringLiteral("lyrics"), true);
        QLocalServer studio;
        const QString name = QStringLiteral("island-test-studio-%1").arg(QCoreApplication::applicationPid());
        QLocalServer::removeServer(name);
        QVERIFY(studio.listen(name));
        r->mpris->setStudioSocket(name);
        QByteArrayList got;
        connect(&studio, &QLocalServer::newConnection, &studio, [&] {
            QLocalSocket *c = studio.nextPendingConnection();
            connect(c, &QLocalSocket::readyRead, c, [&, c] {
                const QByteArray line = c->readAll().trimmed();
                got << line;
                c->write(line == "lyrics on" ? "on\n" : "off\n");
                c->disconnectFromServer();
            });
            connect(c, &QLocalSocket::disconnected, c, &QObject::deleteLater);
        });
        QVERIFY(cardActive(*r, true));
        QVERIFY(hoverOpen(*r));
        QTest::qWait(800); // the morph and the page's fade-in are over

        for (const bool was : {true, false}) {
            QQuickItem *pill = find(r->island, QStringLiteral("lyricsToggle"));
            QVERIFY(pill);
            QCOMPARE(lyricsOn(pill), was);
            got.clear();
            r->player->calls.clear();
            QTest::mouseMove(r->view.get(), centre(pill));
            QTest::qWait(150);
            QTest::mouseClick(r->view.get(), Qt::LeftButton, {}, centre(pill));
            QTRY_COMPARE_WITH_TIMEOUT(got, QByteArrayList{was ? QByteArray("lyrics off") : QByteArray("lyrics on")}, 2000);
            QTest::qWait(200);
            QCOMPARE(lyricsOn(find(r->island, QStringLiteral("lyricsToggle"))), was); // not yet
            r->player->lyrics = !was;
            r->player->announce({{QStringLiteral("Metadata"), r->player->metadata()}});
            QTRY_COMPARE_WITH_TIMEOUT(lyricsOn(find(r->island, QStringLiteral("lyricsToggle"))), !was, 2000);
            QVERIFY(r->player->calls.isEmpty()); // playback untouched
            QCOMPARE(r->island->property("shown").toString(), QStringLiteral("expanded"));
        }
    }
};

QTEST_MAIN(TstMediaClick)
#include "tst_media_click.moc"
