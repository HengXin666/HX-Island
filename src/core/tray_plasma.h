// Plasma tray takeover: Plasma desktop scripts (org.kde.PlasmaShell.evaluateScript) that read, hide and restore the
// items of every system tray applet, so the island's drawer owns them. Plasma's tray config names an SNI by its Id;
// hiding = adding the Ids to the tray's General/disabledStatusNotifiers (Plasma 6.4+ shows them nowhere, so its
// expand arrow goes once nothing else is hidden) and to hiddenItems (older Plasma, which has no disabled list, moves
// them into its overflow popup), dropping them from shownItems and turning showAllItems off. The previous values are
// backed up as JSON and written back as they were. `hx-island tray --hide-in-plasma | --restore-plasma` (src/ui/tray_cli.cpp) runs these. See docs/tray.md
#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

namespace island::plasma {

// prints a JSON array: [{ containment, hiddenItems, shownItems, showAllItems, disabledStatusNotifiers }] for every
// system tray
QString backupScript();
// a backup from before disabledStatusNotifiers was saved, completed with each tray's list from liveJson (a
// backupScript() result taken before hiding, so the list is still the user's own); backupJson as it was when it
// already has them
QByteArray withDisabled(const QByteArray &backupJson, const QByteArray &liveJson);
// hides ids in every tray (keeps what was hidden before, never hides an id in keep)
QString hideScript(const QStringList &ids, const QStringList &keep = {});
// writes a backupScript() result back (disabledStatusNotifiers only where the backup has it); empty when backupJson is not such an array or names no tray, so a
// non-empty result also tells a usable backup
QString restoreScript(const QByteArray &backupJson);

// ~/.config/hx-island/plasma-tray-backup.json
QString backupPath();

} // namespace island::plasma
