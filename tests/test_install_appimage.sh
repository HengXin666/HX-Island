#!/usr/bin/env bash
# packaging/install-appimage.sh against releases on disk (file:// base) with fake AppImages and a fake systemctl:
# a first install over a plain AppImage file, an upgrade the new build confirms, one it never confirms (rolled back,
# version rejected), rollback by hand, and releases whose shared script is missing or does not match SHA256SUMS
# Usage: test_install_appimage.sh <HX-UI-Qt packaging/hx-appimage-install.sh>
set -euo pipefail
SHARED_SRC="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
SCRIPT="$(cd "$(dirname "$0")/../packaging" && pwd)/install-appimage.sh"
d="$(mktemp -d)"; trap 'rm -rf -- "${d}"' EXIT
export HOME="${d}/home" XDG_DATA_HOME="${d}/home/.local/share" XDG_CONFIG_HOME="${d}/home/.config"
export APPS_DIR="${d}/home/Apps" HX_SYSTEMCTL="${d}/systemctl"
mkdir -p "${HOME}" "${APPS_DIR}"
A="${APPS_DIR}"
ARCH="$(uname -m)"
fails=0

ok() { echo "ok   $*"; }
bad() { echo "FAIL $*"; fails=$((fails + 1)); [[ -n "${DEBUG:-}" ]] && cat "${d}/out" || true; }
check() { local what="$1"; shift; if "$@"; then ok "${what}"; else bad "${what}"; fi; }
fails_to() { ! "$@"; }
rec() { sed -n "s/^ *\"$1\": \"\\(.*\\)\",\\{0,1\\}\$/\\1/p" "${A}/.old/HX-Island.swap.json"; }
linked() { [[ "$(readlink "${A}/HX-Island.AppImage")" == "HX-Island-$1-${ARCH}.AppImage" ]]; }

# release <version> [noscript|badscript]: rel/<version>/{HX-Island-<version>-<arch>.AppImage,hx-appimage-install.sh,SHA256SUMS}
release() {
    local v="$1" dir="${d}/rel/$1" f
    mkdir -p "${dir}"
    f="HX-Island-${v}-${ARCH}.AppImage"
    cp "$(type -P true)" "${dir}/${f}"
    printf 'AI\002' | dd of="${dir}/${f}" bs=1 seek=8 conv=notrunc status=none
    printf '\nbuild-%s\n' "${v}" >> "${dir}/${f}"
    cp "${SHARED_SRC}" "${dir}/hx-appimage-install.sh"
    (cd "${dir}" && sha256sum "${f}" hx-appimage-install.sh > SHA256SUMS)
    case "${2:-}" in
        noscript) sed -i '/hx-appimage-install/d' "${dir}/SHA256SUMS" ;;
        badscript) echo '# changed' >> "${dir}/hx-appimage-install.sh" ;;
    esac
    return 0
}
run() { bash "${SCRIPT}" "$@" >"${d}/out" 2>&1; }
inst() { local v="$1"; shift; run install --base "file://${d}/rel/${v}" --timeout 4 "$@"; }

# fake systemctl: logs its calls; restart marks the swap confirmed the way the island does once it owns
# org.hx.Island1, unless the file `silent` exists (the new build never gets on the bus)
cat > "${HX_SYSTEMCTL}" <<EOF
#!/usr/bin/env bash
echo "\$*" >> "${d}/calls"
rec="${A}/.old/HX-Island.swap.json"
case "\$2" in
  restart) [[ -f "${d}/silent" || ! -f "\${rec}" ]] || sed -i 's/"state": "pending"/"state": "confirmed"/' "\${rec}" ;;
  is-active) echo active ;;
esac
exit 0
EOF
chmod +x "${HX_SYSTEMCTL}"

for v in 0.4.0 0.5.0 0.6.0; do release "${v}"; done
release 0.7.0 noscript
release 0.8.0 badscript

printf 'a native-era AppImage' > "${A}/HX-Island.AppImage"
check "first install over a plain file" inst 0.4.0
check "link to 0.4.0" linked 0.4.0
check "plain file kept in .old" bash -c "ls '${A}'/.old/HX-Island-legacy-*.AppImage >/dev/null"
check "unit starts the link" grep -qx "ExecStart=${A}/HX-Island.AppImage" "${XDG_CONFIG_HOME}/systemd/user/hx-island.service"
check "unit reenabled" grep -q "reenable hx-island.service" "${d}/calls"
check "unit restarted" grep -q "restart hx-island.service" "${d}/calls"
check "swap confirmed" [ "$(rec state)" = confirmed ]
check "shared script kept for rollback" [ -x "${XDG_DATA_HOME}/hx-island/hx-appimage-install.sh" ]

U="${XDG_CONFIG_HOME}/systemd/user/hx-island.service"
sed -i 's/^MemoryHigh=.*/MemoryHigh=120M/' "${U}" # a unit from before the throttle was lifted
check "upgrade the new build confirms" inst 0.5.0
check "old 120M ceiling lifted" grep -qx "MemoryHigh=1G" "${U}"
check "link to 0.5.0" linked 0.5.0
check "0.4.0 kept in .old" [ -f "${A}/.old/HX-Island-0.4.0-${ARCH}.AppImage" ]

touch "${d}/silent"
check "upgrade that never confirms fails" fails_to inst 0.6.0
check "rolled back to 0.5.0" linked 0.5.0
check "record rolledBack" [ "$(rec state)" = rolledBack ]
check "0.6.0 rejected" grep -q '"0.6.0"' "${A}/.old/HX-Island.swap.json"
check "0.6.0 refused next time" fails_to inst 0.6.0
check "still 0.5.0" linked 0.5.0
rm -f "${d}/silent"

check "upgrade again" inst 0.6.0 --force
check "link to 0.6.0" linked 0.6.0
check "rollback by hand" run rollback
check "back to 0.5.0" linked 0.5.0
check "status names the swap" bash -c "bash '${SCRIPT}' status | grep -q 'rolledBack'"

check "release without the shared script refused" fails_to inst 0.7.0
check "says it predates it" grep -q "predates" "${d}/out"
check "tampered shared script refused" fails_to inst 0.8.0
check "nothing changed" linked 0.5.0

echo "${fails} failed"
((fails == 0))
