// 音乐氛围光 (#v1): AmbientLight asks AudioLevels for sound only while a song plays and the effect is on; a paused
// song, the effect turned off, or the light going away leaves no capture running (qml/AmbientLight.qml)
#include <QtTest>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QSet>

namespace {

class FakeAudio : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available MEMBER available CONSTANT)
    Q_PROPERTY(bool audible MEMBER audible CONSTANT)
    Q_PROPERTY(QList<qreal> fine MEMBER fine CONSTANT)
    Q_PROPERTY(qreal level MEMBER level CONSTANT)
    Q_PROPERTY(qreal bass MEMBER bass CONSTANT)
    Q_PROPERTY(int beats MEMBER beats NOTIFY beatsChanged)
public:
    bool available = true;
    bool audible = true;
    QList<qreal> fine = QList<qreal>(32, 0.5);
    qreal level = 0.5;
    qreal bass = 0.5;
    int beats = 0;
    QSet<QObject *> viewers;
    int requests = 0;
    Q_INVOKABLE void request(QObject *viewer, bool on, const QString &) {
        ++requests;
        if (on)
            viewers.insert(viewer);
        else
            viewers.remove(viewer);
    }
signals:
    void beatsChanged();
};

} // namespace

class TstAmbientLight : public QObject {
    Q_OBJECT
private slots:
    void capturesOnlyWhilePlaying_data() {
        QTest::addColumn<QString>("style");
        for (const char *s : {"ring", "halo", "ripple", "bars", "ribbon", "sparkle"})
            QTest::newRow(s) << QString::fromLatin1(s);
    }
    void capturesOnlyWhilePlaying() {
        QFETCH(QString, style);
        QQmlEngine engine;
        FakeAudio audio;
        QQmlComponent c(&engine, QUrl::fromLocalFile(QStringLiteral(ISLAND_QML_DIR "/AmbientLight.qml")));
        QVERIFY2(c.isReady(), qPrintable(c.errorString()));
        std::unique_ptr<QObject> light(c.createWithInitialProperties(
            {{QStringLiteral("audio"), QVariant::fromValue<QObject *>(&audio)},
             {QStringLiteral("style"), style},
             {QStringLiteral("islandBox"), QRectF(100, 0, 160, 30)},
             {QStringLiteral("width"), 360},
             {QStringLiteral("height"), 60}}));
        QVERIFY(light);
        // nothing playing: no request at all
        QCOMPARE(audio.requests, 0);
        QVERIFY(audio.viewers.isEmpty());
        QVERIFY(!light->property("live").toBool());

        // a song plays: one viewer, and the light is drawn
        light->setProperty("card", QVariantMap{{QStringLiteral("id"), QStringLiteral("mpris/x")}});
        QCOMPARE(audio.viewers.size(), 1);
        QVERIFY(light->property("live").toBool());
        QCOMPARE(light->property("points").toList().size(), light->property("samples").toInt());

        // paused (the island drops a paused song's card): the capture is released
        light->setProperty("card", QVariant());
        QVERIFY(audio.viewers.isEmpty());
        QVERIFY(!light->property("live").toBool());

        // playing again, then the effect turned off in the settings: released
        light->setProperty("card", QVariantMap{{QStringLiteral("id"), QStringLiteral("mpris/x")}});
        QCOMPARE(audio.viewers.size(), 1);
        light->setProperty("on", false);
        QVERIFY(audio.viewers.isEmpty());

        // on again, then the light goes away with the song still playing: released
        light->setProperty("on", true);
        QCOMPARE(audio.viewers.size(), 1);
        light.reset();
        QVERIFY(audio.viewers.isEmpty());
    }

    // beats while paused start nothing (no ripple, no sparks: no animation runs with nothing to show)
    void beatsWhilePausedDoNothing() {
        QQmlEngine engine;
        FakeAudio audio;
        QQmlComponent c(&engine, QUrl::fromLocalFile(QStringLiteral(ISLAND_QML_DIR "/AmbientLight.qml")));
        std::unique_ptr<QObject> light(c.createWithInitialProperties(
            {{QStringLiteral("audio"), QVariant::fromValue<QObject *>(&audio)}, {QStringLiteral("style"), QStringLiteral("ripple")}}));
        QVERIFY(light);
        audio.beats = 3;
        emit audio.beatsChanged();
        QCOMPARE(light->property("rippleNext").toInt(), 0);
    }
};

QTEST_MAIN(TstAmbientLight)
#include "tst_ambient_light.moc"
