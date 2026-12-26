#!/usr/bin/env bash
# Build with the system Qt (+ LayerShellQt), install into ~/.local and enable the systemd user unit
# Usage: packaging/install.sh [build-dir]   (extra cmake args via CMAKE_ARGS="...")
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

# the unit went to $prefix/share/systemd/user with the install
systemctl --user daemon-reload
systemctl --user enable --now hx-island.service
systemctl --user --no-pager status hx-island.service | head -n 5 || true
echo "installed $prefix/bin/hx-island; config: ~/.config/HXLoLi/hx-island.conf"
