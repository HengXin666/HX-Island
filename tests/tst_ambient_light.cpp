// 音乐氛围光 (#v1): AmbientLight asks AudioLevels for sound only while a song plays and the effect is on; a paused
// song, the effect turned off, or the light going away leaves no capture running (qml/AmbientLight.qml)
#include <QtTest>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QSet>

#include "ui/edge_light_window.h"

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

// HX-UI-Qt's HxAudioAnalyzer as AmbientLight reads it (bands, beatPulse, rms, bass, and its beat signal)
class FakeAnalyzer : public QObject {
    Q_OBJECT
    Q_PROPERTY(QList<float> bands MEMBER bands NOTIFY frameChanged)
    Q_PROPERTY(qreal beatPulse MEMBER beatPulse NOTIFY frameChanged)
    Q_PROPERTY(qreal rms MEMBER rms NOTIFY frameChanged)
    Q_PROPERTY(qreal bass MEMBER bass NOTIFY frameChanged)
public:
    QList<float> bands = QList<float>(64, 0.4f);
    qreal beatPulse = 0;
    qreal rms = 0.2;
    qreal bass = 0.3;
signals:
    void frameChanged();
    void beat(qreal strength);
};

QList<qreal> barHeights(QObject *light) {
    QList<qreal> out;
    QObject *rep = light->findChild<QObject *>(QStringLiteral("bars"));
    if (!rep)
        return out;
    const int n = rep->property("count").toInt();
    for (int i = 0; i < n; ++i) {
        QQuickItem *it = nullptr;
        QMetaObject::invokeMethod(rep, "itemAt", Q_RETURN_ARG(QQuickItem *, it), Q_ARG(int, i));
        out << (it ? it->height() : -1);
    }
    return out;
}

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

    // #173, from the user's eyes: on a screen edge every bar jumps on the beat (none skipped), bars are bars (a bar
    // about every 14 px, at least 3 px wide), 200 % intensity is really more, and the sensitivity scales the bands.
    // Fed by HX-UI-Qt's analyzer (AudioLevels.analyzer), whose kicks also start the rings.
    void everyBarKicksOnTheBeat() {
        QQmlEngine engine;
        FakeAudio audio;
        FakeAnalyzer an;
        QQmlComponent c(&engine, QUrl::fromLocalFile(QStringLiteral(ISLAND_QML_DIR "/AmbientLight.qml")));
        QVERIFY2(c.isReady(), qPrintable(c.errorString()));
        std::unique_ptr<QObject> light(c.createWithInitialProperties(
            {{QStringLiteral("audio"), QVariant::fromValue<QObject *>(&audio)},
             {QStringLiteral("analyzer"), QVariant::fromValue<QObject *>(&an)},
             {QStringLiteral("style"), QStringLiteral("bars")},
             {QStringLiteral("track"), QStringLiteral("line")},
             {QStringLiteral("width"), 1400}, {QStringLiteral("height"), 96},
             {QStringLiteral("lineFrom"), QPointF(1400, 96)}, {QStringLiteral("lineTo"), QPointF(0, 96)},
             {QStringLiteral("inward"), QPointF(0, -1)}, {QStringLiteral("reach"), 76},
             {QStringLiteral("card"), QVariantMap{{QStringLiteral("id"), QStringLiteral("mpris/x")}}}}));
        QVERIFY(light);
        QVERIFY(light->property("live").toBool());
        QCOMPARE(light->property("samples").toInt(), 100); // 1400 px / 14
        const QList<qreal> calm = barHeights(light.get());
        QCOMPARE(calm.size(), 100);
        QObject *rep = light->findChild<QObject *>(QStringLiteral("bars"));
        QQuickItem *first = nullptr;
        QMetaObject::invokeMethod(rep, "itemAt", Q_RETURN_ARG(QQuickItem *, first), Q_ARG(int, 0));
        QVERIFY(first && first->width() >= 3);

        an.beatPulse = 1;
        emit an.frameChanged();
        const QList<qreal> hit = barHeights(light.get());
        QCOMPARE(hit.size(), calm.size());
        for (int i = 0; i < hit.size(); ++i)
            QVERIFY2(hit[i] > calm[i] * 1.3, qPrintable(QStringLiteral("bar %1 skipped the beat: %2 -> %3").arg(i).arg(calm[i]).arg(hit[i])));

        // intensity 200 %: longer bars than 100 %
        light->setProperty("intensity", 1.0);
        const qreal at100 = barHeights(light.get()).value(50);
        light->setProperty("intensity", 2.0);
        QCOMPARE(light->property("k").toReal(), 2.0);
        QVERIFY(barHeights(light.get()).value(50) > at100 * 1.3);

        // sensitivity 2 doubles what was measured
        QVariant v1, v2;
        QMetaObject::invokeMethod(light.get(), "bandAt", Q_RETURN_ARG(QVariant, v1), Q_ARG(QVariant, 0.5));
        light->setProperty("sensitivity", 2.0);
        QMetaObject::invokeMethod(light.get(), "bandAt", Q_RETURN_ARG(QVariant, v2), Q_ARG(QVariant, 0.5));
        QCOMPARE(v2.toReal(), 2 * v1.toReal());

        // HX-UI-Qt's kick starts a ring
        light->setProperty("style", QStringLiteral("ring"));
        const int before = light->property("rippleNext").toInt();
        emit an.beat(0.8);
        QCOMPARE(light->property("rippleNext").toInt(), before + 1);
    }

    // 全屏 / 下半屏 / edges: the layer-shell surface's size for each placement on a 2560 x 1440 screen
    void surfaceSizes() {
        using island::EdgeLightWindow;
        const QSize scr(2560, 1440);
        QCOMPARE(EdgeLightWindow::surfaceSize(QStringLiteral("full"), scr, 96), QSize(2560, 1440));
        QCOMPARE(EdgeLightWindow::surfaceSize(QStringLiteral("lower"), scr, 96), QSize(2560, 720));
        QCOMPARE(EdgeLightWindow::surfaceSize(QStringLiteral("bottom"), scr, 96), QSize(2560, 96));
        QCOMPARE(EdgeLightWindow::surfaceSize(QStringLiteral("top"), scr, 96), QSize(2560, 96));
        QCOMPARE(EdgeLightWindow::surfaceSize(QStringLiteral("left"), scr, 96), QSize(96, 1440));
        QCOMPARE(EdgeLightWindow::surfaceSize(QStringLiteral("right"), scr, 96), QSize(96, 1440));
        QCOMPARE(EdgeLightWindow::surfaceSize(QStringLiteral("lower"), QSize(1920, 1081), 96), QSize(1920, 541));
    }
};

QTEST_MAIN(TstAmbientLight)
#include "tst_ambient_light.moc"
