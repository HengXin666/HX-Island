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
    return nullptr;
}

} // namespace

ProviderHub *createHub(const Config &config, QObject *parent) {
    auto *hub = new ProviderHub(parent);
    hub->setCompact(config.compact);
    hub->setPages(config.pages);
    hub->setPageHoverSwitch(config.pageHoverSwitch);
    QStringList ids = config.order;
    for (const auto &known : Config::defaults().order)
        if (!ids.contains(known))
            ids.append(known);
    DbusProvider *dbus = nullptr;
    OsdProvider *osd = nullptr;
    for (const auto &id : std::as_const(ids)) {
        if (!config.enabled(id))
            continue;
        if (Provider *p = makeProvider(id, config, hub)) {
            if (auto *o = qobject_cast<OsdProvider *>(p))
                osd = o;
            if (auto *d = qobject_cast<DbusProvider *>(p)) {
                dbus = d;
                QObject::connect(d, &DbusProvider::activeOutputRequested, hub, &ProviderHub::setActiveOutput);
                QObject::connect(d, &DbusProvider::fullscreenOutputsRequested, hub, &ProviderHub::setFullscreenOutputs);
                QObject::connect(d, &DbusProvider::frontAppsRequested, hub, &ProviderHub::setFrontApps);
            }
            hub->addProvider(p, config.orderOf(id));
        }
    }
    if (osd) // the battery ring in the island's top bar and resident pill
        QObject::connect(osd, &OsdProvider::batteryChanged, hub, &ProviderHub::setBattery);
    if (dbus && osd) // fcitx reports each window's input method as focus moves: not a switch to show
        QObject::connect(dbus, &DbusProvider::frontAppsRequested, osd, &OsdProvider::focusMoved);
    return hub;
}

void registerHubSingleton(ProviderHub *hub, const char *uri) {
    QQmlEngine::setObjectOwnership(hub, QQmlEngine::CppOwnership);
    qmlRegisterSingletonInstance(uri, 1, 0, "Hub", hub);
}

} // namespace island
