#include "ui/swap_check.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QProcess>

#include "providers/dbus_provider.h"
#include "update/swap_guard.h"

namespace island {

namespace {

QString record() { return hxui::update::swapRecordForAppImage(QStringLiteral("HX-Island")); }

} // namespace

std::optional<int> guardSwapStartup() {
    using hxui::update::StartupVerdict;
    const auto check = hxui::update::guardStartup(record(), qEnvironmentVariable("APPIMAGE"));
    if (check.verdict != StartupVerdict::RolledBack)
        return std::nullopt;
    // under systemd (Restart=on-failure) the unit starts the restored build; by hand it is started here
    if (qEnvironmentVariableIsEmpty("INVOCATION_ID") && !QProcess::startDetached(check.restartPath, {}))
        qWarning("[update] cannot start %s", qPrintable(check.restartPath));
    return 1;
}

void confirmSwapOnBus() {
    const QString rec = record();
    if (rec.isEmpty())
        return;
    QDBusConnection bus = QDBusConnection::sessionBus();
    const QString service = QString::fromLatin1(DbusProvider::kService);
    if (!bus.isConnected() || bus.interface()->serviceOwner(service).value() != bus.baseService()) {
        qWarning("[update] %s is not ours: the new build stays unconfirmed", qPrintable(service));
        return;
    }
    QString error;
    if (!hxui::update::confirmSwap(rec, &error) && !error.isEmpty())
        qWarning("[update] cannot confirm the swap: %s", qPrintable(error));
}

} // namespace island
