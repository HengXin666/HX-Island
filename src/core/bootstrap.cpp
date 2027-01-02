// Provider construction from config and QML singleton registration
#include "bootstrap.h"

#include <QQmlEngine>

#include "../providers/agenda_provider.h"
#include "../providers/clip_provider.h"
#include "../providers/aiquota_provider.h"
#include "../providers/dbus_provider.h"
#include "../providers/hako_provider.h"
#include "../providers/mpris_provider.h"
#include "../providers/net_provider.h"
#include "../providers/notify_provider.h"
#include "../providers/osd_provider.h"
#include "../providers/pxy_provider.h"
#include "../providers/shelf_provider.h"
#include "../providers/top_provider.h"
#include "../providers/voice_provider.h"
#include "../providers/weather_provider.h"
#include "../providers/webx_provider.h"
#include "../providers/wireless_provider.h"

namespace island {

namespace {

Provider *makeProvider(const QString &id, const Config &cfg, QObject *parent) {
    if (id == QLatin1String("mpris"))
        return new MprisProvider(parent);
    if (id == QLatin1String("pxy"))
        return new PxyProvider(cfg, parent);
    if (id == QLatin1String("voice"))
        return new VoiceProvider(cfg, parent);
    if (id == QLatin1String("webx"))
        return new WebxProvider(cfg, parent);
    if (id == QLatin1String("hako"))
        return new HakoProvider(cfg, parent);
    if (id == QLatin1String("top"))
        return new TopProvider(cfg, parent);
    if (id == QLatin1String("dbus"))
        return new DbusProvider(parent);
    if (id == QLatin1String("net"))
        return new NetProvider(parent);
    if (id == QLatin1String("agenda"))
        return new AgendaProvider(cfg, parent);
    if (id == QLatin1String("weather"))
        return new WeatherProvider(cfg, parent);
    if (id == QLatin1String("notify"))
        return new NotifyProvider(cfg, parent);
    if (id == QLatin1String("shelf"))
        return new ShelfProvider(cfg, parent);
    if (id == QLatin1String("clip"))
        return new ClipProvider(cfg, parent);
    if (id == QLatin1String("aiquota"))
        return new AiQuotaProvider(cfg, parent);
    if (id == QLatin1String("osd"))
        return new OsdProvider(cfg, parent);
    if (id == QLatin1String("wireless"))
        return new WirelessProvider(QDBusConnection::systemBus(),
                                    expandPath(cfg.string(id, QStringLiteral("state_file"),
                                                          QStringLiteral("$XDG_STATE_HOME/hx-island/wireless.json"))),
                                    parent);
    return nullptr;
}

} // namespace

namespace {

QStringList allIds(const Config &config) {
    QStringList ids = config.order;
    for (const auto &known : Config::defaults().order)
        if (!ids.contains(known))
            ids.append(known);
    return ids;
}

// the cross-provider wiring: dbus feeds the hub (and osd) what the KWin script reports
void wire(ProviderHub *hub) {
    DbusProvider *dbus = nullptr;
    OsdProvider *osd = nullptr;
    for (Provider *p : hub->providers()) {
        if (auto *o = qobject_cast<OsdProvider *>(p))
            osd = o;
        if (auto *d = qobject_cast<DbusProvider *>(p))
            dbus = d;
    }
    if (!dbus)
        return;
    QObject::connect(dbus, &DbusProvider::activeOutputRequested, hub, &ProviderHub::setActiveOutput, Qt::UniqueConnection);
    QObject::connect(dbus, &DbusProvider::fullscreenOutputsRequested, hub, &ProviderHub::setFullscreenOutputs, Qt::UniqueConnection);
    QObject::connect(dbus, &DbusProvider::frontAppsRequested, hub, &ProviderHub::setFrontApps, Qt::UniqueConnection);
    if (osd) // fcitx reports each window's input method as focus moves: not a switch to show
        QObject::connect(dbus, &DbusProvider::frontAppsRequested, osd, &OsdProvider::focusMoved, Qt::UniqueConnection);
}

} // namespace

ProviderHub *createHub(const Config &config, QObject *parent) {
    auto *hub = new ProviderHub(parent);
    hub->setCompact(config.compact);
    hub->setHoverSwitch(config.hoverSwitch());
    hub->setIslandShape(config.islandShape());
    hub->setGeneral(config.general.toVariantMap());
    hub->setPosition(config.position.toVariantMap());
    hub->setPagesEnabled(config.pages.value(QStringLiteral("enabled")).toObject().toVariantMap());
    hub->setPagesOrder(config.pageOrder());
    for (const auto &id : allIds(config)) {
        if (!config.enabled(id))
            continue;
        if (Provider *p = makeProvider(id, config, hub))
            hub->addProvider(p, config.orderOf(id));
    }
    wire(hub);
    return hub;
}

void applyConfig(ProviderHub *hub, const Config &next, const Config &previous) {
    hub->setCompact(next.compact);
    hub->setHoverSwitch(next.hoverSwitch());
    hub->setIslandShape(next.islandShape());
    hub->setGeneral(next.general.toVariantMap());
    hub->setPosition(next.position.toVariantMap());
    hub->setPagesEnabled(next.pages.value(QStringLiteral("enabled")).toObject().toVariantMap());
    hub->setPagesOrder(next.pageOrder());
    for (const auto &id : allIds(next)) {
        Provider *p = hub->provider(id);
        if (p && (!next.enabled(id) || next.section(id) != previous.section(id))) {
            qInfo("[config] %s: %s", qPrintable(id), next.enabled(id) ? "rebuilt" : "off");
            hub->removeProvider(p);
            p = nullptr;
        }
        if (!p && next.enabled(id)) {
            if ((p = makeProvider(id, next, hub)))
                hub->addProvider(p, next.orderOf(id));
        } else if (p) {
            hub->setProviderOrder(p, next.orderOf(id));
        }
    }
    wire(hub);
}

void registerHubSingleton(ProviderHub *hub, const char *uri) {
    QQmlEngine::setObjectOwnership(hub, QQmlEngine::CppOwnership);
    qmlRegisterSingletonInstance(uri, 1, 0, "Hub", hub);
}

} // namespace island
