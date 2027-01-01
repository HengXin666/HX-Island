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
        QVERIFY(after.size() < 60); // the release fades out in under two seconds, then nothing
        QVERIFY(!after.back().audible);
        for (float b : after.back().bands)
            QCOMPARE(b, 0.f);
    }

    // a beat switching on and off every 60 ms: the bars and the light follow its envelope, never a frame's jump
    void beatIsSmoothed() {
        Spectrum s(48000);
        std::vector<float> v;
        for (int burst = 0; burst < 30; ++burst) {
            const auto on = tone(900.f, 0.6f, 2880);
            v.insert(v.end(), on.begin(), on.end());
            v.insert(v.end(), 2880, 0.f);
        }
        std::vector<Spectrum::Frame> frames;
        s.push(v.data(), v.size(), [&](const Spectrum::Frame &f) { frames.push_back(f); });
        QVERIFY(frames.size() > 50);
        float maxRise = 0.f, maxFall = 0.f, low = 1.f, high = 0.f;
        for (std::size_t i = 1; i < frames.size(); ++i) {
            const float d = frames[i].bands[2] - frames[i - 1].bands[2];
            maxRise = std::max(maxRise, d);
            maxFall = std::max(maxFall, -d);
            if (i > frames.size() / 2) {
                low = std::min(low, frames[i].level);
                high = std::max(high, frames[i].level);
            }
        }
        QVERIFY2(maxRise < 0.3f, qPrintable(QString::number(maxRise)));
        QVERIFY2(maxFall < 0.1f, qPrintable(QString::number(maxFall)));
        QVERIFY2(high - low < 0.25f, qPrintable(QString::number(high - low))); // the light breathes, it does not blink
    }

    // a kick (80 Hz, 100 ms on, 400 ms off) over two seconds: the low light flashes on each kick and goes dark
    // between them, the mid and high lights stay dark; it rises within two frames
    void lightPulsesWithTheBeat() {
        Spectrum s(48000);
        std::vector<float> v;
        for (int kick = 0; kick < 4; ++kick) {
            const auto on = tone(80.f, 0.6f, 4800);
            v.insert(v.end(), on.begin(), on.end());
            v.insert(v.end(), 19200, 0.f);
        }
        std::vector<Spectrum::Frame> frames;
        s.push(v.data(), v.size(), [&](const Spectrum::Frame &f) { frames.push_back(f); });
        QVERIFY(frames.size() > 40);
        float peak = 0.f, trough = 1.f, other = 0.f;
        for (std::size_t i = 15; i < 45 && i < frames.size(); ++i) { // the second half second to the 1.5 s mark
            peak = std::max(peak, frames[i].light[0]);
            trough = std::min(trough, frames[i].light[0]);
            other = std::max({other, frames[i].light[1], frames[i].light[2]});
        }
        QVERIFY2(peak > 0.5f, qPrintable(QString::number(peak)));
        QVERIFY2(trough < 0.15f, qPrintable(QString::number(trough)));
        QVERIFY2(other < 0.25f, qPrintable(QString::number(other)));
        int risen = -1;
        for (std::size_t i = 0; i < frames.size() && risen < 0; ++i)
            if (frames[i].light[0] > 0.4f)
                risen = int(i);
        QVERIFY2(risen >= 0 && risen <= 3, qPrintable(QString::number(risen)));
    }

    // a steady tone: once the slow average has caught up, the light settles low instead of staying lit
    void steadySoundSettlesLow() {
        Spectrum s(48000);
        Spectrum::Frame last;
        const auto v = tone(900.f, 0.5f, 48000 * 4);
        s.push(v.data(), v.size(), [&](const Spectrum::Frame &f) { last = f; });
        QVERIFY(last.light[1] > 0.1f);  // still there
        QVERIFY(last.light[1] < 0.45f); // but calm
    }

    void levelAndBassFollowTheSound() {
        Spectrum quiet(48000), loud(48000), bass(48000), treble(48000);
        Spectrum::Frame q, l, b, t;
        const auto a = tone(300.f, 0.02f, 48000), c = tone(300.f, 0.5f, 48000);
        const auto lo = tone(80.f, 0.5f, 48000), hi = tone(5000.f, 0.5f, 48000);
        quiet.push(a.data(), a.size(), [&](const Spectrum::Frame &f) { q = f; });
        loud.push(c.data(), c.size(), [&](const Spectrum::Frame &f) { l = f; });
        bass.push(lo.data(), lo.size(), [&](const Spectrum::Frame &f) { b = f; });
        treble.push(hi.data(), hi.size(), [&](const Spectrum::Frame &f) { t = f; });
        QVERIFY(l.level > q.level + 0.3f);
        QVERIFY(b.bass > 0.7f);
        QVERIFY(t.bass < 0.1f);
    }

    // 氛围光 (#v1): the fine bands are log-spaced, cover 40 Hz .. 16 kHz, never empty, never overlap
    void fineEdgesAreLogSpacedAndStrictlyIncreasing() {
        for (int rate : {44100, 48000, 96000}) {
            const auto e = logBandEdges(rate, Spectrum::kSize, kFineBands, kFineLoHz, kFineHiHz);
            QCOMPARE(int(e.size()), kFineBands + 1);
            for (int b = 0; b < kFineBands; ++b)
                QVERIFY2(e[b] < e[b + 1], qPrintable(QStringLiteral("rate %1 band %2").arg(rate).arg(b)));
            QVERIFY(e.front() >= 1);
            QVERIFY(e.back() <= Spectrum::kSize / 2);
            const float binHz = float(rate) / Spectrum::kSize;
            QVERIFY(e.back() * binHz > 12000.f); // reaches the air band
            // log spacing: the top band is much wider than the bottom one
            QVERIFY(e[kFineBands] - e[kFineBands - 1] > 4 * (e[1] - e[0]));
        }
        // more bands than bins still yields one bin per band
        const auto tight = logBandEdges(8000, 64, 60, 40.f, 4000.f);
        for (std::size_t b = 0; b + 1 < tight.size(); ++b)
            QVERIFY(tight[b] < tight[b + 1]);
        QVERIFY(tight.back() <= 32);
    }

    void toneLightsItsFineBand_data() {
        QTest::addColumn<float>("hz");
        QTest::newRow("60 Hz") << 60.f;
        QTest::newRow("440 Hz") << 440.f;
        QTest::newRow("2 kHz") << 2000.f;
        QTest::newRow("9 kHz") << 9000.f;
    }
    void toneLightsItsFineBand() {
        QFETCH(float, hz);
        const int rate = 48000;
        Spectrum s(rate);
        Spectrum::Frame last;
        const auto v = tone(hz, 0.5f, rate);
        s.push(v.data(), v.size(), [&](const Spectrum::Frame &f) { last = f; });
        const auto e = logBandEdges(rate, Spectrum::kSize, kFineBands, kFineLoHz, kFineHiHz);
        const int bin = int(std::lround(hz * Spectrum::kSize / rate));
        int expected = 0;
        for (int b = 0; b < kFineBands; ++b)
            if (bin >= e[b] && bin < e[b + 1])
                expected = b;
        const int peak = int(std::max_element(last.fine.begin(), last.fine.end()) - last.fine.begin());
        QVERIFY2(std::abs(peak - expected) <= 1, qPrintable(QStringLiteral("peak %1 expected %2").arg(peak).arg(expected)));
        QVERIFY(last.fine[peak] > 0.5f);
    }

    void silenceClearsFineBands() {
        Spectrum s(48000);
        Spectrum::Frame last;
        const auto v = tone(300.f, 0.5f, 24000);
        s.push(v.data(), v.size(), [&](const Spectrum::Frame &f) { last = f; });
        const std::vector<float> quiet(48000 * 3, 0.f);
        s.push(quiet.data(), quiet.size(), [&](const Spectrum::Frame &f) { last = f; });
        for (float f : last.fine)
            QCOMPARE(f, 0.f);
        QVERIFY(!last.beat);
    }

    // a 120 BPM kick on a steady pad: about one beat per kick, none on the pad alone
    void kicksBeatAndPadDoesNot() {
        const int rate = 48000;
        Spectrum s(rate);
        int beats = 0;
        std::vector<float> pad = tone(1000.f, 0.15f, rate * 4);
        s.push(pad.data(), pad.size(), [&](const Spectrum::Frame &f) { beats += f.beat; });
        QCOMPARE(beats, 0);
        beats = 0;
        std::vector<float> song = tone(1000.f, 0.15f, rate * 4);
        for (int k = 0; k < 8; ++k) { // a 60 Hz kick every 0.5 s, 120 ms long, decaying
            const int at = k * rate / 2;
            for (int i = 0; i < rate * 12 / 100; ++i)
                song[at + i] += 0.8f * std::exp(-float(i) / (rate * 0.04f))
                                * std::sin(2.f * std::numbers::pi_v<float> * 60.f * float(i) / float(rate));
        }
        s.push(song.data(), song.size(), [&](const Spectrum::Frame &f) { beats += f.beat; });
        QVERIFY2(beats >= 6 && beats <= 9, qPrintable(QString::number(beats)));
    }

    void beatDetectorHasRefractoryAndFloor() {
        BeatDetector b(1000.f / 30.f);
        int n = 0;
        for (int i = 0; i < 30; ++i) // quiet bass: never
            n += b.push(i % 2 ? 0.1f : 0.02f);
        QCOMPARE(n, 0);
        b.reset();
        // a hit every frame for a second: at most one per refractory window
        for (int i = 0; i < 30; ++i)
            n += b.push(i % 2 ? 0.9f : 0.2f);
        QVERIFY(n >= 1);
        QVERIFY(n <= int(1000.f / BeatDetector::kRefractoryMs) + 1);
    }
};

QTEST_GUILESS_MAIN(TstSpectrum)
#include "tst_spectrum.moc"
