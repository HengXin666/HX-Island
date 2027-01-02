#include "ui/dz_mesh.h"

#include <QCoreApplication>
#include <QQmlEngine>
#include <QSGGeometryNode>
#include <QSGVertexColorMaterial>

#include <cmath>
#include <cstring>

namespace island {

DzMesh::DzMesh(QQuickItem *parent) : QQuickItem(parent) { setFlag(ItemHasContents, true); }

bool DzMesh::available() {
    static const bool on = qEnvironmentVariableIntValue("HX_ISLAND_SHAPE_SHADOW") <= 0;
    return on;
}

std::vector<QPointF> DzMesh::points(const QJSValue &arr) {
    std::vector<QPointF> out;
    if (!arr.isArray())
        return out;
    const int n = arr.property(QStringLiteral("length")).toInt();
    out.reserve(n);
    for (int i = 0; i < n; ++i) {
        const QJSValue p = arr.property(quint32(i));
        out.emplace_back(p.property(QStringLiteral("x")).toNumber(), p.property(QStringLiteral("y")).toNumber());
    }
    return out;
}

void DzMesh::setLayers(const QJSValue &v) {
    layersJs_ = v;
    layers_.clear();
    if (v.isArray()) {
        const int n = v.property(QStringLiteral("length")).toInt();
        layers_.reserve(n);
        for (int i = 0; i < n; ++i) {
            const QJSValue e = v.property(quint32(i));
            Poly p;
            p.color = QColor::fromRgbF(0, 0, 0, float(e.property(QStringLiteral("alpha")).toNumber()));
            p.pts = points(e.property(QStringLiteral("points")));
            if (p.pts.size() >= 3)
                layers_.push_back(std::move(p));
        }
    }
    emit layersChanged();
    update();
}

void DzMesh::setBody(const QJSValue &v) {
    bodyJs_ = v;
    body_ = points(v);
    emit bodyChanged();
    update();
}

void DzMesh::setFill(const QColor &c) {
    if (c == fill_)
        return;
    fill_ = c;
    emit fillChanged();
    update();
}

void DzMesh::setFeather(qreal f) {
    if (qFuzzyCompare(f, feather_))
        return;
    feather_ = f;
    emit featherChanged();
    update();
}

namespace {

// dzshape.js edgeNormal() for a closed polygon: the outward normal at point i, the two edges' normals joined so a
// band offset along it keeps its width across the corner (the outlines run clockwise on screen, y down)
QPointF miter(const std::vector<QPointF> &p, size_t i) {
    const size_t n = p.size();
    auto normal = [](QPointF a, QPointF b) {
        const double dx = b.x() - a.x(), dy = b.y() - a.y();
        const double l = std::sqrt(dx * dx + dy * dy);
        return l > 0 ? QPointF(dy / l, -dx / l) : QPointF();
    };
    const QPointF a = normal(p[(i + n - 1) % n], p[i]);
    const QPointF b = normal(p[i], p[(i + 1) % n]);
    double d = 1 + a.x() * b.x() + a.y() * b.y();
    if (d < 0.25) // a spike: cap the miter at 4x instead of shooting off
        d = 0.25;
    return (a + b) / d;
}

} // namespace

std::vector<DzMesh::Vertex> DzMesh::tessellate(const std::vector<Poly> &polys, qreal feather) {
    std::vector<Vertex> v;
    const double half = std::max(0.0, double(feather)) * 0.5;
    size_t total = 0;
    for (const Poly &p : polys)
        total += p.pts.size() * 12;
    v.reserve(total);
    for (const Poly &poly : polys) {
        const std::vector<QPointF> &p = poly.pts;
        const size_t n = p.size();
        if (n < 3)
            continue;
        const float af = float(poly.color.alphaF());
        const unsigned char r = (unsigned char)std::lround(poly.color.redF() * af * 255);
        const unsigned char g = (unsigned char)std::lround(poly.color.greenF() * af * 255);
        const unsigned char b = (unsigned char)std::lround(poly.color.blueF() * af * 255);
        const unsigned char a = (unsigned char)std::lround(af * 255);
        std::vector<QPointF> in(n), out(n);
        for (size_t i = 0; i < n; ++i) {
            const QPointF m = miter(p, i);
            in[i] = p[i] - m * half;
            out[i] = p[i] + m * half;
        }
        auto solid = [&](QPointF q) { v.push_back({float(q.x()), float(q.y()), r, g, b, a}); };
        auto clear = [&](QPointF q) { v.push_back({float(q.x()), float(q.y()), 0, 0, 0, 0}); };
        // the solid part (inset by half a feather)
        if (n % 2 == 0) {
            for (size_t k = 0; k + 1 < n / 2; ++k) {
                const QPointF a0 = in[k], a1 = in[k + 1], b0 = in[n - 1 - k], b1 = in[n - 2 - k];
                solid(a0); solid(a1); solid(b1);
                solid(a0); solid(b1); solid(b0);
            }
        } else {
            QPointF c;
            for (const QPointF &q : in)
                c += q;
            c /= double(n);
            for (size_t i = 0; i < n; ++i) {
                solid(c); solid(in[i]); solid(in[(i + 1) % n]);
            }
        }
        // the feather: from the solid's edge to one feather outside it, fading to clear
        if (half > 0) {
            for (size_t i = 0; i < n; ++i) {
                const size_t j = (i + 1) % n;
                solid(in[i]); solid(in[j]); clear(out[j]);
                solid(in[i]); clear(out[j]); clear(out[i]);
            }
        }
    }
    return v;
}

QSGNode *DzMesh::updatePaintNode(QSGNode *old, UpdatePaintNodeData *) {
    std::vector<Poly> polys = layers_;
    if (body_.size() >= 3)
        polys.push_back({fill_, body_});
    const std::vector<Vertex> v = tessellate(polys, feather_);
    if (vertexCount_ != int(v.size())) {
        vertexCount_ = int(v.size());
        QMetaObject::invokeMethod(this, &DzMesh::meshChanged, Qt::QueuedConnection);
    }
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

// registered with the application (and with every test that loads IslandSurface): DzOutline imports HxIsland.Dz
static void registerDzMesh() { qmlRegisterType<island::DzMesh>("HxIsland.Dz", 1, 0, "DzMesh"); }
Q_COREAPP_STARTUP_FUNCTION(registerDzMesh)
