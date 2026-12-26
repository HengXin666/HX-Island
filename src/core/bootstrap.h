// Entry points for the app: build the hub from config and expose it to QML as Island.Hub
#pragma once

#include "config.h"
#include "provider_hub.h"

namespace island {

// Creates every enabled provider in config order and adds it to a new hub owned by parent
ProviderHub *createHub(const Config &config, QObject *parent);
// qmlRegisterSingletonInstance(uri, 1, 0, "Hub", hub); call once before loading QML
void registerHubSingleton(ProviderHub *hub, const char *uri = "Island");

} // namespace island
