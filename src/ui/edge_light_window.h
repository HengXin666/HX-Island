// EdgeLightWindow: one strip of the music ambient light (#v1) along an edge of a screen, as a wlr-layer-shell surface
// on the Top layer, anchored to that edge and both its corners, `thickness` px deep, reaching the true screen edge
// (exclusive zone -1), taking no keyboard and no pointer (an empty input region: clicks go through to what is under
// it). Wayland with layer-shell only: anywhere else it never shows. `shown` maps and unmaps it; the layer-shell role is
// set up before the first map. QML: HxIsland.Ambient / EdgeLightWindow, content as children.
//   EdgeLightWindow { edge: "bottom"; thickness: 64; screenName: Screen.name; shown: playing; AmbientLight { ... } }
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

signals:
    void edgeChanged();
    void thicknessChanged();
    void targetScreenChanged();
    void shownChanged();

private:
    void place();
    void sync();

    QString m_edge = QStringLiteral("bottom");
    int m_thickness = 64;
    QPointer<QScreen> m_screen;
    bool m_shown = false;
    bool m_placed = false;
};

} // namespace island
