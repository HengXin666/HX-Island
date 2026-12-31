// The AppImage swap guard (HX-UI-Qt update/swap_guard.h): a new build counts its starts until it confirms itself,
// which it does once it owns org.hx.Island1 on the session bus; hx-appimage-install.sh --wait-confirm waits for that
#pragma once

#include <optional>

namespace island {

// First thing in main: an exit code when this start must end because the previous build was put back
std::optional<int> guardSwapStartup();
// Once the hub is up: confirms a pending swap when this process owns org.hx.Island1
void confirmSwapOnBus();

} // namespace island
