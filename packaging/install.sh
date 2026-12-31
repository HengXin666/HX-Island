#!/usr/bin/env bash
# Build with the system Qt (+ LayerShellQt), install into ~/.local and enable the systemd user unit
# Usage: packaging/install.sh [build-dir]   (extra cmake args via CMAKE_ARGS="...")
# hx-upgrade: allow local-build-in-install 安全红线 5 例外
set -euo pipefail
src="$(cd "$(dirname "$0")/.." && pwd)"
build="${1:-$src/build}"
prefix="${PREFIX:-$HOME/.local}"

cmake -S "$src" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
    -DCMAKE_INSTALL_PREFIX="$prefix" ${CMAKE_ARGS:-}
cmake --build "$build"
cmake --install "$build"

if ! grep -q HAS_LAYERSHELL "$build/CMakeFiles/hx-island.dir/flags.make" 2>/dev/null \
    && ! grep -rq HAS_LAYERSHELL "$build/build.ninja" 2>/dev/null; then
    echo "warning: built without LayerShellQt (install layer-shell-qt): the island will be a plain window" >&2
fi

# KWin script: tells the island which screen holds the focused window (live activities show only there). Without it
# the island falls back to the screen last hovered, then the primary
if command -v kpackagetool6 >/dev/null 2>&1; then
    if kpackagetool6 --type KWin/Script --show hx-island >/dev/null 2>&1; then
        kpackagetool6 --type KWin/Script -u "$src/kwin/hx-island"
    else
        kpackagetool6 --type KWin/Script -i "$src/kwin/hx-island"
    fi
    command -v kwriteconfig6 >/dev/null 2>&1 && kwriteconfig6 --file kwinrc --group Plugins --key hx-islandEnabled true
    command -v qdbus6 >/dev/null 2>&1 && { qdbus6 org.kde.KWin /KWin reconfigure >/dev/null 2>&1 || true; }
else
    echo "warning: no kpackagetool6: KWin script not installed; activities follow the hovered screen" >&2
fi
# the app icon (hicolor 256) is new: refresh caches so the launcher and task switcher pick it up
command -v kbuildsycoca6 >/dev/null 2>&1 && { kbuildsycoca6 >/dev/null 2>&1 || true; }

# the unit went to $prefix/share/systemd/user with the install
systemctl --user daemon-reload
systemctl --user enable --now hx-island.service
systemctl --user --no-pager status hx-island.service | head -n 5 || true
echo "installed $prefix/bin/hx-island; config: ~/.config/HXLoLi/hx-island.conf"
