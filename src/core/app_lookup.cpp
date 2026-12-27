#include "app_lookup.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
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

AppInfo appFromEntries(const QList<DesktopEntry> &entries, const QStringList &keys) {
    for (const QString &key : keys) {
        if (key.isEmpty())
            continue;
        for (const DesktopEntry &e : entries) {
            const bool match = e.file.compare(key, Qt::CaseInsensitive) == 0 ||
                               e.file.endsWith(QLatin1Char('.') + key, Qt::CaseInsensitive) || // org.kde.<key>
                               e.exec.compare(key, Qt::CaseInsensitive) == 0 ||
                               e.wmClass.compare(key, Qt::CaseInsensitive) == 0;
            if (match && !e.name.isEmpty())
                return {e.name, e.icon};
        }
    }
    return {};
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

AppInfo appForProcess(qint64 pid, const QString &itemId) {
    QStringList keys;
    if (pid > 0) {
        const QString exe = QFileInfo(QFile::symLinkTarget(QStringLiteral("/proc/%1/exe").arg(pid))).fileName();
        QFile comm(QStringLiteral("/proc/%1/comm").arg(pid));
        keys << exe;
        if (comm.open(QIODevice::ReadOnly))
            keys << QString::fromUtf8(comm.readAll()).trimmed();
        // "magpie-linux-amd64" -> "magpie"
        if (exe.contains(QLatin1Char('-')))
            keys << exe.section(QLatin1Char('-'), 0, 0);
    }
    keys << itemId;
    AppInfo a = appFromEntries(installedEntries(), keys);
    a.program = keys.value(0);
    return a;
}

} // namespace island
