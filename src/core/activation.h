// xdg-activation tokens for the apps the island hands focus to (#117 row 8). On Wayland an app may raise its window
// only with a token from the surface the user just clicked; the notification server sends one as ActivationToken
// before ActionInvoked (spec 1.2), and a launched app gets it as XDG_ACTIVATION_TOKEN. islandcore has no Wayland
// code: the app installs the source (src/ui/xdg_activation.cpp); without one every request answers "" at once.
//   requestActivationToken(this, [this, id](const QString &token) { server->invoke(id, "default", token); });
#pragma once

#include <QObject>
#include <QString>
#include <functional>

namespace island {

using ActivationTokenDone = std::function<void(const QString &token)>;
// must call done exactly once, on the calling thread, with "" when no token could be had
using ActivationTokenSource = std::function<void(ActivationTokenDone done)>;

void setActivationTokenSource(ActivationTokenSource source);
// done(token) once, unless context is destroyed first; synchronously with "" when there is no source
void requestActivationToken(QObject *context, ActivationTokenDone done);

} // namespace island
