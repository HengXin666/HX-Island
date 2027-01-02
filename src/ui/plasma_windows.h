// Feeds WindowTasks (src/core/window_tasks.h) from KWin's org_kde_plasma_window_management on Qt's own wl_display:
// the window list Plasma's task bar shows, read-only. KWin 6.8 offers the global to any client (checked on the
// owner's machine with wayland-info: version 21); Plasma's LibTaskManager QML module itself cannot be loaded into
// the AppImage (it is built against the system Qt 6.12 and KDE Frameworks, the AppImage bundles Qt 6.10). No-op off
// Wayland, when the global is missing, or when the build had no wayland-client (HAS_PLASMA_WM): the list stays
// unavailable. A click sends the one request the task bar sends too: set_state(active).
#pragma once

class QGuiApplication;

namespace island {

class WindowTasks;

void installPlasmaWindows(QGuiApplication *app, WindowTasks *tasks);

} // namespace island
