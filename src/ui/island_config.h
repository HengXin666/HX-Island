// Settings of the window side, read once at start from ~/.config/HXLoLi/hx-island.conf
#pragma once

#include <QString>
#include <QStringList>

namespace island {

struct IslandConfig {
    int panelThickness = 50; // [panel] thickness: the top panel the island sits under
    int gap = 6;             // [island] gap: logical px between the panel and the pill
    bool islandOverlay = false; // [island] layer=top|overlay; top stays under fullscreen windows
    // [island] exclusiveZone: -1 ignores the panel's strut, so the pill lands at thickness + gap on any compositor;
    // 0 lets the compositor push the surface below the panel itself, then only gap is added
    int exclusiveZone = -1;
    QString theme = QStringLiteral("dark"); // [theme] mode=dark|light|system
    QString accent = QStringLiteral("#ff88ff"); // [theme] accent: Theme.brandOverride, the HXLoLi pink
    QString renderLoop = QStringLiteral("basic"); // [render] loop=basic|threaded
    QString renderBackend = QStringLiteral("software"); // [render] backend=software|gl
    int releaseAfterMs = 1500; // [render] releaseAfterMs: drop scene graph caches this long after collapsing
    bool alwaysShowPill = true; // [island] alwaysShowPill: the idle black pill stays when nothing is live
    int hoverHoldMs = 300;      // [island] hoverHoldMs: hovering this long expands the island (0: click only)
    bool livelyBars = false;    // [island] livelyBars: a playing song's bars step every 300 ms (else still)
    bool trayEnabled = true;    // [tray] enabled: host StatusNotifierItems in the island's tray drawer
    QStringList trayPinned;     // [tray] pinned: item Ids (hx-island tray --list) shown in the idle pill, <= 3

    // top margin of the layer surface; the QML keeps `pad` px of shadow above the pill
    int topMargin(int pad) const { return (exclusiveZone < 0 ? panelThickness : 0) + gap - pad; }
    static IslandConfig load();
};

} // namespace island
