#!/usr/bin/env bash
# Installs, updates or rolls back HX-Island from its GitHub Release; nothing is built. The swap is HX-UI-Qt's
# hx-appimage-install.sh, shipped in the same release and checked against its SHA256SUMS:
#   ~/Apps/HX-Island-<ver>-x86_64.AppImage       the release; ~/Apps/HX-Island.AppImage links to it
#   ~/Apps/.old/                                 the builds it replaced (newest 3) and the swap record
#   the unit restarts on the new build, which confirms itself once it owns org.hx.Island1 on the session bus;
#   without that within --timeout seconds (default 60) the previous build is put back and restarted
# Around the swap, the island's own pieces:
#   ~/.config/systemd/user/hx-island.service     ExecStart= ~/Apps/HX-Island.AppImage, written before the restart;
#                                                shadows a native unit in ~/.local/share/systemd/user
#   ~/.local/share/hx-island/hx-appimage-install.sh  the checked copy, for rollback and status offline
#   icon, desktop entry, KWin script             from the new AppImage (KWin reloads only this script)
# Usage:
#   packaging/install-appimage.sh [install] [--tag vX.Y.Z | --base URL] [--repo OWNER/REPO] [--timeout S] [--force]
#   packaging/install-appimage.sh rollback | status
# --base is a release download directory (file:// works) holding SHA256SUMS, the AppImage and hx-appimage-install.sh;
# --repo defaults to this checkout's origin
# Environment: APPS_DIR (default ~/Apps), HX_SYSTEMCTL (default systemctl)
set -euo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd -- "${HERE}/.." && pwd)"
APP=HX-Island
UNIT=hx-island.service
APPS_DIR="${APPS_DIR:-${HOME}/Apps}"
LINK="${APPS_DIR}/${APP}.AppImage"
DATA_HOME="${XDG_DATA_HOME:-${HOME}/.local/share}"
CONFIG_HOME="${XDG_CONFIG_HOME:-${HOME}/.config}"
SHARED="${DATA_HOME}/hx-island/hx-appimage-install.sh"
ICON_DEST="${DATA_HOME}/icons/hicolor/256x256/apps/hx-island.png"
DESKTOP_DEST="${DATA_HOME}/applications/hx-island.desktop"
UNIT_DEST="${CONFIG_HOME}/systemd/user/${UNIT}"
SYSTEMCTL="${HX_SYSTEMCTL:-systemctl}"

log() { printf '\033[1m==> %s\033[0m\n' "$*"; }
warn() { echo "warning: $*" >&2; }
die() { echo "error: $*" >&2; exit 1; }

cmd=install
case "${1:-}" in install | rollback | status) cmd="$1"; shift ;; esac
REPO="" TAG="" BASE="" pass=()
while (($#)); do
    case "$1" in
        --repo) REPO="${2:?}"; shift ;;
        --tag) TAG="${2:?}"; shift ;;
        --base) BASE="${2:?}"; shift ;;
        --timeout) pass+=(--timeout "${2:?}"); shift ;;
        --force) pass+=(--force) ;;
        *) die "unknown argument $1 (see the header of $0)" ;;
    esac
    shift
done

have_systemd() { "${SYSTEMCTL}" --user show-environment >/dev/null 2>&1; }
unit_args=()
have_systemd && unit_args=(--unit "${UNIT}")

if [[ "${cmd}" != install ]]; then
    [[ -f "${SHARED}" ]] || die "no ${SHARED}: nothing was installed by this script yet"
    exec bash "${SHARED}" "${cmd}" --app "${APP}" "${unit_args[@]}"
fi

if [[ -z "${BASE}" ]]; then
    if [[ -z "${REPO}" ]]; then
        origin="$(git -C "${ROOT}" remote get-url origin 2>/dev/null || true)"
        REPO="$(sed -nE 's#^.*github\.com[:/]([^/]+/[^/]+)/?$#\1#p' <<<"${origin%.git}")"
        [[ -n "${REPO}" ]] || die "cannot tell the GitHub repo from origin; pass --repo OWNER/REPO"
    fi
    if [[ -z "${TAG}" ]]; then
        TAG="$(curl -fsSL --retry 3 -o /dev/null -w '%{url_effective}' "https://github.com/${REPO}/releases/latest")" ||
            die "no release in ${REPO}"
        [[ "${TAG}" == */releases/tag/* ]] || die "${REPO} has no latest release"
        TAG="${TAG##*/releases/tag/}"
    fi
    BASE="https://github.com/${REPO}/releases/download/${TAG}"
fi

tmp="$(mktemp -d)"
trap 'rm -rf -- "${tmp}"' EXIT

log "hx-appimage-install.sh from ${BASE}"
curl -fsSL --retry 3 -o "${tmp}/SHA256SUMS" "${BASE}/SHA256SUMS" || die "no SHA256SUMS at ${BASE}"
grep -qE ' \*?hx-appimage-install\.sh$' "${tmp}/SHA256SUMS" ||
    die "this release does not ship hx-appimage-install.sh (it predates it); pick a newer one"
curl -fsSL --retry 3 -o "${tmp}/hx-appimage-install.sh" "${BASE}/hx-appimage-install.sh" ||
    die "no hx-appimage-install.sh at ${BASE}"
(cd "${tmp}" && grep -E ' \*?hx-appimage-install\.sh$' SHA256SUMS | sha256sum -c --quiet -) ||
    die "hx-appimage-install.sh does not match SHA256SUMS; nothing changed"
mkdir -p "$(dirname -- "${SHARED}")"
install -m 0755 "${tmp}/hx-appimage-install.sh" "${SHARED}.new"
mv -f "${SHARED}.new" "${SHARED}"

# the unit starts the link, so the restart inside the swap runs the new build
log "user unit -> ${UNIT_DEST}"
mkdir -p "$(dirname -- "${UNIT_DEST}")"
unit_src="${UNIT_DEST}"
[[ -f "${unit_src}" ]] || unit_src="${HERE}/hx-island.service.in"
fuse_env=""
if ! command -v fusermount3 >/dev/null && ! command -v fusermount >/dev/null; then
    warn "no fusermount3/fusermount: the service will run the AppImage with APPIMAGE_EXTRACT_AND_RUN=1 (install fuse3)"
    fuse_env="Environment=APPIMAGE_EXTRACT_AND_RUN=1"
fi
awk -v exec="ExecStart=${LINK}" -v fuse="${fuse_env}" '
    /^ExecStart=/ { print exec; if (fuse != "") print fuse; next }
    /^Environment=APPIMAGE_EXTRACT_AND_RUN=/ { next }
    # the old units throttled the island at 120M (every open stalled ~2 s on reclaim): take the current ceiling
    /^MemoryHigh=120M$/ { print "MemoryHigh=1G"; next }
    { print }' "${unit_src}" > "${UNIT_DEST}.new"
grep -q "^ExecStart=${LINK}\$" "${UNIT_DEST}.new" || die "could not set ExecStart in ${unit_src}"
if cmp -s "${UNIT_DEST}.new" "${UNIT_DEST}" 2>/dev/null; then
    rm -f "${UNIT_DEST}.new"
else
    mv -f "${UNIT_DEST}.new" "${UNIT_DEST}"
    if have_systemd; then
        log "systemctl --user: unit changed: daemon-reload, reenable"
        "${SYSTEMCTL}" --user daemon-reload
        # reenable: a wants/ link made by the native install may name the old unit file
        "${SYSTEMCTL}" --user reenable "${UNIT}"
    fi
fi
((${#unit_args[@]})) ||
    warn "no systemd user manager reachable: the swap is not watched; start it in the session with 'systemctl --user enable --now ${UNIT}'"

bash "${SHARED}" install --app "${APP}" --base "${BASE}" "${unit_args[@]}" --wait-confirm "${pass[@]}"

# pull files out of the new AppImage without FUSE (the runtime's --appimage-extract takes a glob)
(cd "${tmp}" && "${LINK}" --appimage-extract 'usr/share/*' >/dev/null 2>&1) || true
ext="${tmp}/squashfs-root"

log "icon -> ${ICON_DEST}"
mkdir -p "$(dirname -- "${ICON_DEST}")"
icon="${ext}/usr/share/icons/hicolor/256x256/apps/hx-island.png"
[[ -f "${icon}" ]] || icon="${ROOT}/assets/hx-island.png"
[[ -f "${icon}" ]] && install -m 0644 "${icon}" "${ICON_DEST}"

log "desktop entry -> ${DESKTOP_DEST}"
mkdir -p "$(dirname -- "${DESKTOP_DEST}")"
cat > "${DESKTOP_DEST}.new" <<EOF
[Desktop Entry]
Type=Application
Name=HX-Island
GenericName=灵动岛
Comment=屏幕顶部的灵动岛: 正在播放, 网速, 录音, 提醒
Exec=${LINK}
TryExec=${LINK}
Icon=hx-island
Categories=Utility;
NoDisplay=true
X-KDE-Wayland-Interfaces=zwlr_layer_shell_v1
EOF
mv -f "${DESKTOP_DEST}.new" "${DESKTOP_DEST}"
if command -v update-desktop-database >/dev/null; then
    update-desktop-database -q "$(dirname -- "${DESKTOP_DEST}")" || true
fi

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
echo "installed ${LINK} ($(cat "${ext}/usr/share/hx-island-bundle.txt" 2>/dev/null || readlink "${LINK}"))"
