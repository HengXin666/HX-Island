// Ambient light: colours come from the cover, the halo is soft and fits its room, the halos never jump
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

    // 30 frames a second for a minute of a song that swings between quiet and loud: halos stay in their bounds and
    // move at most a little per frame
    void halosMoveSmoothly() {
        auto prev = ambientLayers(0.f, 0.f, 0.0);
        for (int f = 1; f < 30 * 60; ++f) {
            const double t = f / 30.0;
            const float level = 0.5f + 0.4f * float(std::sin(t * 1.3)); // already smoothed by Spectrum
            const auto now = ambientLayers(level, 0.5f * level, t);
            for (int i = 0; i < kGlowLayers; ++i) {
                QVERIFY(now[i].opacity >= 0.f && now[i].opacity <= 1.f);
                QVERIFY(std::abs(now[i].dx) <= 16.f && std::abs(now[i].dy) <= 6.f && now[i].grow <= 12.f);
                if (f > 1) {
                    QVERIFY(std::abs(now[i].opacity - prev[i].opacity) < 0.05f);
                    QVERIFY(std::abs(now[i].dx - prev[i].dx) < 0.5f);
                }
            }
            prev = now;
        }
    }

    void quietSongStillBreathes() {
        float lo = 1.f, hi = 0.f;
        for (int f = 0; f < 30 * 12; ++f) {
            const float o = ambientLayers(0.f, 0.f, f / 30.0)[1].opacity;
            lo = std::min(lo, o);
            hi = std::max(hi, o);
        }
        QVERIFY(lo > 0.1f);     // visible
        QVERIFY(hi - lo > 0.04f); // and moving, slowly
        QVERIFY(ambientLayers(1.f, 1.f, 0)[1].opacity > hi); // a loud song is brighter
    }
};

QTEST_GUILESS_MAIN(TstAmbient)
#include "tst_ambient.moc"
