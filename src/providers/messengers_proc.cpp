// Messenger processes (messengers_proc.h)
#include "messengers_proc.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <algorithm>

namespace island::msg {

QString appKey(App app) {
    switch (app) {
    case App::WeChat: return QStringLiteral("wechat");
    case App::Qq: return QStringLiteral("qq");
    case App::None: break;
    }
    return {};
}

App appFromKey(const QString &key) {
    if (key == QLatin1String("wechat"))
        return App::WeChat;
    if (key == QLatin1String("qq"))
        return App::Qq;
    return App::None;
}

namespace {
QString baseName(const QString &path) {
    QString name = path.section(QLatin1Char('/'), -1);
    if (name.endsWith(QLatin1String(" (deleted)"))) // updated in place while running
        name.chop(10);
    return name;
}
} // namespace

App programOf(const Proc &p) {
    const QString comm = p.comm.toLower();
    const QString exe = baseName(p.exe).toLower();
    // exe decides when it is readable (a process may rename its comm); comm when it is not
    const QString name = exe.isEmpty() ? comm : exe;
    if (name == QLatin1String("wechat") || name == QLatin1String("weixin"))
        return App::WeChat;
    if (name == QLatin1String("qq") || name == QLatin1String("linuxqq"))
        return App::Qq;
    return App::None;
}

bool isMain(const Proc &p, const ProcTable &table) {
    const App app = programOf(p);
    if (app == App::None)
        return false;
    for (const QString &a : p.args)
        if (a.startsWith(QLatin1String("--type="))) // an Electron / Chromium helper (renderer, gpu, zygote)
            return false;
    const auto parent = table.constFind(p.ppid);
    return parent == table.constEnd() || programOf(*parent) != app;
}

qint64 mainOf(qint64 pid, const ProcTable &table) {
    for (int depth = 0; depth < 32 && pid > 1; ++depth) {
        const auto it = table.constFind(pid);
        if (it == table.constEnd())
            return 0;
        if (isMain(*it, table))
            return pid;
        pid = it->ppid;
    }
    return 0;
}

QList<Proc> mains(const ProcTable &table) {
    QList<Proc> out;
    for (const Proc &p : table)
        if (isMain(p, table))
            out.append(p);
    std::sort(out.begin(), out.end(), [](const Proc &a, const Proc &b) {
        return a.start != b.start ? a.start < b.start : a.pid < b.pid;
    });
    return out;
}

QString instanceId(App app, qint64 pid, quint64 start) {
    return QStringLiteral("%1-%2-%3").arg(appKey(app)).arg(pid).arg(start);
}

App appFromText(const QString &text) {
    const QString t = text.trimmed().toLower();
    if (t.isEmpty())
        return App::None;
    if (t.contains(QLatin1String("wechat")) || t.contains(QLatin1String("weixin")) || t.contains(QStringLiteral("微信")))
        return t.contains(QLatin1String("wechatappex")) ? App::None : App::WeChat;
    // "QQ", "qq", "linuxqq", "com.qq.QQ"; not QQ音乐 / QQ Music / qqmusic
    if (t.contains(QLatin1String("music")) || t.contains(QStringLiteral("音乐")))
        return App::None;
    if (t == QLatin1String("qq") || t == QLatin1String("linuxqq") || t.startsWith(QLatin1String("qq_"))
        || t.endsWith(QLatin1String(".qq")) || t == QLatin1String("com.qq.qq") || t == QLatin1String("qq.desktop"))
        return App::Qq;
    return App::None;
}

namespace {
bool parseStat(const QByteArray &stat, Proc &p) {
    const int open = stat.indexOf('(');
    const int close = stat.lastIndexOf(')');
    if (open < 0 || close < open)
        return false;
    p.comm = QString::fromUtf8(stat.mid(open + 1, close - open - 1));
    const QList<QByteArray> f = stat.mid(close + 2).split(' ');
    // after "pid (comm) ": state ppid pgrp session tty_nr tpgid flags minflt cminflt majflt cmajflt utime stime cutime
    // cstime priority nice num_threads itrealvalue starttime
    if (f.size() < 20)
        return false;
    p.ppid = f.at(1).toLongLong();
    p.start = f.at(19).toULongLong();
    return true;
}
} // namespace

quint64 readStartTime(qint64 pid, const QString &procDir) {
    QFile f(QStringLiteral("%1/%2/stat").arg(procDir).arg(pid));
    if (!f.open(QIODevice::ReadOnly))
        return 0;
    Proc p;
    return parseStat(f.readAll(), p) ? p.start : 0;
}

ProcTable readProcTable(const QString &procDir) {
    ProcTable table;
    const QStringList entries = QDir(procDir).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &e : entries) {
        bool ok = false;
        const qint64 pid = e.toLongLong(&ok);
        if (!ok)
            continue;
        QFile f(QStringLiteral("%1/%2/stat").arg(procDir, e));
        if (!f.open(QIODevice::ReadOnly))
            continue;
        Proc p;
        p.pid = pid;
        if (!parseStat(f.readAll(), p))
            continue;
        // exe and cmdline only for the processes whose comm could be one of the apps
        const QString comm = p.comm.toLower();
        if (comm.contains(QLatin1String("wechat")) || comm.contains(QLatin1String("weixin")) || comm.contains(QLatin1String("qq"))) {
            p.exe = QFileInfo(QStringLiteral("%1/%2/exe").arg(procDir, e)).symLinkTarget();
            QFile cmd(QStringLiteral("%1/%2/cmdline").arg(procDir, e));
            if (cmd.open(QIODevice::ReadOnly))
                for (const QByteArray &a : cmd.read(64 * 1024).split('\0'))
                    if (!a.isEmpty())
                        p.args.append(QString::fromUtf8(a));
        }
        table.insert(pid, p);
    }
    return table;
}

} // namespace island::msg
