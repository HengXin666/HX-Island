// ScreenManager: one island surface, on the active screen only (the focused window's output; it moves there when
// the focus changes screens), or one on every screen with [island] allScreens=true; a screen whose geometry or scale
// changes gets a fresh surface. An interrupt (urgency 3: the water reminder, a high-risk approval) expands the
// island through the shared ReminderController; while it is up the islands move to the Overlay layer so
// they are above fullscreen windows too. Also folds the islands' expanded states into one Hub.setExpanded call
#pragma once

#include "ui/island_config.h"
#include "ui/surface_window.h"

#include <QHash>
#include <QSet>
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

    static constexpr int kIslandWidth = 700; // the widest page (HX 应用, 640) + room for the tray menu
    static constexpr int kStripWidth = 480;  // collapsed: the strip the pill sits in
    static constexpr int kIslandHeight = 640;
    static constexpr int kPillHeight = 30;   // IslandSurface.pillH = 岛仔 BAR_H (daozai src/app.rs:58)
    static constexpr int kLightRoom = 18;    // px below the strip where a song's light shines out of the pill

private:
    void addScreen(QScreen *s);
    void removeScreen(QScreen *s);
    void scheduleRebuild(QScreen *s);
    void rebuildPending();
    SurfaceWindow *makeIsland(QScreen *s);
    void setOverlay(bool on);
    void syncExpanded();
    void syncActive();
    void syncShown();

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
    QStringList fullscreen_; // outputs whose topmost window is fullscreen (the KWin script)
    bool pinPrimary_ = false;    // position.display == "primary" (设置 位置 › 显示屏 › 固定主屏)
    bool hideFullscreen_ = true; // general.hide_fullscreen (设置 通用 › 全屏时隐藏)
    QSet<QString> hidden_;   // outputs whose island is unmapped for it
};

} // namespace island
