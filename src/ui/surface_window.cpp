#include "ui/surface_window.h"

#include <QQmlEngine>
#include <QQmlProperty>
#include <QQuickItem>
#include <QScreen>
#include <QElapsedTimer>
#include <QSurfaceFormat>

#include <cstdio>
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
    // HX_ISLAND_FRAMELOG=1: one line per presented frame with the island shape's size (the morph's smoothness)
    if (qEnvironmentVariableIntValue("HX_ISLAND_FRAMELOG") > 0) {
        if (QQuickItem *shell = root->findChild<QQuickItem *>(QStringLiteral("islandShell"))) {
            static QElapsedTimer clock;
            if (!clock.isValid())
                clock.start();
            connect(this, &QQuickWindow::frameSwapped, this, [this, shell] {
                std::fprintf(stderr, "[frame] %s t=%lld w=%.1f h=%.1f win=%dx%d\n",
                             output_ ? qPrintable(output_->name()) : "?", static_cast<long long>(clock.elapsed()),
                             shell->width(), shell->height(), width(), height());
            });
        }
    }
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
