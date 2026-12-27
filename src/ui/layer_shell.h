// Places a window as a wlr-layer-shell surface (LayerShellQt) anchored to the top centre of one screen, or as a
// plain frameless always-on-top window when LayerShellQt is missing or the platform is not Wayland
#pragma once

#include <QSize>

class QScreen;
class QWindow;

namespace island {

struct LayerSpec {
    bool overlay = false;  // Overlay layer (above fullscreen windows) instead of Top
    int exclusiveZone = -1;
    int topMargin = 0;     // logical px from the screen's top edge (or from the panel with exclusiveZone 0)
    QSize size;
};

// true when windows will be layer-shell surfaces (built with LayerShellQt, on Wayland, not disabled)
bool layerShellAvailable();
void disableLayerShell();

// Call before the first show(): layer-shell properties are read when the surface is created
void placeWindow(QWindow *w, QScreen *screen, const LayerSpec &spec);
// Keyboard on demand (the expanded island takes Esc after a click) or none (collapsed: never steals typing)
void setKeyboardOnDemand(QWindow *w, bool on);
// Resize a mapped window; the top centre stays put
void resizeWindow(QWindow *w, QScreen *screen, const LayerSpec &spec);

} // namespace island
