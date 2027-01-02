#include "app_lookup.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QRegularExpression>
#include <QStandardPaths>

namespace island {

DesktopEntry parseDesktopEntry(const QString &file, const QByteArray &text, const QString &locale) {
    DesktopEntry e;
    e.file = file;
    const QString lang = locale.section(QLatin1Char('_'), 0, 0);
    QString localName, langName;
    bool inEntry = false;
    for (const QByteArray &raw : text.split('\n')) {
        const QString line = QString::fromUtf8(raw).trimmed();
        if (line.startsWith(QLatin1Char('['))) {
            inEntry = line == QLatin1String("[Desktop Entry]");
            continue;
        }
        const qsizetype eq = line.indexOf(QLatin1Char('='));
        if (!inEntry || eq <= 0)
            continue;
        const QString key = line.left(eq).trimmed(), value = line.mid(eq + 1).trimmed();
        if (key == QLatin1String("Name"))
            e.name = value;
        else if (key == QLatin1String("Name[") + locale + QLatin1Char(']'))
            localName = value;
        else if (key == QLatin1String("Name[") + lang + QLatin1Char(']'))
            langName = value;
        else if (key == QLatin1String("Icon"))
            e.icon = value;
        else if (key == QLatin1String("StartupWMClass"))
            e.wmClass = value;
        else if (key == QLatin1String("Exec")) {
            QString prog = value.section(QLatin1Char(' '), 0, 0);
            if (prog == QLatin1String("env")) // Exec=env FOO=1 program ...
                for (const QString &part : value.split(QLatin1Char(' '), Qt::SkipEmptyParts).mid(1))
                    if (!part.contains(QLatin1Char('='))) {
                        prog = part;
                        break;
                    }
            prog.remove(QLatin1Char('"'));
            e.exec = QFileInfo(prog).fileName();
        }
    }
    if (!localName.isEmpty())
        e.name = localName;
    else if (!langName.isEmpty())
        e.name = langName;
    return e;
}

DesktopEntry entryFromEntries(const QList<DesktopEntry> &entries, const QStringList &keys, const QString &prefix) {
    for (const QString &key : keys) {
        if (key.isEmpty())
            continue;
        for (const DesktopEntry &e : entries) {
            const bool match = e.file.compare(key, Qt::CaseInsensitive) == 0 ||
                               e.file.endsWith(QLatin1Char('.') + key, Qt::CaseInsensitive) || // org.kde.<key>
                               e.exec.compare(key, Qt::CaseInsensitive) == 0 ||
                               e.wmClass.compare(key, Qt::CaseInsensitive) == 0 ||
                               e.name.compare(key, Qt::CaseInsensitive) == 0;
            if (match && !e.name.isEmpty())
                return e;
        }
    }
    if (prefix.size() >= 4) {
        const DesktopEntry *only = nullptr;
        for (const DesktopEntry &e : entries) {
            if (e.name.isEmpty() || !(e.file.startsWith(prefix, Qt::CaseInsensitive) || e.name.startsWith(prefix, Qt::CaseInsensitive)))
                continue;
            if (only)
                return {}; // two entries start so: neither is surely the one
            only = &e;
        }
        if (only)
            return *only;
    }
    return {};
}

AppInfo appFromEntries(const QList<DesktopEntry> &entries, const QStringList &keys, const QString &prefix) {
    const DesktopEntry e = entryFromEntries(entries, keys, prefix);
    if (e.file.isEmpty() && e.name.isEmpty())
        return {};
    return {e.name, e.icon, {}};
}

QString appImageName(const QString &path) {
    QString n = QFileInfo(path).fileName();
    if (n.endsWith(QLatin1String(".appimage"), Qt::CaseInsensitive))
        n.chop(9);
    // drop trailing "-x86_64", "_01", "-0.3.18", "_260108" parts, never the first part
    static const QRegularExpression tail(QStringLiteral("[-_ ](x86[-_]64|amd64|aarch64|arm64|i[36]86|linux|v?\\d[\\w.]*)$"),
                                         QRegularExpression::CaseInsensitiveOption);
    for (;;) {
        const QRegularExpressionMatch m = tail.match(n);
        if (!m.hasMatch() || m.capturedStart() == 0)
            break;
        n.truncate(m.capturedStart());
    }
    return n;
}

QString appImageMountName(const QString &exePath) {
    static const QRegularExpression mount(QStringLiteral("/\\.mount_([^/]+)/"));
    const QRegularExpressionMatch m = mount.match(exePath);
    if (!m.hasMatch())
        return {};
    const QString dir = m.captured(1);
    return dir.size() > 6 ? appImageName(dir.chopped(6)) : QString();
}

namespace {

const QList<DesktopEntry> &installedEntries() {
    static const QList<DesktopEntry> entries = [] {
        QList<DesktopEntry> out;
        const QString locale = QLocale::system().name();
        for (const QString &dir : QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation)) {
            for (const QFileInfo &f : QDir(dir).entryInfoList({QStringLiteral("*.desktop")}, QDir::Files)) {
                QFile file(f.filePath());
                if (file.size() < 64 * 1024 && file.open(QIODevice::ReadOnly))
                    out.append(parseDesktopEntry(f.completeBaseName(), file.readAll(), locale));
            }
        }
        return out;
    }();
    return entries;
}

} // namespace

namespace {
// the lookup keys of a process (its AppImage, exe, comm, the item's Id), its program name and AppImage prefix
QStringList processKeys(qint64 pid, const QString &itemId, QString &program, QString &prefix) {
    QStringList keys;
    if (pid > 0) {
        const QString exePath = QFile::symLinkTarget(QStringLiteral("/proc/%1/exe").arg(pid));
        const QString exe = QFileInfo(exePath).fileName();
        QString appImage;
        QFile env(QStringLiteral("/proc/%1/environ").arg(pid));
        if (env.open(QIODevice::ReadOnly))
            for (const QByteArray &kv : env.read(256 * 1024).split('\0'))
                if (kv.startsWith("APPIMAGE="))
                    appImage = QString::fromLocal8Bit(kv.mid(9));
        if (!appImage.isEmpty()) {
            keys << QFileInfo(appImage).fileName() << appImageName(appImage); // Exec=<the .AppImage>, or its name
            program = appImageName(appImage);
        }
        const QString mounted = appImageMountName(exePath);
        if (!mounted.isEmpty()) {
            keys << mounted;
            prefix = mounted;
            if (program.isEmpty() && mounted.size() < 6)
                program = mounted; // a whole name, not one cut at 6 characters
        }
        QFile comm(QStringLiteral("/proc/%1/comm").arg(pid));
        keys << exe;
        if (comm.open(QIODevice::ReadOnly))
            keys << QString::fromUtf8(comm.readAll()).trimmed();
        // "magpie-linux-amd64" -> "magpie"
        if (exe.contains(QLatin1Char('-')))
            keys << exe.section(QLatin1Char('-'), 0, 0);
        if (program.isEmpty())
            program = exe;
    }
    keys << itemId;
    return keys;
}
} // namespace

AppInfo appForProcess(qint64 pid, const QString &itemId) {
    QString program, prefix;
    const QStringList keys = processKeys(pid, itemId, program, prefix);
    AppInfo a = appFromEntries(installedEntries(), keys, prefix);
    a.program = program;
    return a;
}

DesktopEntry entryForProcess(qint64 pid, const QString &itemId) {
    QString program, prefix;
    const QStringList keys = processKeys(pid, itemId, program, prefix);
    return entryFromEntries(installedEntries(), keys, prefix);
}

DesktopEntry entryForKeys(const QStringList &keys) { return entryFromEntries(installedEntries(), keys); }

} // namespace island
