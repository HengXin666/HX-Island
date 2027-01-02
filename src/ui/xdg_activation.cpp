// xdg-activation-v1 client on Qt's own wl_display (xdg_activation.h). Everything rides Qt's default event queue, so
// registry and done events are dispatched on the GUI thread by Qt's event loop: nothing here waits on the compositor
#include "ui/xdg_activation.h"

#include <QGuiApplication>

#ifdef HAS_XDG_ACTIVATION
#include "core/activation.h"

#include <QEvent>
#include <QPointer>
#include <QTimer>
#include <QWindow>
#include <qpa/qplatformnativeinterface.h>

#include <wayland-client.h>

#include "xdg-activation-v1-client-protocol.h"
#endif

namespace island {

#ifdef HAS_XDG_ACTIVATION
namespace {

constexpr int kTokenWaitMs = 500; // KWin answers within a frame; past this the click goes on without a token

class XdgActivation : public QObject {
public:
    explicit XdgActivation(QGuiApplication *app) : QObject(app) {
        auto *native = app->nativeInterface<QNativeInterface::QWaylandApplication>();
        m_display = native ? native->display() : nullptr;
        if (!m_display)
            return;
        m_registry = wl_display_get_registry(m_display);
        static const wl_registry_listener listener{&XdgActivation::global, &XdgActivation::globalRemove};
        wl_registry_add_listener(m_registry, &listener, this);
        wl_display_flush(m_display);
        app->installEventFilter(this); // the window the user pressed last is the one the token is for
        setActivationTokenSource([this](ActivationTokenDone done) { request(std::move(done)); });
    }
    ~XdgActivation() override {
        setActivationTokenSource({});
        if (m_activation)
            xdg_activation_v1_destroy(m_activation);
        if (m_registry)
            wl_registry_destroy(m_registry);
    }

protected:
    bool eventFilter(QObject *obj, QEvent *e) override {
        if (e->type() == QEvent::MouseButtonPress || e->type() == QEvent::TouchBegin)
            if (auto *w = qobject_cast<QWindow *>(obj))
                m_pressed = w;
        return false;
    }

private:
    // one token request: finished by its done event or by the timeout, whichever is first
    struct Pending : QObject {
        ActivationTokenDone done;
        xdg_activation_token_v1 *token = nullptr;
        void finish(const QString &value) {
            if (!token)
                return;
            xdg_activation_token_v1_destroy(token);
            token = nullptr;
            const ActivationTokenDone cb = std::move(done);
            deleteLater();
            if (cb)
                cb(value);
        }
    };

    static void global(void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t) {
        auto *self = static_cast<XdgActivation *>(data);
        if (!self->m_activation && qstrcmp(interface, xdg_activation_v1_interface.name) == 0)
            self->m_activation = static_cast<xdg_activation_v1 *>(wl_registry_bind(registry, name, &xdg_activation_v1_interface, 1));
    }
    static void globalRemove(void *, wl_registry *, uint32_t) {}
    static void tokenDone(void *data, xdg_activation_token_v1 *, const char *token) {
        static_cast<Pending *>(data)->finish(QString::fromUtf8(token));
    }

    void request(ActivationTokenDone done) {
        auto *native = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
        if (!m_activation || !native) {
            done(QString());
            return;
        }
        auto *p = new Pending;
        p->setParent(this);
        p->done = std::move(done);
        p->token = xdg_activation_v1_get_activation_token(m_activation);
        static const xdg_activation_token_v1_listener listener{&XdgActivation::tokenDone};
        xdg_activation_token_v1_add_listener(p->token, &listener, p);
        // the press that led here: KWin grants a token only for a recent input serial on the requesting surface
        wl_seat *seat = native->lastInputSeat() ? native->lastInputSeat() : native->seat();
        if (seat)
            xdg_activation_token_v1_set_serial(p->token, native->lastInputSerial(), seat);
        QWindow *w = m_pressed ? m_pressed.data() : QGuiApplication::focusWindow();
        if (w && w->handle())
            if (auto *surface = static_cast<wl_surface *>(
                    QGuiApplication::platformNativeInterface()->nativeResourceForWindow("surface", w)))
                xdg_activation_token_v1_set_surface(p->token, surface);
        xdg_activation_token_v1_commit(p->token);
        wl_display_flush(m_display);
        QTimer::singleShot(kTokenWaitMs, p, [p] { p->finish(QString()); });
    }

    wl_display *m_display = nullptr;
    wl_registry *m_registry = nullptr;
    xdg_activation_v1 *m_activation = nullptr;
    QPointer<QWindow> m_pressed;
};

} // namespace
#endif

void installXdgActivation(QGuiApplication *app) {
#ifdef HAS_XDG_ACTIVATION
    if (app && QGuiApplication::platformName().startsWith(QLatin1String("wayland")))
        new XdgActivation(app);
#else
    Q_UNUSED(app);
#endif
}

} // namespace island
