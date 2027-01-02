// xdg-activation-v1 token source for the island (#117 row 8): a token made from the island surface the user just
// pressed (that press's serial and seat), so the app a notification click hands over to may raise its window
// under KWin's focus-stealing prevention. Installed once after QGuiApplication; a no-op off Wayland or when the
// build had no wayland-client / Qt private headers (HAS_XDG_ACTIVATION), and then tokens are simply "".
#pragma once

class QGuiApplication;

namespace island {

void installXdgActivation(QGuiApplication *app);

} // namespace island
