// Ambient light: colours come from the cover, the halo is soft and fits its room, each halo follows its band
#include <QtTest>

#include <QPainter>

#include <cmath>

#include "ui/ambient.h"
#include "ui/art_palette.h"
#include "ui/glow_provider.h"

using namespace island;

class TstAmbient : public QObject {
    Q_OBJECT
private slots:
    void paletteTakesTheCoversHues() {
        QImage img(32, 32, QImage::Format_RGB32);
        img.fill(QColor(20, 20, 20));
        QPainter p(&img);
        p.fillRect(0, 0, 16, 32, QColor(220, 40, 40));  // red half
        p.fillRect(16, 0, 16, 20, QColor(40, 60, 220)); // smaller blue block
        p.end();
        const QList<QColor> c = artPalette(img);
        QCOMPARE(c.size(), 3);
        QVERIFY(c[0].hslHue() < 20 || c[0].hslHue() > 340);  // red first: the largest area
        QVERIFY(c[1].hslHue() > 200 && c[1].hslHue() < 260); // then blue
        for (const QColor &x : c) {
            QVERIFY(x.hslSaturationF() <= 0.43f); // softened: a tint, not the raw cover colour
            QVERIFY(x.lightnessF() >= 0.57f);
        }
    }

    void greyCoverGivesGrey() {
        QImage img(32, 32, QImage::Format_RGB32);
        img.fill(QColor(90, 90, 90));
        const QList<QColor> c = artPalette(img);
        QCOMPARE(c.size(), 3);
        QVERIFY(c[0].hslSaturationF() < 0.05f);
        QVERIFY(artPalette(QImage()).isEmpty());
    }

    void haloFallsOffAndFits() {
        const QImage img = glowImage(QColor(255, 200, 100), 18, 16, 6);
        QCOMPARE(img.width(), 2 * (18 + 16) + 2);
        QCOMPARE(img.height(), 2 * (18 + 6) + 2);
        const int cx = img.width() / 2, cy = img.height() / 2;
        const int inside = qAlpha(img.pixel(cx, cy));
        QVERIFY(inside > 100 && inside < 160);                        // filled under the island, low peak
        QVERIFY(qAlpha(img.pixel(0, cy)) < 6);                       // gone at the sideways edge
        QVERIFY(qAlpha(img.pixel(cx, 0)) < 6);                       // and at the short vertical edge
        QVERIFY(qAlpha(img.pixel(cx - 18 - 8, cy)) > qAlpha(img.pixel(cx - 18 - 14, cy))); // monotone falloff
    }

    void silenceIsDark() {
        for (const GlowLayer &g : ambientLayers({0.f, 0.f, 0.f}))
            QCOMPARE(g.opacity, 0.f);
    }

    // each halo answers its own band: a kick lights the halo under the island and pushes it out and down
    void eachHaloFollowsItsBand() {
        const auto kick = ambientLayers({1.f, 0.f, 0.f});
        QCOMPARE(kick[1].opacity, 1.f);
        QCOMPARE(kick[0].opacity, 0.f);
        QCOMPARE(kick[2].opacity, 0.f);
        QVERIFY(kick[1].grow > 8.f && kick[1].dy > 3.f);
        const auto hat = ambientLayers({0.f, 0.f, 1.f});
        QCOMPARE(hat[2].opacity, 1.f);
        QVERIFY(hat[2].dx > ambientLayers({0.f, 0.f, 0.2f})[2].dx); // a harder hit reaches further out
        QVERIFY(ambientLayers({0.f, 1.f, 0.f})[0].dx < 0.f);         // mids on the left
    }

    void staysInItsRoom() {
        for (float v : {0.f, 0.3f, 1.f, 2.f})
            for (const GlowLayer &g : ambientLayers({v, v, v}))
                QVERIFY(g.opacity <= 1.f && std::abs(g.dx) <= 16.f && g.dy <= 6.f && g.grow <= 12.f);
    }
};

QTEST_GUILESS_MAIN(TstAmbient)
#include "tst_ambient.moc"
