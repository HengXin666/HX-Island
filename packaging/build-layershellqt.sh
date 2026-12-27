#!/usr/bin/env bash
# Builds LayerShellQt from the KDE release tarball against the Qt that will be bundled, installs it into PREFIX.
# The AppImage needs this: LayerShellQt uses QtWaylandClient's private API, so it must match the bundled Qt
# exactly, and ubuntu-24.04 has no Qt 6 build of it at all. extra-cmake-modules is built first (ubuntu's is KF5).
#
# 6.6 is the first release with Window::setScreen, which hx-island calls along with setActivateOnShow (6.5) and
# setDesiredSize (6.4); it requires Qt >= 6.10, so the AppImage bundles Qt 6.10, not the 6.8 API floor.
#
# Usage: packaging/build-layershellqt.sh PREFIX
# Environment: QMAKE / QT_ROOT_DIR (the Qt to build against), LSQ_WORK (download+build dir, default PREFIX/../lsq-work)
set -euo pipefail

ECM_VERSION=6.22.0 # layer-shell-qt 6.6 wants KF6 6.22
ECM_SHA256=cb83a69571b277c20b3a6567ef0b6f39bf29c43a619282bf4bb076feb4c609a6
LSQ_VERSION=6.6.7 # needs Qt >= 6.10.0
LSQ_SHA256=4b2314fadc6d6d5611c8ace1e6927c65c8303fb6cafc4f228fe9f8ee5eade9cf
LSQ_QT_MIN=6.10.0

PREFIX="${1:?usage: build-layershellqt.sh PREFIX}"
mkdir -p "${PREFIX}"
PREFIX="$(cd -- "${PREFIX}" && pwd)"
WORK="${LSQ_WORK:-$(dirname -- "${PREFIX}")/lsq-work}"
mkdir -p "${WORK}"

log() { printf '\033[1m==> %s\033[0m\n' "$*"; }
die() { echo "error: $*" >&2; exit 1; }

find_qmake() {
    if [[ -n "${QMAKE:-}" ]]; then printf '%s' "${QMAKE}"; return; fi
    if [[ -n "${QT_ROOT_DIR:-}" && -x "${QT_ROOT_DIR}/bin/qmake" ]]; then printf '%s' "${QT_ROOT_DIR}/bin/qmake"; return; fi
    command -v qmake6 || command -v qmake || die "no qmake found; set QMAKE or QT_ROOT_DIR"
}

# fetch_src <url> <sha256> <dir>: download, verify, unpack into WORK/<dir>
fetch_src() {
    local url="$1" sum="$2" dir="$3" tarball
    tarball="${WORK}/$(basename -- "${url}")"
    if [[ ! -f "${tarball}" ]] || ! echo "${sum}  ${tarball}" | sha256sum -c --status; then
        log "download ${url}"
        curl --fail --silent --show-error --location --retry 3 --output "${tarball}.tmp" "${url}"
        mv "${tarball}.tmp" "${tarball}"
    fi
    echo "${sum}  ${tarball}" | sha256sum -c --quiet || die "sha256 mismatch for ${url}"
    [[ -d "${WORK}/${dir}" ]] || tar -C "${WORK}" -xf "${tarball}"
}

qmake="$(find_qmake)"
qt_prefix="$("${qmake}" -query QT_INSTALL_PREFIX)"
qt_version="$("${qmake}" -query QT_VERSION)"
if [[ "$(printf '%s\n' "${LSQ_QT_MIN}" "${qt_version}" | sort -V | head -n1)" != "${LSQ_QT_MIN}" ]]; then
    die "layer-shell-qt ${LSQ_VERSION} needs Qt >= ${LSQ_QT_MIN}, ${qmake} is ${qt_version}"
fi
log "LayerShellQt ${LSQ_VERSION} (ECM ${ECM_VERSION}) against Qt ${qt_version} in ${qt_prefix} -> ${PREFIX}"

fetch_src "https://download.kde.org/stable/frameworks/${ECM_VERSION%.*}/extra-cmake-modules-${ECM_VERSION}.tar.xz" \
    "${ECM_SHA256}" "extra-cmake-modules-${ECM_VERSION}"
cmake -S "${WORK}/extra-cmake-modules-${ECM_VERSION}" -B "${WORK}/build-ecm" -G Ninja \
    -DCMAKE_INSTALL_PREFIX="${PREFIX}" -DBUILD_TESTING=OFF -DBUILD_HTML_DOCS=OFF -DBUILD_MAN_DOCS=OFF \
    -DBUILD_QTHELP_DOCS=OFF -DBUILD_DOC=OFF >/dev/null
cmake --build "${WORK}/build-ecm" >/dev/null
cmake --install "${WORK}/build-ecm" >/dev/null

fetch_src "https://download.kde.org/stable/plasma/${LSQ_VERSION}/layer-shell-qt-${LSQ_VERSION}.tar.xz" \
    "${LSQ_SHA256}" "layer-shell-qt-${LSQ_VERSION}"
cmake -S "${WORK}/layer-shell-qt-${LSQ_VERSION}" -B "${WORK}/build-lsq" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="${PREFIX}" -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_PREFIX_PATH="${qt_prefix};${PREFIX}" \
    -DBUILD_TESTING=OFF -DKDE_INSTALL_USE_QT_SYS_PATHS=OFF
cmake --build "${WORK}/build-lsq"
cmake --install "${WORK}/build-lsq"

[[ -f "${PREFIX}/lib/libLayerShellQtInterface.so.6" ]] || die "libLayerShellQtInterface.so.6 not installed under ${PREFIX}/lib"
[[ -n "$(find "${PREFIX}" -name liblayer-shell.so -path '*wayland-shell-integration*' -print -quit)" ]] \
    || die "layer-shell plugin not installed under ${PREFIX}"
log "LayerShellQt ${LSQ_VERSION} installed in ${PREFIX}"
