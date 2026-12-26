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
    bool shooting() const { return shootAll && !shotDir.isEmpty(); }
};

// Parses argv (QGuiApplication must exist). Prints help and exits on --help
AppOptions parseOptions(const QStringList &args);

} // namespace island
