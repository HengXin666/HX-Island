#include "ui/edge_light_window.h"

#include "ui/layer_shell.h"

#include <QGuiApplication>

#ifdef HAS_LAYERSHELL
#include <LayerShellQt/Window>
#endif

namespace island {

EdgeLightWindow::EdgeLightWindow(QWindow *parent) : QQuickWindow(parent) {
    setColor(Qt::transparent);
    setFlags(Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus | Qt::WindowTransparentForInput);
}

bool EdgeLightWindow::supported() {
    return layerShellAvailable();
}

QSize EdgeLightWindow::surfaceSize(const QString &edge, const QSize &screen, int thickness) {
    if (edge == QLatin1String("full"))
        return screen;
    if (edge == QLatin1String("lower"))
        return QSize(screen.width(), screen.height() - screen.height() / 2);
    if (edge == QLatin1String("left") || edge == QLatin1String("right"))
        return QSize(thickness, screen.height());
    return QSize(screen.width(), thickness);
}

// the anchors of a mapped surface do not move: map it again with the new ones. Unmapped, place on the next map; and
// always sync, so a `shown` set before the screen or edge arrived still maps once they do
void EdgeLightWindow::remap() {
    if (isVisible())
        hide();
    m_placed = false;
    sync();
}

void EdgeLightWindow::setEdge(const QString &edge) {
    if (edge == m_edge)
        return;
    m_edge = edge;
    emit edgeChanged();
    remap();
}

void EdgeLightWindow::setThickness(int px) {
    px = qBound(8, px, 400);
    if (px == m_thickness)
        return;
    m_thickness = px;
    emit thicknessChanged();
    remap();
}

void EdgeLightWindow::setScreenName(const QString &name) {
    QScreen *screen = nullptr;
    for (QScreen *s : QGuiApplication::screens())
        if (s->name() == name)
            screen = s;
    if (screen == m_screen)
        return;
    if (m_screen)
        disconnect(m_screen, nullptr, this, nullptr);
    m_screen = screen;
    if (m_screen) // a new resolution or scale: the surface is sized from the screen, place it again
        connect(m_screen, &QScreen::geometryChanged, this, [this] { remap(); });
    emit targetScreenChanged();
    remap();
}

void EdgeLightWindow::setShown(bool on) {
    if (on == m_shown)
        return;
    m_shown = on;
    emit shownChanged();
    sync();
}

void EdgeLightWindow::sync() {
    if (!m_shown || !m_screen || !supported()) {
        if (isVisible())
            hide();
        return;
    }
    if (!m_placed)
        place();
    if (!isVisible())
        show();
}

void EdgeLightWindow::place() {
#ifdef HAS_LAYERSHELL
    using Ls = LayerShellQt::Window;
    const QRect g = m_screen->geometry();
    const QSize size = surfaceSize(m_edge, g.size(), m_thickness);
    setFlags(Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus | Qt::WindowTransparentForInput);
    setScreen(m_screen);
    resize(size);
    auto *ls = Ls::get(this);
    ls->setScope(QStringLiteral("hx-island-ambient"));
#if HX_LAYERSHELL_VERSION >= 606
    ls->setScreen(m_screen);
#endif
    ls->setLayer(Ls::LayerTop); // a fullscreen window covers it, like the island
    ls->setKeyboardInteractivity(Ls::KeyboardInteractivityNone);
#if HX_LAYERSHELL_VERSION >= 605
    ls->setActivateOnShow(false);
#endif
    ls->setCloseOnDismissed(false);
    ls->setExclusiveZone(-1); // the real screen edge, over panels' reserved space
    Ls::Anchors a;
    if (m_edge == QLatin1String("full"))
        a = Ls::Anchors(Ls::AnchorTop | Ls::AnchorBottom | Ls::AnchorLeft | Ls::AnchorRight);
    else if (m_edge == QLatin1String("top"))
        a = Ls::Anchors(Ls::AnchorTop | Ls::AnchorLeft | Ls::AnchorRight);
    else if (m_edge == QLatin1String("left"))
        a = Ls::Anchors(Ls::AnchorLeft | Ls::AnchorTop | Ls::AnchorBottom);
    else if (m_edge == QLatin1String("right"))
        a = Ls::Anchors(Ls::AnchorRight | Ls::AnchorTop | Ls::AnchorBottom);
    else
        a = Ls::Anchors(Ls::AnchorBottom | Ls::AnchorLeft | Ls::AnchorRight);
    ls->setAnchors(a);
    ls->setMargins(QMargins());
#if HX_LAYERSHELL_VERSION >= 604
    // 0: stretched between the anchors
    const bool across = m_edge == QLatin1String("top") || m_edge == QLatin1String("bottom") || m_edge == QLatin1String("lower");
    const bool full = m_edge == QLatin1String("full");
    ls->setDesiredSize(full ? QSize(0, 0) : across ? QSize(0, size.height()) : QSize(size.width(), 0));
#endif
    m_placed = true;
#endif
}

} // namespace island
