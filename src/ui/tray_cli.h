// `hx-island tray ...`: list the session's tray items, or hand Plasma's system tray items over to the island.
//   hx-island tray --list
//   hx-island tray --hide-in-plasma [--keep ID,ID] [--dry-run]   back up Plasma's tray config, then hide every item
//   hx-island tray --restore-plasma [--dry-run]                  write the backup back
// Talks to org.kde.plasmashell /PlasmaShell org.kde.PlasmaShell.evaluateScript (what `qdbus6 ... evaluateScript`
// calls) with the scripts of core/tray_plasma.h. See docs/tray.md
#pragma once

namespace island {

// argv[1] is "tray"; creates its own QCoreApplication
int runTrayCli(int argc, char *argv[]);

} // namespace island
