// Plasma tray takeover: Plasma desktop scripts (org.kde.PlasmaShell.evaluateScript) that read, hide and restore the
// items of every system tray applet, so the island's drawer owns them. Plasma's tray config names an SNI by its Id;
// hiding = adding the Ids to the tray's General/disabledStatusNotifiers (Plasma 6.4+ shows them nowhere, so its
// expand arrow goes once nothing else is hidden) and to hiddenItems (older Plasma, which has no disabled list, moves
// them into its overflow popup), dropping them from shownItems and turning showAllItems off. Every script writes
// only to the trays whose lists change and reloads only those, so running one twice changes nothing.
// What Plasma had before the island touched it, and the Ids the island hid, live in a state file
// (~/.config/hx-island/plasma-tray.before.json); restoring takes exactly those Ids out again and puts showAllItems
// back, leaving what the user changed meanwhile. `hx-island tray --hide-in-plasma | --restore-plasma |
// --plasma-status` (src/ui/tray_cli.cpp) and the running island (PlasmaTrayHider, every newly registered Id) use
// these. See docs/tray.md
#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QString>
#include <QStringList>

namespace island::plasma {

// prints a JSON array: [{ containment, hiddenItems, shownItems, showAllItems, disabledStatusNotifiers }] for every
// system tray
QString backupScript();
// hides ids in every tray (never one in keep); prints {"trays":N,"changed":M}, M = the trays it wrote to
QString hideScript(const QStringList &ids, const QStringList &keep = {});

struct State {
    QJsonArray trays;   // backupScript() entries from before the island hid anything
    QStringList hidden; // the Ids the island hid
    QStringList keep;   // Ids the user keeps in Plasma's tray (--keep)
    bool valid() const { return !trays.isEmpty(); }
};
// {"version":2,"trays":[...],"hidden":[...],"keep":[...]}; invalid (no trays) for anything else
State parseState(const QByteArray &json);
QByteArray stateJson(const State &state);
// the state from an old backup (plasma-tray-backup.json: a bare backupScript() array, maybe without disabled lists)
// and what Plasma has now (a backupScript() result): the backup is the before, completed with each tray's live
// disabled list where it had none; the Ids in the live lists but not in the backup's are what the island hid.
// Invalid when the backup names no tray
State migrate(const QByteArray &oldBackup, const QByteArray &liveJson);
// the trays as before for the Ids the state hid: each comes out of hiddenItems and disabledStatusNotifiers unless
// it was there before, goes back into shownItems if it was there, and showAllItems is set back; prints
// {"trays":N,"changed":M}. Empty when the state is invalid
QString restoreScript(const State &state);

// ~/.config/hx-island/plasma-tray.before.json
QString statePath();
// ~/.config/hx-island/plasma-tray-backup.json, what --hide-in-plasma wrote before the state file
QString oldBackupPath();
// the state on disk: the state file, else one migrated from the old backup with liveJson (empty: no migration)
State loadState(const QByteArray &liveJson = {}, bool *migrated = nullptr);
// writes the state file (0600), atomically
bool saveState(const State &state);

// a list from a script's JSON, union without repeats
QStringList unite(const QStringList &a, const QStringList &b);

} // namespace island::plasma
