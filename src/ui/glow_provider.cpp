#include "ui/glow_provider.h"

#include <QColor>
#include <QUrlQuery>

#include <algorithm>
#include <cmath>

namespace island {

namespace {
constexpr float kPeak = 0.55f; // alpha at the island's edge: the light is a tint, never a lamp
}

GlowProvider::GlowProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}

QImage glowImage(const QColor &color, int radius, int bleedX, int bleedY) {
    radius = std::clamp(radius, 1, 64);
    bleedX = std::clamp(bleedX, 1, 64);
    bleedY = std::clamp(bleedY, 1, 64);
    const int w = 2 * (radius + bleedX) + 2, h = 2 * (radius + bleedY) + 2;
    QImage img(w, h, QImage::Format_ARGB32_Premultiplied);
    const float cx = w / 2.f, cy = h / 2.f;
    const float sx = bleedX / 2.4f, sy = bleedY / 2.4f; // the halo is near zero at the bleed's end
    for (int y = 0; y < h; ++y) {
        auto *line = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < w; ++x) {
            // offset from the nearest point of the rounded square (1 px of straight edge each side of the centre)
            const float qx = std::abs(x + 0.5f - cx) - 1.f, qy = std::abs(y + 0.5f - cy) - 1.f;
            float vx = 0.f, vy = 0.f;
            if (qx > 0.f && qy > 0.f) {
                const float len = std::hypot(qx, qy);
                const float out = std::max(len - radius, 0.f) / len;
                vx = qx * out;
                vy = qy * out;
            } else {
                vx = std::max(qx - radius, 0.f);
                vy = std::max(qy - radius, 0.f);
            }
            const float a = kPeak * std::exp(-0.5f * (vx * vx / (sx * sx) + vy * vy / (sy * sy)));
            const int alpha = int(std::lround(a * 255.f));
            line[x] = qRgba(color.red() * alpha / 255, color.green() * alpha / 255, color.blue() * alpha / 255, alpha);
        }
    }
    return img;
}

QImage GlowProvider::requestImage(const QString &id, QSize *size, const QSize &) {
    const qsizetype q = id.indexOf(QLatin1Char('?'));
    const QUrlQuery query(q < 0 ? QString() : id.mid(q + 1));
    const QColor color = QColor::fromString(QLatin1Char('#') + id.left(q));
    const QImage img = glowImage(color.isValid() ? color : QColor(Qt::white),
                                 query.queryItemValue(QStringLiteral("r")).toInt(),
                                 query.queryItemValue(QStringLiteral("x")).toInt(),
                                 query.queryItemValue(QStringLiteral("y")).toInt());
    if (size)
        *size = img.size();
    return img;
}

} // namespace island
