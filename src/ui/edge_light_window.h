// EdgeLightWindow: one surface of the music ambient light (#v1, #173) on a screen, as a wlr-layer-shell surface on the
// Top layer reaching the true screen edges (exclusive zone -1), taking no keyboard and no pointer (an empty input
// region: clicks go through to what is under it). Wayland with layer-shell only: anywhere else it never shows.
//   edge "top" | "bottom" | "left" | "right": a strip anchored to that edge and both its corners, `thickness` px deep
//   edge "lower": the lower half of the screen (屏幕下半边), anchored bottom / left / right
//   edge "full":  the whole screen (全屏), anchored on all four sides
// `shown` maps and unmaps it; the layer-shell role is set up before the first map. Whatever order QML sets edge,
// screenName and shown in, the surface maps once all three are there (#173: a `shown` that arrived before the screen
// used to be dropped, and nothing ever showed). QML: HxIsland.Ambient / EdgeLightWindow, content as children; the
// window redraws on the compositor's frame callbacks, i.e. at the display's refresh rate.
//   EdgeLightWindow { edge: "full"; screenName: Screen.name; shown: playing; AmbientViz { ... } }
#pragma once

#include <QPointer>
#include <QQuickWindow>
#include <QScreen>

namespace island {

class EdgeLightWindow : public QQuickWindow {
    Q_OBJECT
    Q_PROPERTY(QString edge READ edge WRITE setEdge NOTIFY edgeChanged)               // top | bottom | left | right
    Q_PROPERTY(int thickness READ thickness WRITE setThickness NOTIFY thicknessChanged)
    // the screen by name (QML: Screen.name of the island's window)
    Q_PROPERTY(QString screenName READ screenName WRITE setScreenName NOTIFY targetScreenChanged)
    Q_PROPERTY(bool shown READ shown WRITE setShown NOTIFY shownChanged)
    Q_PROPERTY(bool supported READ supported CONSTANT)                                // layer-shell on Wayland
public:
    explicit EdgeLightWindow(QWindow *parent = nullptr);

    QString edge() const { return m_edge; }
    void setEdge(const QString &edge);
    int thickness() const { return m_thickness; }
    void setThickness(int px);
    QString screenName() const { return m_screen ? m_screen->name() : QString(); }
    void setScreenName(const QString &name);
    bool shown() const { return m_shown; }
    void setShown(bool on);
    static bool supported();
    // the surface's size on a screen of `screen` logical px for this edge (0 on an axis: stretched between anchors is
    // the layer-shell meaning; here the real size is returned for both axes)
    static QSize surfaceSize(const QString &edge, const QSize &screen, int thickness);

signals:
    void edgeChanged();
    void thicknessChanged();
    void targetScreenChanged();
    void shownChanged();

private:
    void place();
    void sync();
    void remap();

    QString m_edge = QStringLiteral("bottom");
    int m_thickness = 64;
    QPointer<QScreen> m_screen;
    bool m_shown = false;
    bool m_placed = false;
};

} // namespace island
