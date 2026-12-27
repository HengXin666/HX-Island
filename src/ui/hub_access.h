// Calls into the hub (islandcore's ProviderHub or the FixtureHub) through its meta-object only, so the window side
// depends on docs/contract.md and not on either class
#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <functional>

namespace island::hub {

void setExpanded(QObject *hub, bool expanded);
void activate(QObject *hub, const QString &cardId, const QString &actionId);
// Connects the hub's interrupt(card) signal whatever its parameter type (QVariantMap, QVariant or QJsonObject)
bool onInterrupt(QObject *hub, QObject *context, std::function<void(const QVariantMap &)> fn);
// The hub's interruptEnded(cardId) signal, when it has one (the fixture hub has none)
void onInterruptEnded(QObject *hub, QObject *context, std::function<void(const QString &)> fn);
// A hub property such as activeOutput or fullscreenOutputs: fn now and on every change; never called when the hub
// has no such property (the fixture hub)
void onProperty(QObject *hub, const char *name, QObject *context, std::function<void(const QVariant &)> fn);

} // namespace island::hub
