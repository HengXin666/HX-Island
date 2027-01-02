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

// the entry that names this program: file, Exec program, StartupWMClass or Name equal to one of the keys (case
// insensitive), keys tried in order; then, for prefix (an AppImage mount's name cut to 6 characters, "HX-Isl"),
// the one entry whose file or Name starts with it; {} when none does
AppInfo appFromEntries(const QList<DesktopEntry> &entries, const QStringList &keys, const QString &prefix = {});
// an AppImage's name without version and architecture: "/home/hx/Apps/HX-Pxy-0.3.18-x86_64.AppImage" -> "HX-Pxy",
// "QQ_3.2.23_260108_x86_64_01.AppImage" -> "QQ"
QString appImageName(const QString &path);
// the name an AppImage mount carries: "/tmp/.mount_HX-PxyAhJaPD/usr/bin/x" -> "HX-Pxy" (the runtime keeps the first
// 6 characters of the file name and adds 6 random ones); empty for a path not under such a mount
QString appImageMountName(const QString &exePath);
// keys from the process: its AppImage (APPIMAGE in its environment, else its /tmp/.mount_ path), exe basename,
// comm, the item's Id; then the lookup over the installed entries (read once). program is the AppImage's name for
// an AppImage, else the exe's, set whenever the process could be read
AppInfo appForProcess(qint64 pid, const QString &itemId);
// the desktop entry itself (its file id names the app: "org.telegram.desktop"), by the same keys and rules as
// appFromEntries / appForProcess; an empty file when none
DesktopEntry entryFromEntries(const QList<DesktopEntry> &entries, const QStringList &keys, const QString &prefix = {});
DesktopEntry entryForProcess(qint64 pid, const QString &itemId);
DesktopEntry entryForKeys(const QStringList &keys); // over the installed entries
// one .desktop file's [Desktop Entry], Name in `locale` ("zh_CN") when it has one
DesktopEntry parseDesktopEntry(const QString &file, const QByteArray &text, const QString &locale);

} // namespace island
