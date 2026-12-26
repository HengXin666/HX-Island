// ScreenManager: an island surface on every screen, live as screens come and go; a screen whose geometry or scale
// changes gets fresh surfaces. Reminder surfaces exist only while a reminder is up, one per screen.
// Also folds the islands' expanded states into one Hub.setExpanded call
#pragma once

#include "ui/island_config.h"
#include "ui/surface_window.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QTimer>

class QQmlEngine;
class QScreen;

namespace island {

class ReminderController;

class ScreenManager : public QObject {
    Q_OBJECT
public:
    ScreenManager(QQmlEngine *engine, QObject *hub, ReminderController *reminder, IslandConfig config,
                  QObject *parent = nullptr);
    ~ScreenManager() override;
    void start();

    static constexpr int kPad = 16;          // shadow room around the pill (IslandSurface.pad)
    static constexpr int kIslandWidth = 480; // widest card list + shadow
    static constexpr int kIslandHeight = 680;
    static constexpr int kPillHeight = 38;
    static constexpr int kReminderWidth = 460;
    static constexpr int kReminderHeight = 330;
    static constexpr int kReminderDrop = 12; // reminder card top = pill bottom + this

private:
    struct Slot {
        SurfaceWindow *island = nullptr;
        SurfaceWindow *reminder = nullptr;
    };
    void addScreen(QScreen *s);
    void removeScreen(QScreen *s);
    void scheduleRebuild(QScreen *s);
    void rebuildPending();
    SurfaceWindow *makeIsland(QScreen *s);
    SurfaceWindow *makeReminder(QScreen *s);
    void showReminders();
    void hideReminders();
    void syncExpanded();

    QQmlEngine *engine_;
    QObject *hub_;
    ReminderController *reminder_;
    IslandConfig config_;
    QHash<QScreen *, Slot> slots_;
    QList<QPointer<QScreen>> pending_;
    QTimer rebuildTimer_;
    bool expanded_ = false;
};

} // namespace island
