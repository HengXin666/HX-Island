#include "ui/surface_window.h"

#include <QQmlProperty>
#include <QQuickItem>
#include <QScreen>
#include <QSurfaceFormat>

namespace island {

SurfaceWindow::SurfaceWindow(QQmlEngine *engine, QScreen *screen, Spec spec, const QVariantMap &props)
    : QQuickView(engine, nullptr), output_(screen), spec_(std::move(spec)) {
    QSurfaceFormat fmt = format();
    fmt.setAlphaBufferSize(8);
    setFormat(fmt);
    setColor(Qt::transparent);
    setTitle(QStringLiteral("hx-island"));
    setResizeMode(QQuickView::SizeRootObjectToView);
    large_ = spec_.smallSize.isEmpty();

    releaseTimer_.setSingleShot(true);
    releaseTimer_.setInterval(spec_.releaseAfterMs);
    // collapsed and still: let the scene graph drop glyph caches and textures the expanded cards used
    connect(&releaseTimer_, &QTimer::timeout, this, [this] { releaseResources(); });

    setInitialProperties(props);
    loadFromModule("IslandUi", spec_.component);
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
    if (wantLarge.isValid())
        large_ = wantLarge.read().toBool() || spec_.smallSize.isEmpty();
    if (root->metaObject()->indexOfSignal("pointerEntered()") >= 0)
        connect(root, SIGNAL(pointerEntered()), this, SIGNAL(pointerEntered()));
}

void SurfaceWindow::setActiveScreen(bool on) {
    QQuickItem *root = rootObject();
    if (!root || root->property("activeScreen").toBool() == on)
        return;
    root->setProperty("activeScreen", on);
    qInfo("[window] %s %s live activities", output_ ? qPrintable(output_->name()) : "?", on ? "shows" : "hides");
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
    qInfo("[window] %s on %s %dx%d dpr %.2f", qPrintable(spec_.component), qPrintable(output_->name()), width(),
          height(), output_->devicePixelRatio());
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
    if (isVisible() && output_)
        resizeWindow(this, output_, currentLayer());
    syncMask();
}

void SurfaceWindow::syncExpanded() {
    const bool e = rootObject() && rootObject()->property("expanded").toBool();
    if (e == expanded_)
        return;
    expanded_ = e;
    if (isVisible())
        setKeyboardOnDemand(this, e);
    emit expandedChanged(e);
}

} // namespace island
