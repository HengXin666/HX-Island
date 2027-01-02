#include "ui/surface_window.h"

#include <QQmlEngine>
#include <QQmlProperty>
#include <QQuickItem>
#include <QScreen>
#include <QSurfaceFormat>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#ifdef __GLIBC__
#include <malloc.h>
#endif

namespace island {

SurfaceWindow::SurfaceWindow(QQmlEngine *engine, QScreen *screen, Spec spec, const QVariantMap &props)
    : QQuickView(engine, nullptr), output_(screen), spec_(std::move(spec)) {
    QSurfaceFormat fmt = format();
    fmt.setAlphaBufferSize(8);
    setFormat(fmt);
    setColor(Qt::transparent);
    setTitle(QStringLiteral("hx-island"));
    setResizeMode(QQuickView::SizeRootObjectToView);
    // nothing of the scene graph needs to survive a hide: a hidden (or re-mapped) island rebuilds its few nodes
    setPersistentGraphics(false);
    setPersistentSceneGraph(false);
    // always start small (the pill strip): the full surface is 4x the pixels of a 2x screen and is only needed
    // while the island is open; syncSize() after map() enlarges it if the scene already wants it
    large_ = spec_.smallSize.isEmpty();

    releaseTimer_.setSingleShot(true);
    releaseTimer_.setInterval(spec_.releaseAfterMs);
    connect(&releaseTimer_, &QTimer::timeout, this, &SurfaceWindow::release);

    setInitialProperties(props);
    loadFromModule("IslandUi", spec_.component);
    QTimer::singleShot(kStartupReleaseMs, this, &SurfaceWindow::release); // start-up leaves garbage too
    QQuickItem *root = rootObject();
    if (!root) {
        qWarning("[window] %s failed to load", qPrintable(spec_.component));
        return;
    }
    QQmlProperty(root, QStringLiteral("inputRect")).connectNotifySignal(this, SLOT(syncMask()));
    QQmlProperty wantLarge(root, QStringLiteral("wantLarge"));
    if (wantLarge.isValid())
        wantLarge.connectNotifySignal(this, SLOT(syncSize()));
    QQmlProperty exp(root, QStringLiteral("expanded"));
    if (exp.isValid())
        exp.connectNotifySignal(this, SLOT(syncExpanded()));
    QQmlProperty warm(root, QStringLiteral("warm"));
    if (warm.isValid())
        warm.connectNotifySignal(this, SLOT(syncExpanded()));
    if (root->metaObject()->indexOfSignal("pointerEntered()") >= 0)
        connect(root, SIGNAL(pointerEntered()), this, SIGNAL(pointerEntered()));
    // HX_ISLAND_FRAMELOG=1: one line per presented frame, timed where it happens (see FrameLog below)
    if (qEnvironmentVariableIntValue("HX_ISLAND_FRAMELOG") > 0) {
        if (QQuickItem *shell = root->findChild<QQuickItem *>(QStringLiteral("islandShell")))
            startFrameLog(shell);
    }
}

// The frame log measures the frames of THIS surface where they happen, not where a queued signal lands:
//   gui     afterAnimating (GUI thread, animations and FrameAnimations just stepped) -> beforeSynchronizing (render
//           thread, GUI blocked): the GUI thread's own work for the frame, polish included (Shape paths, layouts)
//   render  beforeRendering -> frameSwapped, on the render thread
//   dt      frameSwapped to frameSwapped on the render thread (with QtWayland's frame callbacks: the surface's
//           presentation cadence; a frame the GUI thread held back shows as a long dt)
//   w h     the island shell's size the GUI thread handed to that frame (the animated shape), and the surface size
// Every frame prints `[frame]`; each motion (the shell's size changing) ends with one `[frames]` summary line:
// percentiles of dt and gui over the moving frames. The old log read the size in a slot queued to the GUI thread, so
// a blocked GUI thread printed ten frames with one timestamp and it could not tell a slow frame from a slow slot
void SurfaceWindow::startFrameLog(QQuickItem *shell) {
    using Clock = std::chrono::steady_clock;
    auto *log = new FrameLog;
    frameLog_.reset(log);
    log->name = output_ ? output_->name().toStdString() : std::string("?");
    connect(this, &QQuickWindow::afterAnimating, this, [log, shell] {
        log->guiStart.store(Clock::now().time_since_epoch().count(), std::memory_order_relaxed);
        log->w.store(float(shell->width()), std::memory_order_relaxed);
        log->h.store(float(shell->height()), std::memory_order_relaxed);
    }, Qt::DirectConnection);
    connect(this, &QQuickWindow::beforeSynchronizing, this, [log] {
        const long long now = Clock::now().time_since_epoch().count();
        const long long g = log->guiStart.load(std::memory_order_relaxed);
        log->guiNs = g > 0 ? now - g : 0;
        log->frameW = log->w.load(std::memory_order_relaxed);
        log->frameH = log->h.load(std::memory_order_relaxed);
    }, Qt::DirectConnection);
    connect(this, &QQuickWindow::beforeRendering, this, [log] {
        log->renderStart = Clock::now().time_since_epoch().count();
    }, Qt::DirectConnection);
    connect(this, &QQuickWindow::frameSwapped, this, [this, log] {
        const char *name = log->name.c_str();
        const long long now = Clock::now().time_since_epoch().count();
        const double dt = log->lastSwap > 0 ? (now - log->lastSwap) / 1e6 : 0;
        const double gui = log->guiNs / 1e6;
        const double render = log->renderStart > 0 ? (now - log->renderStart) / 1e6 : 0;
        log->lastSwap = now;
        const bool moving = log->frameW != log->prevW || log->frameH != log->prevH;
        log->prevW = log->frameW;
        log->prevH = log->frameH;
        std::fprintf(stderr, "[frame] %s dt=%.1f gui=%.1f render=%.1f w=%.1f h=%.1f win=%dx%d%s\n", name, dt, gui,
                     render, log->frameW, log->frameH, width(), height(), moving ? " moving" : "");
        // a moving frame's dt is the wait since the last presented frame; the first one after a still spell waited
        // for nothing (the island drew no frames while still), so only a moving frame after a moving one counts
        const bool counted = moving && log->prevMoving && dt > 0;
        log->prevMoving = moving;
        auto flush = [log, name] {
            auto pct = [](std::vector<double> v, double q) {
                std::sort(v.begin(), v.end());
                return v[std::min(v.size() - 1, size_t(q * (v.size() - 1) + 0.5))];
            };
            std::fprintf(stderr,
                         "[frames] %s moving n=%zu dt p50=%.1f p95=%.1f p99=%.1f max=%.1f gui p50=%.1f p95=%.1f max=%.1f ms\n",
                         name, log->dts.size(), pct(log->dts, 0.5), pct(log->dts, 0.95), pct(log->dts, 0.99),
                         pct(log->dts, 1.0), pct(log->guis, 0.5), pct(log->guis, 0.95), pct(log->guis, 1.0));
            log->dts.clear();
            log->guis.clear();
            log->stillFrames = 0;
        };
        if (counted) {
            log->dts.push_back(dt);
            log->guis.push_back(gui);
            log->stillFrames = 0;
        } else if (!log->dts.empty() && (moving || ++log->stillFrames >= 3)) {
            flush(); // the motion ended (three still frames), or a new one began after a still spell
        }
    }, Qt::DirectConnection);
}

LayerSpec SurfaceWindow::currentLayer() const {
    LayerSpec l = spec_.layer;
    if (!large_)
        l.size = spec_.smallSize;
    return l;
}

void SurfaceWindow::map() {
    if (!output_ || isVisible())
        return;
    placeWindow(this, output_, currentLayer());
    if (frameLog_) // not rendering while unmapped: the render thread reads it from the next frame
        frameLog_->name = output_->name().toStdString();
    show();
    syncMask();
    syncSize(); // the scene may already want the full surface (hovered while a screen came back)
    qInfo("[window] %s on %s %dx%d dpr %.2f", qPrintable(spec_.component), qPrintable(output_->name()), width(),
          height(), output_->devicePixelRatio());
}

void SurfaceWindow::moveTo(QScreen *screen) {
    if (output_ != screen) {
        unmap();
        output_ = screen;
    }
    map();
}

void SurfaceWindow::unmap() {
    if (!handle())
        return;
    hide();
    destroy(); // drops the wl_surface, so the next map() creates a fresh layer surface with new properties
}

void SurfaceWindow::setOverlay(bool on) {
    if (spec_.layer.overlay == on)
        return;
    spec_.layer.overlay = on;
    if (!isVisible())
        return;
    unmap();
    map();
}

void SurfaceWindow::syncMask() {
    QQuickItem *root = rootObject();
    if (!root)
        return;
    const QRect r = root->property("inputRect").toRectF().toAlignedRect().intersected(QRect(QPoint(), size()));
    const bool none = r.isEmpty();
    if (bool(flags() & Qt::WindowTransparentForInput) != none)
        setFlag(Qt::WindowTransparentForInput, none);
    setMask(none ? QRegion() : QRegion(r));
}

// Resizes only at a state boundary (before growing, after the collapse animation), never per frame. The content is
// anchored to the top centre, as is the surface, so a resize does not move what is drawn
void SurfaceWindow::syncSize() {
    QQuickItem *root = rootObject();
    if (!root || spec_.smallSize.isEmpty())
        return;
    const bool large = root->property("wantLarge").toBool();
    if (large == large_)
        return;
    large_ = large;
    if (large)
        releaseTimer_.stop();
    else
        releaseTimer_.start();
    if (isVisible() && output_) {
        resizeWindow(this, output_, currentLayer());
        qInfo("[window] %s %s %dx%d", output_ ? qPrintable(output_->name()) : "?", large ? "full" : "strip",
              currentLayer().size.width(), currentLayer().size.height());
    }
    syncMask();
}

// collapsed and still: drop what the expanded pages left behind (scene graph glyph caches and textures, JS garbage),
// then hand the freed heap pages back to the system. The compiled components stay: trimming them made every next
// open compile its pages again
void SurfaceWindow::release() {
    if (large_)
        return;
    releaseResources();
    engine()->collectGarbage();
#ifdef __GLIBC__
    QTimer::singleShot(0, this, [] { malloc_trim(0); }); // after the deleteLater()s the collection queued
#endif
}

void SurfaceWindow::syncExpanded() {
    const bool e = rootObject() && rootObject()->property("expanded").toBool();
    const QVariant w = rootObject() ? rootObject()->property("warm") : QVariant();
    const bool warm = w.isValid() ? w.toBool() : e;
    if (e == expanded_ && warm == warm_)
        return;
    if (e != expanded_ && isVisible())
        setKeyboardOnDemand(this, e);
    expanded_ = e;
    warm_ = warm;
    emit expandedChanged(e);
}

} // namespace island
