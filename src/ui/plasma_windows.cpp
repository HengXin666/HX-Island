#include "ui/plasma_windows.h"

#include "core/window_tasks.h"

#include <QGuiApplication>

#ifdef HAS_PLASMA_WM
#include <QHash>
#include <algorithm>
#include <QPointer>

#include <wayland-client.h>

#include "plasma-window-management-client-protocol.h"
#endif

namespace island {

#ifdef HAS_PLASMA_WM
namespace {

// 17: get_window_by_uuid + window_with_uuid and no deprecated stacking arrays; KWin 6.8 offers 21
constexpr uint32_t kMinVersion = 16;
constexpr uint32_t kWantVersion = 17;

class PlasmaWindows : public QObject {
public:
    PlasmaWindows(QGuiApplication *app, WindowTasks *tasks) : QObject(app), m_tasks(tasks) {
        auto *native = app->nativeInterface<QNativeInterface::QWaylandApplication>();
        m_display = native ? native->display() : nullptr;
        if (!m_display)
            return;
        m_registry = wl_display_get_registry(m_display);
        static const wl_registry_listener listener{&PlasmaWindows::global, &PlasmaWindows::globalRemove};
        wl_registry_add_listener(m_registry, &listener, this);
        wl_display_flush(m_display);
        tasks->activator = [this](const QString &id) { activate(id); };
    }
    ~PlasmaWindows() override {
        if (m_tasks)
            m_tasks->activator = nullptr;
        for (Win *w : std::as_const(m_windows)) {
            org_kde_plasma_window_destroy(w->proxy);
            delete w;
        }
        if (m_wm)
            org_kde_plasma_window_management_destroy(m_wm);
        if (m_registry)
            wl_registry_destroy(m_registry);
    }

private:
    struct Win {
        PlasmaWindows *self;
        org_kde_plasma_window *proxy;
        WindowState state;
        bool ready = false; // initial_state seen: announced from then on
    };

    static void global(void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
        auto *self = static_cast<PlasmaWindows *>(data);
        if (self->m_wm || qstrcmp(interface, org_kde_plasma_window_management_interface.name) != 0 || version < kMinVersion)
            return;
        self->m_wm = static_cast<org_kde_plasma_window_management *>(
            wl_registry_bind(registry, name, &org_kde_plasma_window_management_interface, std::min(version, kWantVersion)));
        static const org_kde_plasma_window_management_listener l{
            &PlasmaWindows::showDesktopChanged, &PlasmaWindows::windowLegacy, &PlasmaWindows::stackingOrder,
            &PlasmaWindows::stackingOrderUuid, &PlasmaWindows::windowWithUuid, &PlasmaWindows::stackingOrder2};
        org_kde_plasma_window_management_add_listener(self->m_wm, &l, self);
        qInfo("[windows] org_kde_plasma_window_management v%u", std::min(version, kWantVersion));
        if (self->m_tasks)
            self->m_tasks->setAvailable(true);
    }
    static void globalRemove(void *, wl_registry *, uint32_t) {}

    static void showDesktopChanged(void *, org_kde_plasma_window_management *, uint32_t) {}
    static void windowLegacy(void *, org_kde_plasma_window_management *, uint32_t) {}
    static void stackingOrder(void *, org_kde_plasma_window_management *, wl_array *) {}
    static void stackingOrderUuid(void *, org_kde_plasma_window_management *, const char *) {}
    static void stackingOrder2(void *, org_kde_plasma_window_management *) {}
    static void windowWithUuid(void *data, org_kde_plasma_window_management *wm, uint32_t, const char *uuid) {
        auto *self = static_cast<PlasmaWindows *>(data);
        const QString id = QString::fromUtf8(uuid);
        if (self->m_windows.contains(id))
            return;
        auto *w = new Win{self, org_kde_plasma_window_management_get_window_by_uuid(wm, uuid), {}};
        w->state.id = id;
        static const org_kde_plasma_window_listener l{
            &title, &appId, &stateChanged, &vdChanged, &themedIcon, &unmapped, &initialState, &parentWindow,
            &geometry, &iconChanged, &pidChanged, &vdEntered, &vdLeft, &appMenu, &activityEntered, &activityLeft,
            &resourceName, &clientGeometry, &mapped, &resourceClass};
        org_kde_plasma_window_add_listener(w->proxy, &l, w);
        self->m_windows.insert(id, w);
    }

    static Win *win(void *data) { return static_cast<Win *>(data); }
    static void changed(Win *w) {
        if (w->ready && w->self->m_tasks)
            w->self->m_tasks->upsert(w->state);
    }
    static void title(void *d, org_kde_plasma_window *, const char *t) { win(d)->state.title = QString::fromUtf8(t); changed(win(d)); }
    static void appId(void *d, org_kde_plasma_window *, const char *a) { win(d)->state.appId = QString::fromUtf8(a); changed(win(d)); }
    static void stateChanged(void *d, org_kde_plasma_window *, uint32_t f) { win(d)->state.flags = f; changed(win(d)); }
    static void themedIcon(void *d, org_kde_plasma_window *, const char *n) { win(d)->state.themedIcon = QString::fromUtf8(n); changed(win(d)); }
    static void pidChanged(void *d, org_kde_plasma_window *, uint32_t pid) { win(d)->state.pid = pid; changed(win(d)); }
    static void initialState(void *d, org_kde_plasma_window *) { win(d)->ready = true; changed(win(d)); }
    static void unmapped(void *d, org_kde_plasma_window *) {
        Win *w = win(d);
        PlasmaWindows *self = w->self;
        self->m_windows.remove(w->state.id);
        if (self->m_tasks)
            self->m_tasks->remove(w->state.id);
        org_kde_plasma_window_destroy(w->proxy);
        delete w;
    }
    static void vdChanged(void *, org_kde_plasma_window *, int32_t) {}
    static void parentWindow(void *, org_kde_plasma_window *, org_kde_plasma_window *) {}
    static void geometry(void *, org_kde_plasma_window *, int32_t, int32_t, uint32_t, uint32_t) {}
    static void iconChanged(void *, org_kde_plasma_window *) {}
    static void vdEntered(void *, org_kde_plasma_window *, const char *) {}
    static void vdLeft(void *, org_kde_plasma_window *, const char *) {}
    static void appMenu(void *, org_kde_plasma_window *, const char *, const char *) {}
    static void activityEntered(void *, org_kde_plasma_window *, const char *) {}
    static void activityLeft(void *, org_kde_plasma_window *, const char *) {}
    static void resourceName(void *, org_kde_plasma_window *, const char *) {}
    static void clientGeometry(void *, org_kde_plasma_window *, int32_t, int32_t, uint32_t, uint32_t) {}
    static void mapped(void *, org_kde_plasma_window *) {}
    static void resourceClass(void *, org_kde_plasma_window *, const char *) {}

    void activate(const QString &id) {
        Win *w = m_windows.value(id);
        if (!w)
            return;
        // the task bar's requestActivate: set the active flag (KWin un-minimises and raises it)
        org_kde_plasma_window_set_state(w->proxy, ORG_KDE_PLASMA_WINDOW_MANAGEMENT_STATE_ACTIVE,
                                        ORG_KDE_PLASMA_WINDOW_MANAGEMENT_STATE_ACTIVE);
        wl_display_flush(m_display);
    }

    QPointer<WindowTasks> m_tasks;
    wl_display *m_display = nullptr;
    wl_registry *m_registry = nullptr;
    org_kde_plasma_window_management *m_wm = nullptr;
    QHash<QString, Win *> m_windows;
};

} // namespace
#endif

void installPlasmaWindows(QGuiApplication *app, WindowTasks *tasks) {
#ifdef HAS_PLASMA_WM
    if (tasks && !tasks->fake())
        new PlasmaWindows(app, tasks);
#else
    Q_UNUSED(app);
    Q_UNUSED(tasks);
#endif
}

} // namespace island
