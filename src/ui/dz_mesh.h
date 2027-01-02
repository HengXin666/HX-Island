// DzMesh: the island's silhouette and its drop shadow (qml/dzshape.js outlines) as ONE pre-tessellated triangle mesh,
// the way 岛仔 itself draws them (egui: a solid fill plus a one-physical-px feather band fading to clear,
// daozai src/shape.rs gradient_mesh). The outlines change every frame of a morph; tessellating them here is a few
// thousand vertices of arithmetic on the render thread's sync, where the 39 CurveRenderer Shapes it replaces
// (one per physical px of the shadow's fade) re-processed every path on the GUI thread each frame (#54, f1).
//   layers  [{ alpha, points: [{x, y}, ...] }, ...]  black fills, outermost first (dzshape.js shadow())
//   body    [{x, y}, ...]                            the body outline (dzshape.js body()), drawn last in `fill`
//   feather one physical px in item units: each outline is the coverage-antialiased edge, so the solid part is
//           inset by half of it and the band runs from there to half of it outside (same pixels, same coverage)
// Each outline is a closed polygon of row pairs (point i and point n-1-i lie on one row, dzshape.js outline()), so
// it is filled as a strip of quads between the pairs; an odd count falls back to a fan from the centroid.
#pragma once

#include <QColor>
#include <QJSValue>
#include <QPointF>
#include <QQuickItem>

#include <vector>

namespace island {

class DzMesh : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(QJSValue layers READ layers WRITE setLayers NOTIFY layersChanged)
    Q_PROPERTY(QJSValue body READ body WRITE setBody NOTIFY bodyChanged)
    Q_PROPERTY(QColor fill READ fill WRITE setFill NOTIFY fillChanged)
    Q_PROPERTY(qreal feather READ feather WRITE setFeather NOTIFY featherChanged)
    // false under HX_ISLAND_SHAPE_SHADOW=1: DzOutline then draws its Shapes (A/B measurement on one build)
    Q_PROPERTY(bool available READ available CONSTANT)
    // vertices in the last mesh (tests, frame log)
    Q_PROPERTY(int vertexCount READ vertexCount NOTIFY meshChanged)
public:
    explicit DzMesh(QQuickItem *parent = nullptr);

    struct Poly {
        QColor color; // not premultiplied
        std::vector<QPointF> pts;
    };

    QJSValue layers() const { return layersJs_; }
    void setLayers(const QJSValue &v);
    QJSValue body() const { return bodyJs_; }
    void setBody(const QJSValue &v);
    QColor fill() const { return fill_; }
    void setFill(const QColor &c);
    qreal feather() const { return feather_; }
    void setFeather(qreal f);
    static bool available();
    int vertexCount() const { return vertexCount_; }

    // the triangles for these polygons (x, y, premultiplied rgba 0..255 per vertex); pure, for tests
    struct Vertex {
        float x, y;
        unsigned char r, g, b, a;
    };
    static std::vector<Vertex> tessellate(const std::vector<Poly> &polys, qreal feather);

signals:
    void layersChanged();
    void bodyChanged();
    void fillChanged();
    void featherChanged();
    void meshChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;

private:
    static std::vector<QPointF> points(const QJSValue &arr);
    QJSValue layersJs_;
    QJSValue bodyJs_;
    std::vector<Poly> layers_;
    std::vector<QPointF> body_;
    QColor fill_ = Qt::black;
    qreal feather_ = 1;
    int vertexCount_ = 0;
};

} // namespace island
