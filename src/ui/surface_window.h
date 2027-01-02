// SurfaceWindow: one QML surface (IslandSurface) on one screen. The root item reports
//   inputRect  the only part that takes input; the rest of the surface clicks through (QWindow::setMask, which
//              QtWayland sends as wl_surface.set_input_region; same as Studio's OverlayWindow::applyInputRegion)
//   wantLarge  (island) the surface must be full size: hovering, open or morphing; false shrinks it to the pill
//   expanded   (island) the island is expanded
//   warm       (island) open, closing or about to open: the providers read their live data
#pragma once

#include "ui/layer_shell.h"

class QQuickItem;

#include <QPointer>
#include <QQuickView>
#include <QTimer>
#include <QVariantMap>

#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace island {

class SurfaceWindow : public QQuickView {
    Q_OBJECT
public:
    struct Spec {
        QString component;  // IslandSurface (module IslandUi)
        LayerSpec layer;    // layer.size = the full size
        QSize smallSize;    // empty: always full size
        int releaseAfterMs = 30000;
    };
    SurfaceWindow(QQmlEngine *engine, QScreen *screen, Spec spec, const QVariantMap &props);
    bool ok() const { return rootObject() != nullptr; }
    void map();
    void unmap();
    // shows the surface on that screen: a fresh layer surface there, the same scene
    void moveTo(QScreen *screen);
    // Top or Overlay layer; a mapped window is re-mapped, since the layer is fixed at creation
    void setOverlay(bool on);
    QScreen *output() const { return output_; }
    bool expanded() const { return expanded_; }
    bool warm() const { return warm_; } // the island wants its providers' live data (IslandSurface.warm)

signals:
    void expandedChanged(bool expanded);
    void pointerEntered(); // the pointer came onto this island (allScreens: fallback for the active screen)

private slots:
    void syncMask();
    void syncSize();
    void syncExpanded();
    void release();

private:
    // HX_ISLAND_FRAMELOG: per-frame timings of this surface (surface_window.cpp startFrameLog)
    struct FrameLog {
        std::atomic<long long> guiStart{0}; // GUI thread writes, render thread reads
        std::atomic<float> w{0}, h{0};
        long long guiNs = 0, renderStart = 0, lastSwap = 0; // render thread only
        float frameW = 0, frameH = 0, prevW = -1, prevH = -1;
        int stillFrames = 0;
        bool prevMoving = false;
        std::string name;
        std::vector<double> dts, guis;
    };
    void startFrameLog(QQuickItem *shell);
    std::unique_ptr<FrameLog> frameLog_;
    LayerSpec currentLayer() const;
    QPointer<QScreen> output_;
    Spec spec_;
    bool large_ = true;
    bool expanded_ = false;
    bool warm_ = false;
    QTimer releaseTimer_;
    static constexpr int kStartupReleaseMs = 4000; // after the start-up hint (2.5 s) has shrunk away
};

} // namespace island
