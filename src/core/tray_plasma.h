// Plasma tray takeover: Plasma desktop scripts (org.kde.PlasmaShell.evaluateScript) that read, hide and restore the
// items of every system tray applet, so the island's drawer owns them. Plasma's tray config names an SNI by its Id;
// hiding = adding the Ids to the tray's General/hiddenItems (they move into Plasma's overflow popup), dropping them
// from shownItems and turning showAllItems off. The previous values are backed up as JSON and written back as they
// were. `hx-island tray --hide-in-plasma | --restore-plasma` (src/ui/tray_cli.cpp) runs these. See docs/tray.md
#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

namespace island::plasma {

// prints a JSON array: [{ containment, hiddenItems, shownItems, showAllItems }] for every system tray
QString backupScript();
// hides ids in every tray (keeps what was hidden before, never hides an id in keep)
QString hideScript(const QStringList &ids, const QStringList &keep = {});
// writes a backupScript() result back; empty when backupJson is not such an array or names no tray, so a
// non-empty result also tells a usable backup
QString restoreScript(const QByteArray &backupJson);

// ~/.config/hx-island/plasma-tray-backup.json
QString backupPath();

} // namespace island::plasma
