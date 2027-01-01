// Command line of hx-island
#pragma once

#include <QString>
#include <QStringList>

namespace island {

struct AppOptions {
    QString fixtures;      // --fixtures DIR: cards from DIR/cards.json instead of islandcore
    QString scene;         // --scene NAME: fixture scene to show (default: the first one)
    QString shotDir;       // --screenshot-dir DIR
    bool shootAll = false; // --screenshot-all: render every state in both themes, then quit
    QString theme;         // --theme dark|light|system (default: config)
    int reportMemorySec = -1; // --report-memory [SEC]: print VmRSS after SEC s idle, then quit
    bool noLayerShell = false; // --no-layer-shell: plain windows even on Wayland
    // --settings [SECTION]: open the settings window (general | pages | weather | aiquota | providers | about); a
    // running island is asked to open it (D-Bus) and this process quits
    bool settings = false;
    QString settingsSection;
    // --settings-shots DIR: render every settings section from fixtures/settings-config.json (copied, never the
    // user's config) to DIR/settings-<section>[@2x].png and quit (QT_QPA_PLATFORM=offscreen, QT_SCALE_FACTOR=2 for 2x)
    QString settingsShots;
    bool shooting() const { return shootAll && !shotDir.isEmpty(); }
};

// Parses argv (QGuiApplication must exist). Prints help and exits on --help
AppOptions parseOptions(const QStringList &args);

} // namespace island
