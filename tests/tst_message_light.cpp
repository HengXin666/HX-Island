// MessageLight (src/ui/message_light.cpp) against 岛仔's own tests of the light (daozai src/message_light.rs tests):
// the beam starts at the bottom's middle and reaches the screen's edge, it is fully out at the end, nothing is
// submitted before it lights or after it is out, it is symmetric, and it stays within REACH of the outline.
#include "ui/message_light.h"

#include <QElapsedTimer>
#include <QTest>

#include <array>
#include <cmath>

using island::MessageLight;

namespace {

// a resting 刘海 334 x 44 at (300, 0), shoulders 5 / 8, radius 12.5, as dzshape.js sections() + outline() build it
std::vector<QPointF> notch() {
    const double x0 = 300, y0 = 0, x1 = 634, y1 = 44, flare = 5, fh = 8, r = 12.5;
    std::vector<std::array<double, 3>> rows;
    for (int i = 0; i <= 14; ++i) {
        const double t = i / 14.0, wing = flare * std::pow(1 - t, 2.4);
        rows.push_back({y0 + fh * t, x0 - wing, x1 + wing});
    }
    rows.push_back({y1 - r, x0, x1});
    for (int j = 1; j <= 20; ++j) {
        const double a = j / 20.0 * 3.14159265358979323846 / 2;
        rows.push_back({y1 - r + r * std::sin(a), x0 + r - r * std::cos(a), x1 - r + r * std::cos(a)});
    }
    std::vector<QPointF> pts;
    for (const auto &row : rows)
        pts.emplace_back(row[2], row[0]);
    for (auto it = rows.rbegin(); it != rows.rend(); ++it)
        pts.emplace_back((*it)[1], (*it)[0]);
    return pts;
}

} // namespace

class TstMessageLight : public QObject {
    Q_OBJECT
private slots:
    void beamStartsAtTheCenterAndReachesTheScreenEdge() {
        const auto at = [](float t, float along) { return MessageLight::brightness(t, along, 1.0f, 200.0f, true); };
        QVERIFY(at(0.22f, 0.0f) > 0.5f && at(0.22f, 150.0f) < 0.05f);
        QVERIFY(at(0.85f, 190.0f) > 0.5f && at(0.85f, 0.0f) < 0.3f);
        QCOMPARE(at(0.0f, 0.0f), 0.0f);
        for (float along : {0.0f, 100.0f, 200.0f})
            QVERIFY2(at(float(MessageLight::kDuration), along) < 0.001f, "结束时必须完全熄灭");
    }

    void invisibleFramesSubmitNothing() {
        const auto outline = notch();
        for (bool moving : {false, true})
            for (float strength : {1.0f, MessageLight::kFollowUpStrength})
                for (float t : {0.0f, 0.5f, 1.54f}) {
                    const auto v = MessageLight::build(outline, 8, MessageLight::accent(QStringLiteral("wechat")),
                                                       strength, t, false, 1.0f, moving, 1.0f);
                    if (t == 0.5f)
                        QVERIFY(!v.empty());
                    else
                        QVERIFY2(v.empty(), qPrintable(QStringLiteral("t=%1 moving=%2").arg(t).arg(moving)));
                }
    }

    void symmetricAndWithinReach() {
        const auto outline = notch();
        const auto v = MessageLight::build(outline, 8, MessageLight::accent(QStringLiteral("qq")), 1.0f, 0.6f, false,
                                           1.0f, true, 1.0f);
        QVERIFY(!v.empty());
        QCOMPARE(v.size() % 3, size_t(0));
        double lit[2] = {0, 0};
        const double mid = (300 + 634) / 2.0;
        for (const auto &p : v) {
            QVERIFY(p.x >= 300 - 5 - MessageLight::kReach - 0.5 && p.x <= 634 + 5 + MessageLight::kReach + 0.5);
            QVERIFY(p.y <= 44 + MessageLight::kReach + 0.5);
            QVERIFY(p.r <= p.a && p.g <= p.a && p.b <= p.a); // premultiplied
            lit[p.x < mid ? 0 : 1] += p.a;
        }
        QVERIFY(std::abs(lit[0] - lit[1]) / std::max(1.0, lit[0] + lit[1]) < 0.05);
    }

    void fadeOutWhenOpen() {
        const auto v = MessageLight::build(notch(), 8, QColor(70, 203, 123), 1.0f, 0.5f, false, 0.0f, true, 1.0f);
        QVERIFY(v.empty());
    }

    // one frame's mesh is arithmetic on the render thread's sync: well under a 160 Hz frame (6.25 ms)
    void buildIsCheap() {
        const auto outline = notch();
        QElapsedTimer timer;
        timer.start();
        size_t n = 0;
        for (int i = 0; i < 100; ++i)
            n += MessageLight::build(outline, 8, QColor(70, 203, 123), 1.0f, 0.1f + i * 0.0145f, false, 1.0f, true, 1.0f).size();
        const double ms = timer.nsecsElapsed() / 1e6 / 100;
        qInfo("[message_light] %.3f ms a frame, %zu vertices on average", ms, n / 100);
        QVERIFY(n > 0);
        QVERIFY2(ms < 2.0, qPrintable(QString::number(ms)));
    }
};

QTEST_GUILESS_MAIN(TstMessageLight)
#include "tst_message_light.moc"
