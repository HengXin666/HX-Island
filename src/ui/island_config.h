// Settings of the window side, read once at start from ~/.config/HXLoLi/hx-island.conf
#pragma once

#include <QString>
#include <QtGlobal>
#include <QStringList>

namespace island {

struct IslandConfig {
    int panelThickness = 50; // [panel] thickness: the top panel strip the island lives in (or under)
    // [island] placement=panel|below. panel (default): the surface starts at the screen's top edge (margin 0,
    // exclusive zone -1, so it overlays the panel instead of being pushed under it) and the pill is centred in the
    // panel strip, growing downward only, as Apple's island around the camera. below: the old place, under the panel
    bool inPanel = true;
    int gap = 6;             // [island] gap (placement=below): logical px between the panel and the pill
    // [island] layer=overlay|top. overlay (default): above every normal and maximized window and the panel, so the
    // expanded island is never covered by the page; top stays under fullscreen windows
    bool islandOverlay = true;
    // [island] exclusiveZone (placement=below): -1 ignores the panel's strut, so the pill lands at thickness + gap on
    // any compositor; 0 lets the compositor push the surface below the panel itself, then only gap is added.
    // placement=panel always uses -1
    int exclusiveZone = -1;
    QString theme = QStringLiteral("dark"); // [theme] mode=dark|light|system
    QString accent = QStringLiteral("#ff88ff"); // [theme] accent: Theme.brandOverride, the HXLoLi pink
    QString renderLoop = QStringLiteral("basic"); // [render] loop=basic|threaded
    QString renderBackend = QStringLiteral("software"); // [render] backend=software|gl
    // [render] releaseAfterMs: drop scene graph caches and the compiled pages this long after collapsing. Long enough
    // that hovering again soon opens on warm caches instead of rebuilding them on the first frames (#133)
    int releaseAfterMs = 30000;
    bool frameLog = false; // [render] frameLog: same as HX_ISLAND_FRAMELOG=1 (one stderr line per presented frame)
    // [island] allScreens: live activities on every screen's island; default false: only on the active screen (the
    // focused window's output, from the KWin script; else the screen last hovered; else the primary)
    bool allScreens = false;
    // [island] alwaysShowPill: 岛仔's resident bar (常驻态) stays when nothing is live; 岛仔 draws it every frame
    // (daozai src/app.rs:5520), so it is on by default; false hides the idle island (极简)
    bool alwaysShowPill = true;
    int hoverHoldMs = 300;      // [island] hoverHoldMs: hovering this long expands the island (0: click only)
    bool trayEnabled = true;    // [tray] enabled: host StatusNotifierItems in the island's tray drawer
    QStringList trayPinned;     // [tray] pinned: item Ids (hx-island tray --list) shown in the idle pill, <= 3

    // px between the surface's top and the pill (IslandSurface.pad): centred in the panel strip, or a small margin
    int pillTop(int pillH) const { return inPanel ? qMax(0, (panelThickness - pillH) / 2) : 8; }
    // top margin of the layer surface: 0 in the panel strip, else so the pill lands gap px under the panel
    int topMargin(int pillH) const {
        return inPanel ? 0 : (exclusiveZone < 0 ? panelThickness : 0) + gap - pillTop(pillH);
    }
    int effectiveExclusiveZone() const { return inPanel ? -1 : exclusiveZone; }
    static IslandConfig load();
};

} // namespace island
