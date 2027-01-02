#include "ui/message_light.h"

#include <QCoreApplication>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QSGGeometryNode>
#include <QSGVertexColorMaterial>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace island {

namespace {

// daozai src/message_light.rs GLOW: (distance from the outline, brightness); positive is outside the island
constexpr std::pair<float, float> kGlow[9] = {
    {MessageLight::kReach, 0.0f}, {10.0f, 0.05f}, {6.0f, 0.14f}, {3.0f, 0.22f}, {0.0f, 0.28f},
    {-1.5f, 0.34f}, {-4.0f, 0.19f}, {-7.0f, 0.05f}, {-9.5f, 0.0f},
};

float clamp01(float x) { return std::clamp(x, 0.0f, 1.0f); }
float lerp(float a, float b, float t) { return a + (b - a) * t; }
// daozai src/anim.rs smoothstep (remap clamps; a > b runs backwards)
float smoothstep(float a, float b, float x) {
    const float d = b - a;
    const float t = std::abs(d) < 1e-6f ? (x >= b ? 1.0f : 0.0f) : clamp01((x - a) / d);
    return t * t * (3.0f - 2.0f * t);
}

struct Edge {
    QPointF pos;
    QPointF normal;
    float along;
};

} // namespace

MessageLight::MessageLight(QQuickItem *parent) : QQuickItem(parent) {
    setFlag(ItemHasContents, true);
    clock_.start();
}

void MessageLight::setOutline(const QJSValue &v) {
    outlineJs_ = v;
    outline_.clear();
    if (v.isArray()) {
        const int n = v.property(QStringLiteral("length")).toInt();
        outline_.reserve(n);
        for (int i = 0; i < n; ++i) {
            const QJSValue p = v.property(quint32(i));
            outline_.emplace_back(p.property(QStringLiteral("x")).toNumber(), p.property(QStringLiteral("y")).toNumber());
        }
    }
    emit outlineChanged();
    if (running_ || frozen_ >= 0)
        update();
}

#define ML_SETTER(name, member, type)                                                                                  \
    void MessageLight::name(type v) {                                                                                  \
        if (member == v)                                                                                               \
            return;                                                                                                    \
        member = v;                                                                                                    \
        emit shapeChanged();                                                                                           \
        if (running_ || frozen_ >= 0)                                                                                  \
            update();                                                                                                  \
    }
ML_SETTER(setFlareH, flareH_, qreal)
ML_SETTER(setFade, fade_, qreal)
ML_SETTER(setFeather, feather_, qreal)
ML_SETTER(setMoving, moving_, bool)
ML_SETTER(setLightSkin, lightSkin_, bool)
#undef ML_SETTER

QColor MessageLight::accent(const QString &app) {
    if (app == QLatin1String("wechat"))
        return QColor(70, 203, 123);
    if (app == QLatin1String("qq"))
        return QColor(62, 172, 248);
    return QColor(190, 208, 255);
}

int MessageLight::play(const QString &app) {
    const double t = now();
    const bool followUp = t - last_ < kFollowUp;
    last_ = t;
    playAt_ = t;
    frozen_ = -1;
    color_ = accent(app);
    strength_ = followUp ? kFollowUpStrength : 1.0f;
    setRunning(true);
    update();
    return followUp ? 2 : 1;
}

void MessageLight::freezeAt(const QString &app, double t) {
    color_ = accent(app);
    strength_ = 1.0f;
    frozen_ = std::max(0.0, t);
    setRunning(false);
    update();
}

void MessageLight::stop() {
    frozen_ = -1;
    playAt_ = -1;
    setRunning(false);
    update();
}

// while it plays, one update per frame the window draws anyway (afterAnimating), so the light runs at the display's
// own rate and stops asking for frames the moment it is out
void MessageLight::setRunning(bool on) {
    if (on == running_)
        return;
    running_ = on;
    QObject::disconnect(frames_);
    if (on && window())
        frames_ = connect(window(), &QQuickWindow::afterAnimating, this, &MessageLight::tick);
    emit activeChanged();
}

void MessageLight::tick() {
    if (elapsed() >= kDuration)
        setRunning(false);
    update();
}

void MessageLight::itemChange(ItemChange change, const ItemChangeData &data) {
    if (change == ItemSceneChange) {
        QObject::disconnect(frames_);
        if (running_ && data.window)
            frames_ = connect(data.window, &QQuickWindow::afterAnimating, this, &MessageLight::tick);
    }
    QQuickItem::itemChange(change, data);
}

float MessageLight::brightness(float t, float along, float depth, float half, bool moving) {
    if (!moving)
        return 0.5f * smoothstep(0.0f, 0.25f, t) * (1.0f - smoothstep(0.5f, 1.4f, t)) * smoothstep(0.2f, 1.0f, depth);
    const float u = clamp01((t - kStart) / kTravel);
    const float eased = u < 0.5f ? 2.0f * u * u : 1.0f - 2.0f * (1.0f - u) * (1.0f - u);
    const float behind = eased * (half + 70.0f) - std::abs(along);
    float beam = behind < 0.0f ? std::exp(-behind * behind / 190.0f) : std::exp(-behind / 52.0f);
    beam *= smoothstep(kStart, 0.20f, t) * (1.0f - smoothstep(0.95f, 1.12f, t));
    // 光走过的地方留一层很淡的余光，随后熄灭
    const float rest = 0.2f * smoothstep(0.1f, 0.5f, t) * (1.0f - smoothstep(0.8f, 1.5f, t)) * smoothstep(0.1f, 1.0f, depth)
                       * smoothstep(0.0f, 12.0f, behind);
    return beam + rest;
}

std::vector<MessageLight::Vertex> MessageLight::build(const std::vector<QPointF> &corners, qreal flareH, QColor color,
                                                      float strength, float t, bool lightSkin, float opacity,
                                                      bool moving, float feather) {
    std::vector<Vertex> out;
    if (corners.size() < 3)
        return out;
    // Form::edges: the outline re-sampled every 2 px; `along` is the signed path length to the bottom's middle
    std::vector<std::pair<QPointF, float>> points;
    float length = 0;
    double top = corners.front().y(), bottom = top;
    for (size_t i = 0; i + 1 < corners.size(); ++i) {
        const QPointF a = corners[i], b = corners[i + 1];
        top = std::min(top, a.y());
        bottom = std::max(bottom, a.y());
        const float d = float(std::hypot(b.x() - a.x(), b.y() - a.y()));
        if (d < 1e-4f)
            continue;
        const int steps = int(std::ceil(d / 2.0f));
        for (int s = 0; s < steps; ++s) {
            const float k = float(s) / float(steps);
            points.emplace_back(a + (b - a) * k, length + d * k);
        }
        length += d;
    }
    top = std::min(top, corners.back().y());
    bottom = std::max(bottom, corners.back().y());
    points.emplace_back(corners.back(), length);
    const float half = length * 0.5f;
    const float height = float(std::max(1.0, bottom - top));
    const size_t end = points.size() - 1;
    std::vector<Edge> edges;
    edges.reserve(points.size());
    for (size_t i = 0; i < points.size(); ++i) {
        QPointF d = points[std::min(i + 1, end)].first - points[i == 0 ? 0 : i - 1].first;
        const double l = std::hypot(d.x(), d.y());
        d = l > 1e-9 ? d / l : QPointF(0, 0);
        edges.push_back({points[i].first, QPointF(d.y(), -d.x()), points[i].second - half});
    }
    std::vector<float> power(edges.size());
    for (size_t i = 0; i < edges.size(); ++i) {
        const float depth = float(edges[i].pos.y() - top) / height;
        power[i] = clamp01(brightness(t, edges[i].along, depth, half, moving) * strength * kIntensity) * opacity;
    }
    const float rgb[3] = {float(color.red()), float(color.green()), float(color.blue())};
    const auto tint = [&](float v, float alpha, float white) {
        // 浅色岛体上白光看不见，改用略深的来源色；直接按显示空间预乘
        const float w = lightSkin ? 0.0f : v * v * white;
        const float shade = lightSkin ? 0.82f : 1.0f;
        const float a = v * alpha;
        Vertex x{0, 0, 0, 0, 0, 0};
        x.r = (unsigned char)std::lround(std::clamp(lerp(rgb[0] * shade, 255.0f, w) * a, 0.0f, 255.0f));
        x.g = (unsigned char)std::lround(std::clamp(lerp(rgb[1] * shade, 255.0f, w) * a, 0.0f, 255.0f));
        x.b = (unsigned char)std::lround(std::clamp(lerp(rgb[2] * shade, 255.0f, w) * a, 0.0f, 255.0f));
        x.a = (unsigned char)std::lround(std::clamp(255.0f * a, 0.0f, 255.0f));
        return x;
    };
    const auto strip = [&](const std::pair<float, float> *rings, int n, float white) {
        std::vector<Vertex> grid(edges.size() * size_t(n));
        for (size_t i = 0; i < edges.size(); ++i) {
            const Edge &e = edges[i];
            // 肩部向内凹，柔光贴近屏幕边时收窄，避免网格自己交叠
            const float room = flareH > 0 ? clamp01(float(e.pos.y() - top) / std::max(0.1f, float(flareH) * 2.0f)) : 1.0f;
            for (int r = 0; r < n; ++r) {
                const float offset = rings[r].first > feather ? rings[r].first * room : rings[r].first;
                Vertex v = tint(power[i], rings[r].second, white);
                v.x = float(e.pos.x() + e.normal.x() * offset);
                v.y = float(e.pos.y() + e.normal.y() * offset);
                grid[i * size_t(n) + size_t(r)] = v;
            }
        }
        for (size_t i = 0; i + 1 < edges.size(); ++i) {
            if (power[i] < 0.004f && power[i + 1] < 0.004f)
                continue;
            for (int r = 0; r < n - 1; ++r) {
                const Vertex &p = grid[i * size_t(n) + size_t(r)], &p1 = grid[i * size_t(n) + size_t(r) + 1];
                const Vertex &q = grid[(i + 1) * size_t(n) + size_t(r)], &q1 = grid[(i + 1) * size_t(n) + size_t(r) + 1];
                out.insert(out.end(), {p, p1, q, q, p1, q1});
            }
        }
    };
    strip(kGlow, 9, 0.3f);
    const std::pair<float, float> core[4] = {{feather, 0.0f}, {0.0f, 1.0f}, {-kCoreWidth, 1.0f}, {-kCoreWidth - feather, 0.0f}};
    strip(core, 4, 0.85f);
    return out;
}

QSGNode *MessageLight::updatePaintNode(QSGNode *old, UpdatePaintNodeData *) {
    const double t = elapsed();
    std::vector<Vertex> v;
    if ((running_ || frozen_ >= 0) && t >= 0 && t < kDuration && fade_ > 0.01)
        v = build(outline_, flareH_, color_, strength_, float(t), lightSkin_, float(fade_), moving_, float(feather_));
    if (vertexCount_ != int(v.size())) {
        vertexCount_ = int(v.size());
        QMetaObject::invokeMethod(this, &MessageLight::meshChanged, Qt::QueuedConnection);
    }
    // 起亮前和熄灭后可能只剩顶点，没有达到亮度门槛的三角形: submit nothing
    if (v.empty()) {
        delete old;
        return nullptr;
    }
    auto *node = static_cast<QSGGeometryNode *>(old);
    if (!node) {
        node = new QSGGeometryNode;
        auto *geo = new QSGGeometry(QSGGeometry::defaultAttributes_ColoredPoint2D(), 0);
        geo->setDrawingMode(QSGGeometry::DrawTriangles);
        node->setGeometry(geo);
        node->setFlag(QSGNode::OwnsGeometry);
        node->setMaterial(new QSGVertexColorMaterial);
        node->setFlag(QSGNode::OwnsMaterial);
    }
    QSGGeometry *geo = node->geometry();
    geo->allocate(int(v.size()));
    static_assert(sizeof(Vertex) == sizeof(QSGGeometry::ColoredPoint2D));
    std::memcpy(geo->vertexData(), v.data(), v.size() * sizeof(Vertex));
    node->markDirty(QSGNode::DirtyGeometry);
    return node;
}

} // namespace island

// registered with the application (and with every test that loads IslandSurface), next to DzMesh
static void registerMessageLight() { qmlRegisterType<island::MessageLight>("HxIsland.Dz", 1, 0, "MessageLight"); }
Q_COREAPP_STARTUP_FUNCTION(registerMessageLight)
