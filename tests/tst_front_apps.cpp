// Never pop the island for what the user is already looking at (the owner watched a video and the island popped up
// its media activity): a card whose app is in front (hub.frontApps, from the KWin script's SetFrontApps) is not
// live, so no pill and no bubble; it is live again once that window is not in front. What asks for the user
// (approval, reminder, voice, urgency 3) always shows
#include <QFile>
#include <QJSEngine>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QTemporaryDir>
#include <QtTest>

#include "core/provider_hub.h"
#include "fake_provider.h"
#include "providers/dbus_provider.h"
#include "ui/page_focus.h"

using namespace island;

namespace {
Card media(const QString &id, const QString &app, qint64 pid, qint64 at) {
    Card c = makeCard(id, 1, at);
    c.kind = QStringLiteral("video");
    c.icon = QStringLiteral("film");
    c.active = true;
    c.app = app;
    c.pid = pid;
    return c;
}

QVariantMap win(qint64 pid, const QString &app, const QString &cls) {
    return {{QStringLiteral("pid"), pid}, {QStringLiteral("app"), app}, {QStringLiteral("cls"), cls}};
}
} // namespace

class TstFrontApps : public QObject {
    Q_OBJECT

    QJSEngine js;
    QJSValue inFront;

private slots:
    void initTestCase() {
        QFile f(QStringLiteral(ISLAND_JS));
        QVERIFY(f.open(QIODevice::ReadOnly));
        // a .pragma library file is a plain script once the pragma line is gone
        const QString src = QString::fromUtf8(f.readAll()).replace(QStringLiteral(".pragma library"), QString());
        const QJSValue r = js.evaluate(src, f.fileName());
        QVERIFY2(!r.isError(), qPrintable(r.toString()));
        inFront = js.globalObject().property(QStringLiteral("inFront"));
        QVERIFY(inFront.isCallable());
    }

    void matches_data() {
        QTest::addColumn<QString>("card");
        QTest::addColumn<QString>("front");
        QTest::addColumn<bool>("expected");
        const QString mpv = QStringLiteral(R"({"kind":"video","app":"mpv","pid":42,"urgency":1})");
        QTest::newRow("pid") << mpv << QStringLiteral(R"([{"pid":42,"app":"","cls":""}])") << true;
        QTest::newRow("desktop entry") << mpv << QStringLiteral(R"([{"pid":7,"app":"mpv","cls":""}])") << true;
        QTest::newRow("window class, case") << mpv << QStringLiteral(R"([{"pid":7,"app":"","cls":"MPV"}])") << true;
        QTest::newRow("reverse dns")
            << QStringLiteral(R"({"kind":"media","app":"elisa","urgency":1})")
            << QStringLiteral(R"([{"pid":7,"app":"org.kde.elisa.desktop","cls":"elisa"}])") << true;
        QTest::newRow("other app") << mpv << QStringLiteral(R"([{"pid":7,"app":"org.kde.konsole","cls":"konsole"}])") << false;
        QTest::newRow("nothing in front") << mpv << QStringLiteral("[]") << false;
        QTest::newRow("no app on the card")
            << QStringLiteral(R"({"kind":"stat","urgency":1})") << QStringLiteral(R"([{"pid":0,"app":"","cls":""}])") << false;
        QTest::newRow("approval always shows")
            << QStringLiteral(R"({"kind":"approval","app":"hx-archguard","urgency":2})")
            << QStringLiteral(R"([{"pid":1,"app":"hx-archguard","cls":""}])") << false;
        QTest::newRow("urgency 3 always shows")
            << QStringLiteral(R"({"kind":"stat","app":"hx-hako","urgency":3})")
            << QStringLiteral(R"([{"pid":1,"app":"hx-hako","cls":""}])") << false;
        QTest::newRow("hako in front")
            << QStringLiteral(R"({"kind":"progress","app":"hx-hako","urgency":1,"active":true})")
            << QStringLiteral(R"([{"pid":1,"app":"","cls":"HX-Hako"}])") << true;
    }
    void matches() {
        QFETCH(QString, card);
        QFETCH(QString, front);
        QFETCH(bool, expected);
        const QJSValue parse = js.globalObject().property(QStringLiteral("JSON")).property(QStringLiteral("parse"));
        const QJSValue r = inFront.call({parse.call({card}), parse.call({front})});
        QVERIFY2(!r.isError(), qPrintable(r.toString()));
        QCOMPARE(r.toBool(), expected);
    }

    void parsesTheScriptsJson() {
        const QVariantList l = frontAppsFromJson(R"([{"pid":12,"app":"mpv","cls":"mpv"},{"pid":0,"app":"","cls":""},7])");
        QCOMPARE(l.size(), 1);
        QCOMPARE(l.first().toMap().value(QStringLiteral("pid")).toLongLong(), 12);
        QCOMPARE(l.first().toMap().value(QStringLiteral("app")).toString(), QStringLiteral("mpv"));
        QVERIFY(frontAppsFromJson("not json").isEmpty());
    }

    // the real island: the video's pill goes when its player comes to the front and comes back when it leaves
    void pillFollowsThePlayerWindow() {
        QTemporaryDir dir;
        ProviderHub hub;
        auto *fake = new FakeProvider(QStringLiteral("mpris"));
        hub.addProvider(fake);
        fake->set({media(QStringLiteral("mpris/mpv"), QStringLiteral("mpv"), 4242, 100)});
        PageFocus pager(dir.filePath(QStringLiteral("pager.conf")));
        QQuickView view;
        view.engine()->addImportPath(QStringLiteral(ISLAND_QML_IMPORT));
        view.setInitialProperties({{QStringLiteral("hub"), QVariant::fromValue<QObject *>(&hub)},
                                   {QStringLiteral("pager"), QVariant::fromValue<QObject *>(&pager)},
                                   {QStringLiteral("settings"), QVariantMap{{QStringLiteral("hoverHoldMs"), 300}}}});
        view.resize(480, 640);
        view.loadFromModule("IslandUi", "IslandSurface");
        QQuickItem *island = view.rootObject();
        QVERIFY(island);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        auto shown = [&] { return island->property("shown").toString(); };

        QTRY_COMPARE(shown(), QStringLiteral("compact"));
        hub.setFrontApps({win(4242, QStringLiteral("mpv"), QStringLiteral("mpv"))}); // the player is focused
        QTRY_COMPARE(shown(), QStringLiteral("idle"));
        QCOMPARE(pager.compact(), QString());
        hub.setFrontApps({win(99, QStringLiteral("org.kde.konsole"), QStringLiteral("konsole"))}); // another window
        QTRY_COMPARE(shown(), QStringLiteral("compact"));
        hub.setFrontApps({win(0, QString(), QStringLiteral("mpv"))}); // fullscreen / maximised on the focused screen
        QTRY_COMPARE(shown(), QStringLiteral("idle"));
        hub.setFrontApps({}); // minimised, or another virtual desktop
        QTRY_COMPARE(shown(), QStringLiteral("compact"));

        // something that asks for the user shows even over its own app
        Card ask = makeCard(QStringLiteral("mpris/ask"), 2, 200);
        ask.kind = QStringLiteral("approval");
        ask.app = QStringLiteral("mpv");
        fake->set({media(QStringLiteral("mpris/mpv"), QStringLiteral("mpv"), 4242, 100), ask});
        hub.setFrontApps({win(4242, QStringLiteral("mpv"), QStringLiteral("mpv"))});
        QTRY_VERIFY(shown() != QLatin1String("idle"));
    }
};

QTEST_MAIN(TstFrontApps)
#include "tst_front_apps.moc"
