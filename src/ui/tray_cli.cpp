#include "ui/tray_cli.h"

#include "core/tray_parse.h"
#include "core/tray_plasma.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

#include <cstdio>

namespace island {

namespace {

const QString kWatcher = QStringLiteral("org.kde.StatusNotifierWatcher");

QVariant getProperty(const QString &service, const QString &path, const QString &iface, const QString &name) {
    QDBusMessage m = QDBusMessage::createMethodCall(service, path, QStringLiteral("org.freedesktop.DBus.Properties"),
                                                    QStringLiteral("Get"));
    m << iface << name;
    const QDBusMessage r = QDBusConnection::sessionBus().call(m, QDBus::Block, 2000);
    return r.type() == QDBusMessage::ReplyMessage && !r.arguments().isEmpty()
               ? r.arguments().first().value<QDBusVariant>().variant()
               : QVariant();
}

// (Id, Title) of every registered item
QList<QPair<QString, QString>> currentItems() {
    QList<QPair<QString, QString>> out;
    const QStringList addrs =
        getProperty(kWatcher, QStringLiteral("/StatusNotifierWatcher"), kWatcher, QStringLiteral("RegisteredStatusNotifierItems"))
            .toStringList();
    for (const QString &a : addrs) {
        const auto [service, path] = tray::splitAddress(a);
        const QString iface = QStringLiteral("org.kde.StatusNotifierItem");
        const QString id = getProperty(service, path, iface, QStringLiteral("Id")).toString();
        if (!id.isEmpty())
            out.append({id, getProperty(service, path, iface, QStringLiteral("Title")).toString()});
    }
    return out;
}

bool evaluate(const QString &script, QString *output) {
    QDBusMessage m = QDBusMessage::createMethodCall(QStringLiteral("org.kde.plasmashell"), QStringLiteral("/PlasmaShell"),
                                                    QStringLiteral("org.kde.PlasmaShell"), QStringLiteral("evaluateScript"));
    m << script;
    const QDBusMessage r = QDBusConnection::sessionBus().call(m, QDBus::Block, 10000);
    if (r.type() != QDBusMessage::ReplyMessage) {
        std::fprintf(stderr, "plasmashell evaluateScript failed: %s\n", qPrintable(r.errorMessage()));
        return false;
    }
    *output = r.arguments().value(0).toString().trimmed();
    return true;
}

int hide(const QStringList &keep, bool dryRun) {
    QStringList ids;
    for (const auto &[id, title] : currentItems())
        ids << id;
    const QString path = plasma::backupPath();
    if (dryRun) {
        std::printf("// items: %s\n// backup to %s (kept if it exists)\n%s\n// then\n%s\n", qPrintable(ids.join(u',')),
                    qPrintable(path), qPrintable(plasma::backupScript()), qPrintable(plasma::hideScript(ids, keep)));
        return 0;
    }
    if (ids.isEmpty()) {
        std::fprintf(stderr, "no tray items registered (is Plasma's StatusNotifierWatcher running?)\n");
        return 1;
    }
    QString live;
    if (!evaluate(plasma::backupScript(), &live))
        return 1;
    if (plasma::restoreScript(live.toUtf8()).isEmpty()) {
        std::fprintf(stderr, "found no system tray in Plasma's panels; nothing hidden, no backup written\n");
        return 1;
    }
    QFile old(path);
    const QByteArray saved = old.open(QIODevice::ReadOnly) ? old.readAll() : QByteArray();
    old.close();
    // keep the oldest usable backup: it is the config from before the island. One from before disabled lists were
    // saved gets today's, which only the user has written so far
    const QByteArray next = plasma::restoreScript(saved).isEmpty() ? live.toUtf8() : plasma::withDisabled(saved, live.toUtf8());
    if (next != saved) {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QSaveFile f(path);
        if (!f.open(QIODevice::WriteOnly) || f.write(next) < 0 || !f.commit()) {
            std::fprintf(stderr, "cannot write %s\n", qPrintable(path));
            return 1;
        }
        QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    }
    QString out;
    if (!evaluate(plasma::hideScript(ids, keep), &out))
        return 1;
    if (out.toInt() < 1) {
        std::fprintf(stderr, "hid nothing: no system tray in Plasma's panels (script printed \"%s\")\n", qPrintable(out));
        return 1;
    }
    std::printf("hid %d items in %s system tray(s); backup: %s\n", int(ids.size()), qPrintable(out), qPrintable(path));
    return 0;
}

int restore(bool dryRun) {
    const QString path = plasma::backupPath();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        std::fprintf(stderr, "no backup at %s\n", qPrintable(path));
        return 1;
    }
    const QString script = plasma::restoreScript(f.readAll());
    f.close();
    if (script.isEmpty()) {
        std::fprintf(stderr, "%s is not a tray backup\n", qPrintable(path));
        return 1;
    }
    if (dryRun) {
        std::printf("%s\n", qPrintable(script));
        return 0;
    }
    QString out;
    if (!evaluate(script, &out))
        return 1;
    const QString done = path.chopped(5) + QStringLiteral(".restored.json");
    QFile::remove(done);
    QFile::rename(path, done); // the next --hide-in-plasma takes a fresh backup
    std::printf("restored %s system tray(s) from %s\n", qPrintable(out), qPrintable(done));
    return 0;
}

} // namespace

int runTrayCli(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);
    QCommandLineParser cli;
    cli.setApplicationDescription(QStringLiteral("hx-island tray: the island's tray host and Plasma takeover"));
    cli.addHelpOption();
    cli.addPositionalArgument(QStringLiteral("tray"), QStringLiteral("subcommand"));
    const QCommandLineOption list(QStringLiteral("list"), QStringLiteral("print the registered tray items (Id, title)"));
    const QCommandLineOption hideOpt(QStringLiteral("hide-in-plasma"), QStringLiteral("hide every item in Plasma's tray"));
    const QCommandLineOption restoreOpt(QStringLiteral("restore-plasma"), QStringLiteral("restore Plasma's tray config"));
    const QCommandLineOption keep(QStringLiteral("keep"), QStringLiteral("item Ids to leave in Plasma's tray"), QStringLiteral("ids"));
    const QCommandLineOption dry(QStringLiteral("dry-run"), QStringLiteral("print the Plasma scripts, change nothing"));
    cli.addOptions({list, hideOpt, restoreOpt, keep, dry});
    cli.process(app);
    if (!QDBusConnection::sessionBus().isConnected()) {
        std::fprintf(stderr, "no session bus\n");
        return 1;
    }
    if (cli.isSet(hideOpt))
        return hide(cli.value(keep).split(u',', Qt::SkipEmptyParts), cli.isSet(dry));
    if (cli.isSet(restoreOpt))
        return restore(cli.isSet(dry));
    if (cli.isSet(list)) {
        for (const auto &[id, title] : currentItems())
            std::printf("%s\t%s\n", qPrintable(id), qPrintable(title));
        return 0;
    }
    cli.showHelp(1);
}

} // namespace island
