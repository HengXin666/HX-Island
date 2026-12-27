#include "ui/art_palette.h"

#include <QImageReader>
#include <QUrl>

#include <algorithm>
#include <array>

namespace island {

namespace {
constexpr int kHues = 12;           // 30 degree buckets
constexpr int kSample = 32;         // px the cover is decoded at
constexpr float kMaxSaturation = 0.40f;
constexpr int kCacheSize = 16;

QColor soften(const QColor &c) {
    float h, s, l, a;
    c.getHslF(&h, &s, &l, &a);
    return QColor::fromHslF(std::max(h, 0.f), std::min(s, kMaxSaturation), std::clamp(l, 0.58f, 0.72f));
}
} // namespace

QList<QColor> artPalette(const QImage &image, int count) {
    if (image.isNull() || count <= 0)
        return {};
    const QImage img = image.convertToFormat(QImage::Format_RGB32);
    struct Bucket {
        float weight = 0, r = 0, g = 0, b = 0;
    };
    std::array<Bucket, kHues> buckets{};
    Bucket grey;
    for (int y = 0; y < img.height(); ++y) {
        const auto *line = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            const QColor c = QColor::fromRgb(line[x]);
            float h, s, v, a;
            c.getHsvF(&h, &s, &v, &a);
            const float chroma = s * v; // how colourful: dark and washed out pixels count little
            Bucket &b = h < 0 || chroma < 0.12f ? grey : buckets[std::min(kHues - 1, int(h * kHues))];
            const float w = h < 0 || chroma < 0.12f ? 0.25f : chroma;
            b.weight += w;
            b.r += w * c.redF();
            b.g += w * c.greenF();
            b.b += w * c.blueF();
        }
    }
    std::array<int, kHues> order{};
    for (int i = 0; i < kHues; ++i)
        order[i] = i;
    std::sort(order.begin(), order.end(), [&](int a, int b) { return buckets[a].weight > buckets[b].weight; });
    const float total = grey.weight + [&] {
        float t = 0;
        for (const Bucket &b : buckets)
            t += b.weight;
        return t;
    }();
    QList<QColor> out;
    for (int i = 0; i < kHues && out.size() < count; ++i) {
        const Bucket &b = buckets[order[i]];
        if (b.weight < 0.04f * total) // a speck of colour is not the cover's colour
            break;
        out.append(soften(QColor::fromRgbF(b.r / b.weight, b.g / b.weight, b.b / b.weight)));
    }
    if (out.isEmpty()) {
        if (grey.weight <= 0)
            return {};
        out.append(soften(QColor::fromRgbF(grey.r / grey.weight, grey.g / grey.weight, grey.b / grey.weight)));
    }
    for (int i = 0; out.size() < count; ++i) { // fewer hues than halos: neighbours share, a touch lighter
        float h, s, l, a;
        out.at(i).getHslF(&h, &s, &l, &a);
        out.append(QColor::fromHslF(std::max(h, 0.f), s, std::min(l + 0.05f, 0.77f)));
    }
    return out;
}

QStringList ArtPalette::colors(const QString &url) {
    if (const auto it = m_cache.constFind(url); it != m_cache.constEnd())
        return *it;
    const QUrl u(url);
    const QString path = u.scheme() == QLatin1String("qrc") ? QLatin1Char(':') + u.path()
                         : u.isLocalFile()                  ? u.toLocalFile()
                                                            : QString();
    QStringList hex;
    if (!path.isEmpty()) {
        QImageReader reader(path);
        reader.setAutoTransform(true);
        if (reader.size().isValid())
            reader.setScaledSize(QSize(kSample, kSample));
        for (const QColor &c : artPalette(reader.read()))
            hex.append(c.name());
    }
    if (m_cache.size() >= kCacheSize)
        m_cache.clear();
    m_cache.insert(url, hex);
    return hex;
}

} // namespace island
