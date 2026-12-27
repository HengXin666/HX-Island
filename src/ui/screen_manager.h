// ScreenManager: one island surface, on the active screen only (the focused window's output; it moves there when
// the focus changes screens), or one on every screen with [island] allScreens=true; a screen whose geometry or scale
// changes gets a fresh surface. An interrupt (urgency 3: the water reminder, a high-risk approval) expands the
// island through the shared ReminderController; while it is up the islands move to the Overlay layer so
// they are above fullscreen windows too. Also folds the islands' expanded states into one Hub.setExpanded call
#pragma once

#include "ui/island_config.h"
#include "ui/surface_window.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVariantMap>

class QQmlEngine;
class QScreen;

namespace island {

class ReminderController;

class ScreenManager : public QObject {
    Q_OBJECT
public:
    // props: the IslandSurface initial properties (hub, tray, controller, settings); props["hub"] is the hub
    ScreenManager(QQmlEngine *engine, QVariantMap props, ReminderController *reminder, IslandConfig config,
                  QObject *parent = nullptr);
    ~ScreenManager() override;
    void start();

    static constexpr int kIslandWidth = 480; // expanded island (420) + room for the tray menu
    static constexpr int kIslandHeight = 640;
    static constexpr int kPillHeight = 36;   // IslandSurface.pillH

private:
    void addScreen(QScreen *s);
    void removeScreen(QScreen *s);
    void scheduleRebuild(QScreen *s);
    void rebuildPending();
    SurfaceWindow *makeIsland(QScreen *s);
    void setOverlay(bool on);
    void syncExpanded();
    void syncActive();

    QQmlEngine *engine_;
    QVariantMap props_;
    QObject *hub_;
    ReminderController *reminder_;
    IslandConfig config_;
    QHash<QScreen *, SurfaceWindow *> slots_; // the screens that have an island: the active one, or all
    QList<QPointer<QScreen>> pending_;
    QTimer rebuildTimer_;
    bool expanded_ = false;
    QString reported_; // KWin's word on the focused window's output
    QString hovered_;  // the screen whose island the pointer last entered
    QString active_;
};

} // namespace island
