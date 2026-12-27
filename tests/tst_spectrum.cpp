// Spectrum: the song bars come from the sound itself (src/ui/spectrum.h)
#include <QtTest>

#include <cmath>
#include <numbers>
#include <vector>

#include "ui/spectrum.h"

using namespace island;

namespace {

std::vector<float> tone(float hz, float amplitude, int samples, int rate = 48000) {
    std::vector<float> v(samples);
    for (int i = 0; i < samples; ++i)
        v[i] = amplitude * std::sin(2.f * std::numbers::pi_v<float> * hz * float(i) / float(rate));
    return v;
}

int loudest(const Spectrum::Frame &f) { return int(std::max_element(f.bands.begin(), f.bands.end()) - f.bands.begin()); }

} // namespace

class TstSpectrum : public QObject {
    Q_OBJECT
private slots:
    void toneLightsItsBand_data() {
        QTest::addColumn<float>("hz");
        QTest::addColumn<int>("band");
        QTest::newRow("bass") << 90.f << 0;
        QTest::newRow("low mid") << 300.f << 1;
        QTest::newRow("mid") << 900.f << 2;
        QTest::newRow("presence") << 2200.f << 3;
        QTest::newRow("air") << 6000.f << 4;
    }
    void toneLightsItsBand() {
        QFETCH(float, hz);
        QFETCH(int, band);
        Spectrum s(48000);
        Spectrum::Frame last;
        int frames = 0;
        const auto v = tone(hz, 0.5f, 48000);
        s.push(v.data(), v.size(), [&](const Spectrum::Frame &f) { last = f; ++frames; });
        QCOMPARE(frames, 30); // one second at 30 frames a second
        QVERIFY(last.audible);
        QCOMPARE(loudest(last), band);
        QVERIFY(last.bands[band] > 0.7f);
    }

    void louderIsTaller() {
        Spectrum quiet(48000), loud(48000);
        Spectrum::Frame q, l;
        const auto a = tone(300.f, 0.02f, 24000), b = tone(300.f, 0.4f, 24000);
        quiet.push(a.data(), a.size(), [&](const Spectrum::Frame &f) { q = f; });
        loud.push(b.data(), b.size(), [&](const Spectrum::Frame &f) { l = f; });
        QVERIFY(l.bands[1] > q.bands[1] + 0.2f);
    }

    void silenceDrawsNothing() {
        Spectrum s(48000);
        int frames = 0;
        const std::vector<float> zero(48000, 0.f);
        s.push(zero.data(), zero.size(), [&](const Spectrum::Frame &) { ++frames; });
        QCOMPARE(frames, 0);
        QVERIFY(!s.audible());
    }

    void soundThenSilenceStopsWithOneFlatFrame() {
        Spectrum s(48000);
        const auto v = tone(900.f, 0.5f, 24000);
        s.push(v.data(), v.size(), [](const Spectrum::Frame &) {});
        QVERIFY(s.audible());
        std::vector<Spectrum::Frame> after;
        const std::vector<float> zero(48000 * 2, 0.f);
        s.push(zero.data(), zero.size(), [&](const Spectrum::Frame &f) { after.push_back(f); });
        QVERIFY(!s.audible());
        QVERIFY(!after.empty());
        QVERIFY(after.size() < 30); // the fall and half a second of quiet, under a second, then nothing
        QVERIFY(!after.back().audible);
        for (float b : after.back().bands)
            QCOMPARE(b, 0.f);
    }
};

QTEST_GUILESS_MAIN(TstSpectrum)
#include "tst_spectrum.moc"
