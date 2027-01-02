// Provider defaults and the detached launcher behind 「打开完整 APP」
#include "provider.h"

#include <QDesktopServices>
#include <QDir>
#include <QProcess>

namespace island {

namespace {
QProcessEnvironment &savedEnvironment() {
    static QProcessEnvironment env{QProcessEnvironment::InheritFromParent};
    return env;
}
bool &captured() {
    static bool done = false;
    return done;
}
} // namespace

void captureLaunchEnvironment() { captureLaunchEnvironment(QProcessEnvironment::systemEnvironment()); }

void captureLaunchEnvironment(const QProcessEnvironment &env) {
    savedEnvironment() = env;
    captured() = true;
}

QProcessEnvironment launchEnvironment() {
    return captured() ? savedEnvironment() : QProcessEnvironment::systemEnvironment();
}

bool startDetachedClean(const QString &program, const QStringList &args, const QString &activationToken) {
    QProcess proc;
    proc.setProgram(program);
    proc.setArguments(args);
    QProcessEnvironment env = launchEnvironment();
    env.remove(QStringLiteral("XDG_ACTIVATION_TOKEN")); // the island's own start token is spent
    if (!activationToken.isEmpty())
        env.insert(QStringLiteral("XDG_ACTIVATION_TOKEN"), activationToken);
    proc.setProcessEnvironment(env);
    proc.setStandardInputFile(QProcess::nullDevice());
    return proc.startDetached();
}

void Provider::openApp(const QString &cardId) {
    for (const auto &c : cards()) {
        if (c.id == cardId) {
            launchDetached(c.openApp);
            return;
        }
    }
}

void CleanUrlOpener::install(QObject *owner) {
    auto *opener = new CleanUrlOpener(owner);
    for (const char *scheme : {"http", "https", "file", "mailto"})
        QDesktopServices::setUrlHandler(QString::fromLatin1(scheme), opener, "open");
}

void CleanUrlOpener::open(const QUrl &url) {
    if (url.isValid())
        startDetachedClean(QStringLiteral("xdg-open"), {url.toString(QUrl::FullyEncoded)});
}

bool launchDetached(const QString &command) { return launchDetached(command, QString()); }

bool launchDetached(const QString &command, const QString &activationToken) {
    QStringList args = QProcess::splitCommand(command);
    if (args.isEmpty())
        return false;
    for (auto &a : args) {
        if (a == QLatin1String("~") || a.startsWith(QLatin1String("~/")))
            a.replace(0, 1, QDir::homePath());
    }
    const QString program = args.takeFirst();
    return startDetachedClean(program, args, activationToken);
}

} // namespace island
