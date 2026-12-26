// Provider defaults and the detached launcher behind 「打开完整 APP」
#include "provider.h"

#include <QDir>
#include <QProcess>

namespace island {

void Provider::openApp(const QString &cardId) {
    for (const auto &c : cards()) {
        if (c.id == cardId) {
            launchDetached(c.openApp);
            return;
        }
    }
}

bool launchDetached(const QString &command) {
    QStringList args = QProcess::splitCommand(command);
    if (args.isEmpty())
        return false;
    for (auto &a : args) {
        if (a == QLatin1String("~") || a.startsWith(QLatin1String("~/")))
            a.replace(0, 1, QDir::homePath());
    }
    const QString program = args.takeFirst();
    return QProcess::startDetached(program, args);
}

} // namespace island
