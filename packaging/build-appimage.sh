#!/usr/bin/env bash
# Builds dist/HX-Island-<version>-<arch>.AppImage, dist/hx-appimage-install.sh (HX-UI-Qt's) and dist/SHA256SUMS:
# hx-island (Release, real hub) linked against
# LayerShellQt 6.6 built from source for the bundled Qt (>= 6.10) (packaging/build-layershellqt.sh), Qt deployed by linuxdeploy +
# linuxdeploy-plugin-qt (Quick, QuickControls2 Basic, DBus, Network, wayland/offscreen platforms; no xcb, the owner forbids X11), the wayland
# shell integrations (xdg-shell and LayerShellQt's layer-shell) copied by hand, packed by appimagetool. The song bars
# link libpipewire-0.3 from the host (never bundled: the client library must match the host's daemon and SPA plugins).
# Tools are pinned and sha256-checked (same releases as HX-Hako's gui/packaging/build-appimage.sh).
#
# Environment:
#   ISLAND_APPIMAGE_ARCH   x86_64 (default, the released asset) or aarch64 (local experiments only)
#   ISLAND_EXPECT_VERSION  fail unless project(VERSION) in CMakeLists.txt equals this (CI: from the tag)
#   BUILD_DIR, DIST_DIR    default build/appimage and dist
#   ISLAND_APPIMAGE_TOOLS  cache dir for the downloaded tools (default $BUILD_DIR/tools)
#   QMAKE                  qmake of the Qt to deploy (default: $QT_ROOT_DIR/bin/qmake, qmake6 or qmake)
#   FCITX5_QT_PREFIX       an install of the fcitx5-qt plugin built against that Qt (default: build it into
#                          $BUILD_DIR/fcitx5-qt with packaging/build-fcitx5-qt.sh; ISLAND_NO_FCITX=1 skips it)
#   LAYERSHELLQT_PREFIX    an install of LayerShellQt built against that Qt (default: build it into
#                          $BUILD_DIR/layershellqt); ISLAND_SYSTEM_LAYERSHELLQT=1 uses whatever CMake finds
#   ISLAND_APPDIR_ONLY=1   stop after the AppDir is deployed and checked (no appimagetool)
#   HXUI_GIT               HX-UI-Qt git URL (default: derived from origin by CMake)
#   FETCHCONTENT_SOURCE_DIR_HXUIQT  build against a local HX-UI-Qt checkout
# shellcheck disable=SC2034,SC2016  # pins are read through pick(); '$ORIGIN' is for patchelf, not the shell
set -euo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd -- "${HERE}/.." && pwd)"

# pins (same releases as HX-Hako gui/packaging/build-appimage.sh)
LINUXDEPLOY_VERSION=1-alpha-20251107-1
LINUXDEPLOY_SHA256_x86_64=c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d
LINUXDEPLOY_SHA256_aarch64=620095110d693282b8ebeb244a95b5e911cf8f65f76c88b4b47d16ae6346fcff
LINUXDEPLOY_QT_VERSION=1-alpha-20250213-1
LINUXDEPLOY_QT_SHA256_x86_64=15106be885c1c48a021198e7e1e9a48ce9d02a86dd0a1848f00bdbf3c1c92724
LINUXDEPLOY_QT_SHA256_aarch64=bf1c24aff6d749b5cf423afad6f15abd4440f81dec1aab95706b25f6667cdcf1
APPIMAGETOOL_VERSION=1.9.1
APPIMAGETOOL_SHA256_x86_64=ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
APPIMAGETOOL_SHA256_aarch64=f0837e7448a0c1e4e650a93bb3e85802546e60654ef287576f46c71c126a9158

ARCH="${ISLAND_APPIMAGE_ARCH:-x86_64}"
case "${ARCH}" in x86_64 | aarch64) ;; *) echo "unsupported ISLAND_APPIMAGE_ARCH=${ARCH}" >&2; exit 2 ;; esac
BUILD_DIR="${BUILD_DIR:-${ROOT}/build/appimage}"
DIST_DIR="${DIST_DIR:-${ROOT}/dist}"
TOOLS="${ISLAND_APPIMAGE_TOOLS:-${BUILD_DIR}/tools}"
APPDIR="${BUILD_DIR}/AppDir"

log() { printf '\033[1m==> %s\033[0m\n' "$*"; }
die() { echo "error: $*" >&2; exit 1; }
pick() { local name="$1_${ARCH}"; printf '%s' "${!name}"; }

VERSION="$(sed -nE 's/^project\(hx-island VERSION ([0-9]+\.[0-9]+\.[0-9]+[^ )]*).*/\1/p' "${ROOT}/CMakeLists.txt")"
[[ -n "${VERSION}" ]] || die "could not read project(VERSION) from CMakeLists.txt"
if [[ -n "${ISLAND_EXPECT_VERSION:-}" && "${ISLAND_EXPECT_VERSION}" != "${VERSION}" ]]; then
    die "version mismatch: expected ${ISLAND_EXPECT_VERSION}, CMakeLists.txt says ${VERSION}"
fi
OUTPUT_NAME="HX-Island-${VERSION}-${ARCH}.AppImage"

# fetch <url> <sha256> <dest>: download once into the tools cache, always verify
fetch() {
    local url="$1" sum="$2" dest="$3"
    if [[ ! -f "${dest}" ]] || ! echo "${sum}  ${dest}" | sha256sum -c --status; then
        log "download ${url}"
        curl --fail --silent --show-error --location --retry 3 --output "${dest}.tmp" "${url}"
        mv "${dest}.tmp" "${dest}"
    fi
    echo "${sum}  ${dest}" | sha256sum -c --quiet || die "sha256 mismatch for ${url}"
}

find_qmake() {
    if [[ -n "${QMAKE:-}" ]]; then printf '%s' "${QMAKE}"; return; fi
    if [[ -n "${QT_ROOT_DIR:-}" && -x "${QT_ROOT_DIR}/bin/qmake" ]]; then printf '%s' "${QT_ROOT_DIR}/bin/qmake"; return; fi
    command -v qmake6 || command -v qmake || die "no qmake found; set QMAKE or QT_ROOT_DIR"
}

# Wayland needs xdg-shell and friends, which linuxdeploy-plugin-qt does not deploy (as in HX-Hako). The layer-shell
# plugin is copied too: hx-island does not need it (LayerShellQt::Window::get() creates the integration from the
# library), but QT_WAYLAND_SHELL_INTEGRATION=layer-shell then finds the bundled one instead of a mismatched system one
deploy_wayland_integrations() {
    local plugdir="$1" qtlibs="$2" lsq_plugin="$3" dir lib
    compgen -G "${APPDIR}/usr/plugins/platforms/libqwayland*.so" >/dev/null || die "no wayland platform plugin was deployed"
    # iconengines: the SVG icon engine, without which QIcon::fromTheme draws nothing for SVG themes (Breeze): tray
    # items that name a theme icon came out blank
    for dir in wayland-shell-integration wayland-graphics-integration-client wayland-decoration-client iconengines; do
        [[ -d "${plugdir}/${dir}" ]] || continue
        mkdir -p "${APPDIR}/usr/plugins/${dir}"
        cp -L "${plugdir}/${dir}"/*.so "${APPDIR}/usr/plugins/${dir}/"
    done
    if [[ -n "${lsq_plugin}" ]]; then
        mkdir -p "${APPDIR}/usr/plugins/wayland-shell-integration"
        cp -L "${lsq_plugin}" "${APPDIR}/usr/plugins/wayland-shell-integration/"
    fi
    for dir in wayland-shell-integration wayland-graphics-integration-client wayland-decoration-client iconengines; do
        [[ -d "${APPDIR}/usr/plugins/${dir}" ]] || continue
        patchelf --set-rpath '$ORIGIN/../../lib' "${APPDIR}/usr/plugins/${dir}"/*.so
    done
    for lib in libQt6WaylandEglClientHwIntegration.so.6 libQt6WlShellIntegration.so.6; do
        [[ -e "${qtlibs}/${lib}" && ! -e "${APPDIR}/usr/lib/${lib}" ]] || continue
        cp -L "${qtlibs}/${lib}" "${APPDIR}/usr/lib/"
        patchelf --set-rpath '$ORIGIN' "${APPDIR}/usr/lib/${lib}"
    done
}

# No X11 in the AppImage (the owner: 禁止用 X11): linuxdeploy-plugin-qt always deploys the xcb platform plugin with
# QtGui, so it and everything only it needs are removed again. Wayland and offscreen stay
strip_x11() {
    local f
    rm -f "${APPDIR}"/usr/plugins/platforms/libqxcb*.so
    rm -rf "${APPDIR}/usr/plugins/xcbglintegrations"
    # linuxdeploy copies each library's copyright into usr/share/doc/<package>
    rm -rf "${APPDIR}"/usr/share/doc/libxcb* "${APPDIR}"/usr/share/doc/libx11* "${APPDIR}"/usr/share/doc/libxkbcommon-x11*
    for f in "${APPDIR}"/usr/lib/libQt6XcbQpa.so* "${APPDIR}"/usr/lib/libxcb*.so* "${APPDIR}"/usr/lib/libX*.so* \
        "${APPDIR}"/usr/lib/libxkbcommon-x11.so* "${APPDIR}"/usr/lib/libSM.so* "${APPDIR}"/usr/lib/libICE.so*; do
        [[ -e "${f}" ]] && { echo "drop ${f#"${APPDIR}"/}"; rm -f "${f}"; }
    done
    return 0
}

# The settings window's input method: Qt's wayland plugin speaks text-input-v3 itself (hx-island asks for
# QT_IM_MODULES="wayland;fcitx", src/ui/im_env.h); the fcitx5 plugin, built against the bundled Qt without X11, is
# the fallback when the compositor offers no text-input. Optional: without it the wayland path still works
deploy_fcitx() {
    local prefix="$1" qtlibs="$2" plugin lib
    plugin="$(find "${prefix}" -name libfcitx5platforminputcontextplugin.so -print -quit 2>/dev/null || true)"
    if [[ -z "${plugin}" ]]; then
        echo "warning: no fcitx5 plugin in ${prefix}: the AppImage relies on Wayland text-input only" >&2
        return 0
    fi
    mkdir -p "${APPDIR}/usr/plugins/platforminputcontexts"
    cp -L "${plugin}" "${APPDIR}/usr/plugins/platforminputcontexts/"
    patchelf --set-rpath '$ORIGIN/../../lib' "${APPDIR}/usr/plugins/platforminputcontexts/libfcitx5platforminputcontextplugin.so"
    # it links QtWidgets (its candidate window), which the island itself does not
    for lib in libQt6Widgets.so.6; do
        [[ -e "${APPDIR}/usr/lib/${lib}" ]] && continue
        cp -L "${qtlibs}/${lib}" "${APPDIR}/usr/lib/"
        patchelf --set-rpath '$ORIGIN' "${APPDIR}/usr/lib/${lib}"
    done
}

# The AppDir must be self-contained for Qt and LayerShellQt: every ELF resolves libQt6*/libLayerShellQt* inside it
# (rpath, no LD_LIBRARY_PATH), and the plugins hx-island needs on Plasma Wayland are where qt.conf points
verify_appdir() {
    local f missing=0 out bad
    log "check AppDir"
    for f in usr/bin/hx-island usr/bin/qt.conf usr/lib/libLayerShellQtInterface.so.6 usr/lib/libQt6Quick.so.6 \
        usr/lib/libQt6DBus.so.6 usr/lib/libQt6WaylandClient.so.6 \
        usr/plugins/wayland-shell-integration/libxdg-shell.so \
        usr/plugins/wayland-shell-integration/liblayer-shell.so \
        usr/plugins/platforms/libqoffscreen.so usr/plugins/iconengines/libqsvgicon.so usr/qml/QtQuick/Controls/Basic \
        usr/share/systemd/user/hx-island.service usr/share/icons/hicolor/256x256/apps/hx-island.png; do
        if [[ ! -e "${APPDIR}/${f}" ]]; then echo "missing: ${f}" >&2; missing=1; fi
    done
    compgen -G "${APPDIR}/usr/plugins/platforms/libqwayland*.so" >/dev/null \
        || { echo "missing: usr/plugins/platforms/libqwayland*.so" >&2; missing=1; }
    bad="$(find "${APPDIR}/usr/lib" "${APPDIR}/usr/plugins" \( -name 'libqxcb*' -o -name 'libQt6XcbQpa*' -o -name 'libxcb*' \
        -o -name 'libX11*' -o -path '*xcbglintegrations*' \) -print)"
    [[ -z "${bad}" ]] || { echo "X11 left in the AppDir:" >&2; echo "${bad}" >&2; missing=1; }
    if [[ -e "${APPDIR}/usr/plugins/platforminputcontexts/libfcitx5platforminputcontextplugin.so" ]]; then
        echo "input method: wayland text-input, fcitx5 plugin as fallback"
    elif [[ "${ISLAND_NO_FCITX:-0}" == 1 ]]; then
        echo "input method: wayland text-input only (ISLAND_NO_FCITX=1)"
    else
        echo "missing: usr/plugins/platforminputcontexts/libfcitx5platforminputcontextplugin.so" >&2; missing=1
    fi
    bad="$(grep -cE '^(Plugins|Qml2Imports|QmlImports)' "${APPDIR}/usr/bin/qt.conf" || true)"
    [[ "${bad}" -ge 2 ]] || { echo "qt.conf does not name Plugins and QML imports:" >&2; cat "${APPDIR}/usr/bin/qt.conf" >&2; missing=1; }
    while IFS= read -r -d '' f; do
        file -b "${f}" | grep -q '^ELF' || continue
        out="$(env -u LD_LIBRARY_PATH ldd "${f}" 2>&1 || true)"
        if grep -q 'not found' <<<"${out}"; then
            echo "unresolved in ${f#"${APPDIR}"/}:" >&2; grep 'not found' <<<"${out}" >&2; missing=1
        fi
        bad="$(grep -E 'lib(Qt6|LayerShellQt|icu)[^ ]* => ' <<<"${out}" | grep -v -F "${APPDIR}/" || true)"
        if [[ -n "${bad}" ]]; then echo "resolves outside the AppDir in ${f#"${APPDIR}"/}:" >&2; echo "${bad}" >&2; missing=1; fi
    done < <(find "${APPDIR}/usr" -type f \( -name '*.so*' -o -path '*/usr/bin/*' \) -print0)
    [[ "${missing}" -eq 0 ]] || die "AppDir check failed"
    echo "AppDir ok: $(find "${APPDIR}/usr/lib" -name '*.so*' | wc -l) libs, $(find "${APPDIR}/usr/plugins" -name '*.so' | wc -l) plugins, $(du -sh "${APPDIR}" | cut -f1)"
}

main() {
    mkdir -p "${BUILD_DIR}" "${DIST_DIR}" "${TOOLS}"
    rm -rf "${APPDIR}"

    log "linuxdeploy ${LINUXDEPLOY_VERSION}, plugin-qt ${LINUXDEPLOY_QT_VERSION}, appimagetool ${APPIMAGETOOL_VERSION}"
    local ld="${TOOLS}/linuxdeploy-${ARCH}.AppImage" ldqt="${TOOLS}/linuxdeploy-plugin-qt-${ARCH}.AppImage"
    local ait="${TOOLS}/appimagetool-${ARCH}.AppImage"
    fetch "https://github.com/linuxdeploy/linuxdeploy/releases/download/${LINUXDEPLOY_VERSION}/linuxdeploy-${ARCH}.AppImage" \
        "$(pick LINUXDEPLOY_SHA256)" "${ld}"
    fetch "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/${LINUXDEPLOY_QT_VERSION}/linuxdeploy-plugin-qt-${ARCH}.AppImage" \
        "$(pick LINUXDEPLOY_QT_SHA256)" "${ldqt}"
    fetch "https://github.com/AppImage/appimagetool/releases/download/${APPIMAGETOOL_VERSION}/appimagetool-${ARCH}.AppImage" \
        "$(pick APPIMAGETOOL_SHA256)" "${ait}"
    chmod +x "${ld}" "${ldqt}" "${ait}"

    local qmake qt_prefix qt_libs plugdir lsq_prefix="" lsq_plugin="" prefix_path
    qmake="$(find_qmake)"
    qt_prefix="$("${qmake}" -query QT_INSTALL_PREFIX)"
    qt_libs="$("${qmake}" -query QT_INSTALL_LIBS)"
    plugdir="$("${qmake}" -query QT_INSTALL_PLUGINS)"
    prefix_path="${qt_prefix}"
    if [[ "${ISLAND_SYSTEM_LAYERSHELLQT:-0}" != 1 ]]; then
        lsq_prefix="${LAYERSHELLQT_PREFIX:-${BUILD_DIR}/layershellqt}"
        if [[ ! -f "${lsq_prefix}/lib/libLayerShellQtInterface.so.6" ]]; then
            QMAKE="${qmake}" "${HERE}/build-layershellqt.sh" "${lsq_prefix}"
        fi
        # ours first, and its headers as -I: a system LayerShellQt may sit in the Qt prefix (Debian: in Qt's include dir)
        prefix_path="${lsq_prefix};${qt_prefix}"
        lsq_plugin="$(find "${lsq_prefix}" -name liblayer-shell.so -path '*wayland-shell-integration*' -print -quit)"
    else
        lsq_plugin="$(find "${plugdir}" /usr/lib -name liblayer-shell.so -path '*wayland-shell-integration*' -print -quit 2>/dev/null || true)"
    fi

    log "hx-island ${VERSION} (Release) against Qt $("${qmake}" -query QT_VERSION)"
    pkg-config --exists libpipewire-0.3 || die "libpipewire-0.3 development files missing: the song bars would be hidden"
    cmake -S "${ROOT}" -B "${BUILD_DIR}/qt" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
        -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_PREFIX_PATH="${prefix_path}" \
        ${lsq_prefix:+-DLayerShellQt_DIR="${lsq_prefix}/lib/cmake/LayerShellQt"} \
        ${lsq_prefix:+-DCMAKE_CXX_FLAGS="-I${lsq_prefix}/include ${CXXFLAGS:-}"} \
        ${HXUI_GIT:+-DHXUI_GIT="${HXUI_GIT}"} \
        ${FETCHCONTENT_SOURCE_DIR_HXUIQT:+-DFETCHCONTENT_SOURCE_DIR_HXUIQT="${FETCHCONTENT_SOURCE_DIR_HXUIQT}"}
    # an island without layer-shell is a plain window, which is not worth shipping
    grep -q 'HAS_LAYERSHELL' "${BUILD_DIR}/qt/build.ninja" || die "LayerShellQt was not found by CMake"
    if [[ -n "${lsq_prefix}" ]]; then
        local lsq_dir
        lsq_dir="$(sed -n 's/^LayerShellQt_DIR:[A-Z]*=//p' "${BUILD_DIR}/qt/CMakeCache.txt")"
        [[ "${lsq_dir}" == "${lsq_prefix}"/* ]] || die "CMake picked LayerShellQt from ${lsq_dir}, not ${lsq_prefix}"
    fi
    # CMake passes the LayerShellQt release as HX_LAYERSHELL_VERSION (606 = 6.6, the first with setScreen)
    local lsq_ver
    lsq_ver="$(grep -m1 -oE 'HX_LAYERSHELL_VERSION=[0-9]+' "${BUILD_DIR}/qt/build.ninja" | cut -d= -f2)"
    [[ -n "${lsq_ver}" ]] || die "CMake did not pass HX_LAYERSHELL_VERSION"
    if [[ "${lsq_ver}" -lt 606 ]]; then
        [[ -z "${lsq_prefix}" ]] || die "the LayerShellQt in ${lsq_prefix} is older than 6.6 (${lsq_ver})"
        echo "warning: system LayerShellQt ${lsq_ver}: no per-screen placement below 606" >&2
    fi
    cmake --build "${BUILD_DIR}/qt"
    DESTDIR="${APPDIR}" cmake --install "${BUILD_DIR}/qt"

    log "linuxdeploy (Qt plugins, QML from qml/ and HX-UI-Qt)"
    local platforms="" hxui_src hxui_qml
    # Qt 6.10 merged wayland-egl and wayland-generic into libqwayland.so
    for p in libqwayland.so libqwayland-egl.so libqwayland-generic.so libqoffscreen.so; do
        [[ -f "${plugdir}/platforms/${p}" ]] && platforms="${platforms:+${platforms};}${p}"
    done
    hxui_src="${FETCHCONTENT_SOURCE_DIR_HXUIQT:-${BUILD_DIR}/qt/_deps/hxuiqt-src}"
    hxui_qml="${hxui_src}/src/qml"
    (
        cd "${BUILD_DIR}"
        export APPIMAGE_EXTRACT_AND_RUN=1 # CI runners have no FUSE
        export ARCH VERSION QMAKE="${qmake}"
        # HX-UI-Qt is linked statically; scan its QML too so the Qt modules it imports get deployed
        export QML_SOURCES_PATHS="${ROOT}/qml:${hxui_qml}"
        export EXTRA_PLATFORM_PLUGINS="${platforms}"
        export LD_LIBRARY_PATH="${qt_libs}${lsq_prefix:+:${lsq_prefix}/lib}${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"
        export PATH="${TOOLS}:${PATH}"
        ln -sf "${ldqt}" "${TOOLS}/linuxdeploy-plugin-qt"
        "${ld}" --appdir "${APPDIR}" \
            --executable "${APPDIR}/usr/bin/hx-island" \
            --desktop-file "${HERE}/hx-island.desktop" \
            --icon-file "${ROOT}/assets/hx-island.png" \
            --custom-apprun "${HERE}/AppRun" \
            --exclude-library 'libpipewire-0.3.so*' \
            --plugin qt
    )
    deploy_wayland_integrations "${plugdir}" "${qt_libs}" "${lsq_plugin}"
    strip_x11
    if [[ "${ISLAND_NO_FCITX:-0}" != 1 ]]; then
        local fcitx_prefix="${FCITX5_QT_PREFIX:-${BUILD_DIR}/fcitx5-qt}"
        if [[ -z "$(find "${fcitx_prefix}" -name libfcitx5platforminputcontextplugin.so -print -quit 2>/dev/null)" ]]; then
            QMAKE="${qmake}" ECM_PREFIX="${lsq_prefix}" "${HERE}/build-fcitx5-qt.sh" "${fcitx_prefix}"
        fi
        deploy_fcitx "${fcitx_prefix}" "${qt_libs}"
    fi
    rm -f "${APPDIR}/hx-island.png" "${APPDIR}/.DirIcon"
    cp "${ROOT}/assets/hx-island.png" "${APPDIR}/hx-island.png"
    ln -s hx-island.png "${APPDIR}/.DirIcon"
    echo "hx-island ${VERSION} $(git -C "${ROOT}" describe --always --dirty 2>/dev/null || echo unknown)" \
        > "${APPDIR}/usr/share/hx-island-bundle.txt"
    verify_appdir

    if [[ "${ISLAND_APPDIR_ONLY:-0}" == 1 ]]; then
        log "done (AppDir only): ${APPDIR}"
        return
    fi
    log "appimagetool -> ${OUTPUT_NAME}"
    APPIMAGE_EXTRACT_AND_RUN=1 ARCH="${ARCH}" "${ait}" --no-appstream "${APPDIR}" "${BUILD_DIR}/${OUTPUT_NAME}"
    mv -f "${BUILD_DIR}/${OUTPUT_NAME}" "${DIST_DIR}/${OUTPUT_NAME}"
    # the release ships HX-UI-Qt's install script next to the AppImage; packaging/install-appimage.sh runs it
    install -m 0755 "${hxui_src}/packaging/hx-appimage-install.sh" "${DIST_DIR}/hx-appimage-install.sh"
    (cd "${DIST_DIR}" && sha256sum "${OUTPUT_NAME}" hx-appimage-install.sh > SHA256SUMS)
    log "done: ${DIST_DIR}/${OUTPUT_NAME}"
    cat "${DIST_DIR}/SHA256SUMS"
}

main "$@"
