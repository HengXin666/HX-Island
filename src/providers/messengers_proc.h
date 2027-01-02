// Messenger instances (WeChat, LinuxQQ) from the process table: which processes are an app's main process, which
// main process a helper (a tray item's owner, a notification's sender) belongs to, and the instance identity.
// Pure (the table is a value), so the tests feed their own; readProcTable() reads /proc (comm, stat, exe, cmdline
// only: nothing of the apps' own data, never WeChat contacts or chat bodies).
// Identity (岛仔 src/messenger Target{pid, started}): an instance is its main process's pid AND start time, so a
// reused pid is a new instance and activating a gone one never lands on another (no rebind). Instances of one app
// are numbered 1.. in start order.
#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

namespace island::msg {

enum class App { None, WeChat, Qq };

QString appKey(App app);     // "wechat" | "qq" | ""
App appFromKey(const QString &key);

struct Proc {
    qint64 pid = 0;
    qint64 ppid = 0;
    quint64 start = 0;    // /proc/<pid>/stat starttime (clock ticks since boot)
    QString comm;         // /proc/<pid>/comm
    QString exe;          // /proc/<pid>/exe target, may be empty (not readable)
    QStringList args;     // /proc/<pid>/cmdline
};
using ProcTable = QHash<qint64, Proc>;

// The app this process is a program of (helpers included), by its comm and exe name:
//   WeChat 4.x native: /opt/wechat/wechat, comm "wechat" (WeChatAppEx, crashpad_handler are not it)
//   LinuxQQ (Electron): /opt/QQ/qq, comm "qq"; its --type= children are helpers
App programOf(const Proc &p);
// A main process: the program itself, not an Electron --type= helper, and its parent is not the same app
bool isMain(const Proc &p, const ProcTable &table);
// The main process pid is, or the nearest ancestor that is one (a tray item owned by a helper); 0 when none
qint64 mainOf(qint64 pid, const ProcTable &table);
// Every main process of either app
QList<Proc> mains(const ProcTable &table);

// An instance id: "<app>-<pid>-<start>"
QString instanceId(App app, qint64 pid, quint64 start);

// A tray item's Id/Title or a notification's app_name/desktop-entry naming one of the apps
App appFromText(const QString &text);

ProcTable readProcTable(const QString &procDir = QStringLiteral("/proc"));
quint64 readStartTime(qint64 pid, const QString &procDir = QStringLiteral("/proc"));

} // namespace island::msg
