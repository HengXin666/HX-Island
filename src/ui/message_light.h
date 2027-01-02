// MessageLight: 岛仔's 消息「沿光」 (daozai src/message_light.rs, 1:1): when a WeChat / QQ message arrives, two thin
// beams leave the middle of the island's bottom edge and run along its outline up to the screen's edge, then go out.
// Once per message, no standing animation: DURATION 1.55 s, START .08, TRAVEL .95, INTENSITY 1.35; another message
// within FOLLOW_UP 6 s lights it only at .45. Drawn like 岛仔 draws it, as a per-vertex-coloured mesh with no GPU blur:
// a 9-ring glow strip (REACH 15 px out, 9.5 px in) and a CORE_WIDTH 1.2 px core inside the outline, coloured by
// the messenger's accent. The mesh is built on the render thread's sync from the outline and the elapsed time, so a
// frame of the light costs the GUI thread nothing but a scheduled update (no Canvas, no QPainter, no QML per frame).
//   MessageLight { outline: [{x, y}, ...] (clockwise from the top, dzshape.js outline()); flareH: 16 (0: 胶囊)
//                  fade: 1 - smoothstep(0, .4, progress); moving: !reducedMotion }   light.play("wechat")
#pragma once

#include <QColor>
#include <QElapsedTimer>
#include <QJSValue>
#include <QPointF>
#include <QQuickItem>

#include <vector>

namespace island {

class MessageLight : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(QJSValue outline READ outline WRITE setOutline NOTIFY outlineChanged)
    Q_PROPERTY(qreal flareH READ flareH WRITE setFlareH NOTIFY shapeChanged)        // the shoulder's height, 0 for a pill
    Q_PROPERTY(qreal fade READ fade WRITE setFade NOTIFY shapeChanged)              // 岛仔's opacity argument
    Q_PROPERTY(qreal feather READ feather WRITE setFeather NOTIFY shapeChanged)     // one physical px in item units
    Q_PROPERTY(bool moving READ moving WRITE setMoving NOTIFY shapeChanged)         // false: light up in place only
    Q_PROPERTY(bool lightSkin READ lightSkin WRITE setLightSkin NOTIFY shapeChanged)
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    Q_PROPERTY(int vertexCount READ vertexCount NOTIFY meshChanged)                 // tests, frame log
public:
    static constexpr double kDuration = 1.55;
    static constexpr float kStart = 0.08f;
    static constexpr float kTravel = 0.95f;
    static constexpr float kIntensity = 1.35f;
    static constexpr double kFollowUp = 6.0;
    static constexpr float kFollowUpStrength = 0.45f;
    static constexpr float kReach = 15.0f;
    static constexpr float kCoreWidth = 1.2f;

    explicit MessageLight(QQuickItem *parent = nullptr);

    QJSValue outline() const { return outlineJs_; }
    void setOutline(const QJSValue &v);
    qreal flareH() const { return flareH_; }
    void setFlareH(qreal v);
    qreal fade() const { return fade_; }
    void setFade(qreal v);
    qreal feather() const { return feather_; }
    void setFeather(qreal v);
    bool moving() const { return moving_; }
    void setMoving(bool v);
    bool lightSkin() const { return lightSkin_; }
    void setLightSkin(bool v);
    bool active() const { return running_; }
    int vertexCount() const { return vertexCount_; }

    // a message arrived from `app` ("wechat", "qq", anything else: 岛仔's neutral blue): 1 a full light, 2 a follow-up
    Q_INVOKABLE int play(const QString &app);
    // play at an explicit time into the light (shots: a still frame of the beam)
    Q_INVOKABLE void freezeAt(const QString &app, double t);
    Q_INVOKABLE void stop();
    static QColor accent(const QString &app);

    struct Vertex {
        float x, y;
        unsigned char r, g, b, a;
    };
    // the light at `t` s into it, as triangles (premultiplied rgba per vertex); pure, for tests
    static std::vector<Vertex> build(const std::vector<QPointF> &outline, qreal flareH, QColor color, float strength,
                                     float t, bool lightSkin, float opacity, bool moving, float feather);
    static float brightness(float t, float along, float depth, float half, bool moving);

signals:
    void outlineChanged();
    void shapeChanged();
    void activeChanged();
    void meshChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;
    void itemChange(ItemChange change, const ItemChangeData &data) override;

private:
    double now() const { return clock_.elapsed() / 1000.0; }
    double elapsed() const { return frozen_ >= 0 ? frozen_ : now() - playAt_; }
    void setRunning(bool on);
    void tick();
    QJSValue outlineJs_;
    std::vector<QPointF> outline_;
    qreal flareH_ = 16;
    qreal fade_ = 1;
    qreal feather_ = 1;
    bool moving_ = true;
    bool lightSkin_ = false;
    QElapsedTimer clock_;
    double playAt_ = -1;
    double last_ = -1e9;
    double frozen_ = -1;
    QColor color_;
    float strength_ = 1;
    bool running_ = false;
    QMetaObject::Connection frames_;
    int vertexCount_ = 0;
};

} // namespace island
