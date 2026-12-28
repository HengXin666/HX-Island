// Which application a process is, for the tray: its desktop entry's Name (in the system language) and Icon, found
// by the process's executable or command name, then the item's Id, against the XDG applications dirs. A tray item
// with no title of its own ("magpie", "BotArk_status_icon_1") then shows its app's name, and an item whose icon
// cannot be drawn falls back to the app's icon.
//   const AppInfo a = appForProcess(pid, item.id); // a.name "BotArk", a.icon "botark"
#pragma once

#include <QList>
#include <QString>

namespace island {

struct AppInfo {
    QString name;    // the desktop entry's Name, empty when no entry names the program
    QString icon;    // theme name or absolute path, may be empty
    QString program; // the executable's file name, e.g. "magpie-linux-amd64"
    bool operator==(const AppInfo &) const = default;
};

struct DesktopEntry {
    QString file; // basename without .desktop, e.g. "org.kde.discover.notifier"
    QString name;
    QString icon;
    QString exec;    // basename of Exec's program, e.g. "botark"
    QString wmClass; // StartupWMClass
};

// the entry that names this program: file, Exec program or StartupWMClass equal to one of the keys (case
// insensitive), keys tried in order; {} when none does
AppInfo appFromEntries(const QList<DesktopEntry> &entries, const QStringList &keys);
// keys from the process: exe basename, comm, the item's Id; then the lookup over the installed entries (read once);
// program is set whenever the process could be read
AppInfo appForProcess(qint64 pid, const QString &itemId);
// one .desktop file's [Desktop Entry], Name in `locale` ("zh_CN") when it has one
DesktopEntry parseDesktopEntry(const QString &file, const QByteArray &text, const QString &locale);

} // namespace island
