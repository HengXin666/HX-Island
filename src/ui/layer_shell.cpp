// The layer-shell setup follows HXLoLi Studio's src/window/overlay_window.cpp (OverlayWindow::map): screen first,
// then scope, layer, no keyboard, no activation on show, exclusive zone, anchors, margins, size, then show()
#include "ui/layer_shell.h"

#include <QGuiApplication>
#include <QScreen>
#include <QWindow>

#ifdef HAS_LAYERSHELL
#include <LayerShellQt/Window>
#endif

namespace island {

namespace {
bool g_disabled = false;

void placePlain(QWindow *w, QScreen *screen, const LayerSpec &spec) {
    w->setFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::WindowDoesNotAcceptFocus |
                Qt::NoDropShadowWindowHint);
    w->setScreen(screen);
    const QRect g = screen->geometry();
    w->setGeometry(g.x() + (g.width() - spec.size.width()) / 2, g.y() + spec.topMargin, spec.size.width(),
                   spec.size.height());
}
} // namespace

bool layerShellAvailable() {
#ifdef HAS_LAYERSHELL
    return !g_disabled && QGuiApplication::platformName().startsWith(QLatin1String("wayland"));
#else
    return false;
#endif
}

void disableLayerShell() {
    g_disabled = true;
}

void placeWindow(QWindow *w, QScreen *screen, const LayerSpec &spec) {
    if (!layerShellAvailable()) {
        placePlain(w, screen, spec);
        return;
    }
#ifdef HAS_LAYERSHELL
    using Ls = LayerShellQt::Window;
    w->setFlags(Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
    w->setScreen(screen);
    w->resize(spec.size);
    auto *ls = Ls::get(w);
    ls->setScope(QStringLiteral("hx-island"));
#if HX_LAYERSHELL_VERSION >= 606
    ls->setScreen(screen);
#endif
    ls->setLayer(spec.overlay ? Ls::LayerOverlay : Ls::LayerTop);
    ls->setKeyboardInteractivity(Ls::KeyboardInteractivityNone);
#if HX_LAYERSHELL_VERSION >= 605
    ls->setActivateOnShow(false);
#endif
    ls->setCloseOnDismissed(false);
    ls->setExclusiveZone(spec.exclusiveZone);
    ls->setAnchors(Ls::Anchors(Ls::AnchorTop)); // top only: the compositor centres it horizontally
    ls->setMargins(QMargins(0, spec.topMargin, 0, 0));
#if HX_LAYERSHELL_VERSION >= 604
    ls->setDesiredSize(spec.size);
#endif
#endif
}

void setKeyboardOnDemand(QWindow *w, bool on) {
    if (!layerShellAvailable())
        return;
#ifdef HAS_LAYERSHELL
    using Ls = LayerShellQt::Window;
    Ls::get(w)->setKeyboardInteractivity(on ? Ls::KeyboardInteractivityOnDemand : Ls::KeyboardInteractivityNone);
#else
    Q_UNUSED(w); Q_UNUSED(on);
#endif
}

void resizeWindow(QWindow *w, QScreen *screen, const LayerSpec &spec) {
    if (!layerShellAvailable()) {
        placePlain(w, screen, spec);
        return;
    }
#ifdef HAS_LAYERSHELL
#if HX_LAYERSHELL_VERSION >= 604
    LayerShellQt::Window::get(w)->setDesiredSize(spec.size);
#endif
    w->resize(spec.size);
#endif
}

} // namespace island
