#!/usr/bin/env bash
# Installs a HX-Island AppImage for the current user, replacing a native install's entry points. Idempotent.
#   ~/Apps/HX-Island.AppImage                                   the AppImage (replaced atomically; a running island
#                                                               keeps its old copy until the restart below)
#   ~/.local/share/icons/hicolor/256x256/apps/hx-island.png     icon, from the AppImage (fallback: assets/hx-island.png)
#   ~/.local/share/applications/hx-island.desktop               Exec= the AppImage
#   ~/.config/systemd/user/hx-island.service                    ExecStart= the AppImage; shadows the native unit in
#                                                               ~/.local/share/systemd/user; daemon-reload and
#                                                               reenable only when the unit changed; restart
#   ~/.local/share/kwin/scripts/hx-island                       the KWin script (focused and fullscreen outputs);
#                                                               when it changed, KWin reloads that one script
# Usage: packaging/install-appimage.sh [HX-Island-<ver>-x86_64.AppImage]   (default: newest HX-Island-*.AppImage in
#        the current directory, then in dist/)
# Environment: APPS_DIR (default ~/Apps)
set -euo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd -- "${HERE}/.." && pwd)"
APPS_DIR="${APPS_DIR:-${HOME}/Apps}"
DEST="${APPS_DIR}/HX-Island.AppImage"
DATA_HOME="${XDG_DATA_HOME:-${HOME}/.local/share}"
CONFIG_HOME="${XDG_CONFIG_HOME:-${HOME}/.config}"
ICON_DEST="${DATA_HOME}/icons/hicolor/256x256/apps/hx-island.png"
DESKTOP_DEST="${DATA_HOME}/applications/hx-island.desktop"
UNIT_DEST="${CONFIG_HOME}/systemd/user/hx-island.service"

log() { printf '\033[1m==> %s\033[0m\n' "$*"; }
warn() { echo "warning: $*" >&2; }
die() { echo "error: $*" >&2; exit 1; }

newest() { # newest file matching the glob among the arguments, or nothing
    local f best=""
    for f in "$@"; do [[ -f "${f}" && ( -z "${best}" || "${f}" -nt "${best}" ) ]] && best="${f}"; done
    printf '%s' "${best}"
}

src="${1:-}"
if [[ -z "${src}" ]]; then
    src="$(newest ./HX-Island-*.AppImage)"
    [[ -n "${src}" ]] || src="$(newest "${ROOT}"/dist/HX-Island-*.AppImage)"
    [[ -n "${src}" ]] || die "no HX-Island-*.AppImage here or in dist/; pass its path"
fi
[[ -f "${src}" ]] || die "${src}: no such file"
# type 2 AppImages carry "AI\x02" at offset 8
[[ "$(od -An -c -j8 -N3 "${src}" | tr -d ' ')" == 'AI002' ]] || die "${src} is not a type 2 AppImage"
src="$(readlink -f "${src}")"

log "AppImage -> ${DEST}"
mkdir -p "${APPS_DIR}"
if [[ "${src}" != "$(readlink -f "${DEST}" 2>/dev/null || true)" ]]; then
    install -m 0755 "${src}" "${DEST}.new"
    mv -f "${DEST}.new" "${DEST}"
fi
chmod 0755 "${DEST}"

# pull files out of the AppImage without FUSE (the runtime's --appimage-extract takes a glob)
tmp="$(mktemp -d)"
trap 'rm -rf "${tmp}"' EXIT
(cd "${tmp}" && "${DEST}" --appimage-extract 'usr/share/*' >/dev/null 2>&1) || true
ext="${tmp}/squashfs-root"

log "icon -> ${ICON_DEST}"
mkdir -p "$(dirname -- "${ICON_DEST}")"
icon="${ext}/usr/share/icons/hicolor/256x256/apps/hx-island.png"
[[ -f "${icon}" ]] || icon="${ROOT}/assets/hx-island.png"
[[ -f "${icon}" ]] || die "no icon in the AppImage and no assets/hx-island.png next to this script"
install -m 0644 "${icon}" "${ICON_DEST}"

log "desktop entry -> ${DESKTOP_DEST}"
mkdir -p "$(dirname -- "${DESKTOP_DEST}")"
cat > "${DESKTOP_DEST}.new" <<EOF
[Desktop Entry]
Type=Application
Name=HX-Island
GenericName=灵动岛
Comment=屏幕顶部的灵动岛: 正在播放, 网速, 录音, 提醒
Exec=${DEST}
TryExec=${DEST}
Icon=hx-island
Categories=Utility;
NoDisplay=true
X-KDE-Wayland-Interfaces=zwlr_layer_shell_v1
EOF
mv -f "${DESKTOP_DEST}.new" "${DESKTOP_DEST}"
if command -v update-desktop-database >/dev/null; then
    update-desktop-database -q "$(dirname -- "${DESKTOP_DEST}")" || true
fi

log "user unit -> ${UNIT_DEST}"
mkdir -p "$(dirname -- "${UNIT_DEST}")"
# base: the unit this AppImage was built with, else one already here, else the repo template
unit_src=""
for f in "${ext}/usr/share/systemd/user/hx-island.service" "${UNIT_DEST}" "${ROOT}/packaging/hx-island.service.in"; do
    if [[ -f "${f}" ]]; then unit_src="${f}"; break; fi
done
[[ -n "${unit_src}" ]] || die "no hx-island.service to start from"
fuse_env=""
if ! command -v fusermount3 >/dev/null && ! command -v fusermount >/dev/null; then
    warn "no fusermount3/fusermount: the service will run the AppImage with APPIMAGE_EXTRACT_AND_RUN=1 (install fuse3)"
    fuse_env="Environment=APPIMAGE_EXTRACT_AND_RUN=1"
fi
awk -v exec="ExecStart=${DEST}" -v fuse="${fuse_env}" '
    /^ExecStart=/ { print exec; if (fuse != "") print fuse; next }
    /^Environment=APPIMAGE_EXTRACT_AND_RUN=/ { next }
    { print }' "${unit_src}" > "${UNIT_DEST}.new"
grep -q "^ExecStart=${DEST}\$" "${UNIT_DEST}.new" || die "could not set ExecStart in ${unit_src}"
unit_changed=1
cmp -s "${UNIT_DEST}.new" "${UNIT_DEST}" 2>/dev/null && unit_changed=0
mv -f "${UNIT_DEST}.new" "${UNIT_DEST}"

kwin_src="${ext}/usr/share/kwin/scripts/hx-island"
kwin_dest="${DATA_HOME}/kwin/scripts/hx-island"
if [[ -d "${kwin_src}" ]] && command -v kpackagetool6 >/dev/null; then
    if diff -rq "${kwin_src}" "${kwin_dest}" >/dev/null 2>&1; then
        log "KWin script unchanged"
    else
        log "KWin script -> ${kwin_dest}"
        if [[ -d "${kwin_dest}" ]]; then
            kpackagetool6 --type KWin/Script -u "${kwin_src}" >/dev/null
        else
            kpackagetool6 --type KWin/Script -i "${kwin_src}" >/dev/null
        fi
        command -v kwriteconfig6 >/dev/null && kwriteconfig6 --file kwinrc --group Plugins --key hx-islandEnabled true
        # reload only this script: unload it, then start() loads the enabled scripts that are not running
        if command -v gdbus >/dev/null; then
            gdbus call --session --dest org.kde.KWin --object-path /Scripting \
                --method org.kde.kwin.Scripting.unloadScript hx-island >/dev/null 2>&1 || true
            gdbus call --session --dest org.kde.KWin --object-path /Scripting \
                --method org.kde.kwin.Scripting.start >/dev/null 2>&1 || warn "KWin did not reload the script; it loads at the next login"
        fi
    fi
fi

if [[ -x "${HOME}/.local/bin/hx-island" ]]; then
    warn "a native ~/.local/bin/hx-island is still installed; the unit above no longer uses it (remove it when happy)"
fi

if systemctl --user show-environment >/dev/null 2>&1; then
    if [[ "${unit_changed}" == 1 ]]; then
        log "systemctl --user: unit changed: daemon-reload, reenable"
        systemctl --user daemon-reload
        # reenable: a wants/ link made by the native install may name the old unit file
        systemctl --user reenable hx-island.service
    fi
    log "systemctl --user: restart hx-island"
    systemctl --user restart hx-island.service \
        || warn "restart failed (outside a graphical session the unit is Requisite=graphical-session.target)"
    systemctl --user --no-pager --lines=0 status hx-island.service || true
else
    warn "no systemd user manager reachable: run 'systemctl --user daemon-reload && systemctl --user enable --now hx-island' in the session"
fi
echo "installed ${DEST} ($(cat "${ext}/usr/share/hx-island-bundle.txt" 2>/dev/null || echo 'version unknown'))"
