#include "ui/screen_manager.h"

#include "ui/hub_access.h"
#include "ui/reminder_controller.h"

#include <QGuiApplication>
#include <QQmlEngine>
#include <QScreen>

namespace island {

ScreenManager::ScreenManager(QQmlEngine *engine, QObject *hub, ReminderController *reminder, IslandConfig config,
                             QObject *parent)
    : QObject(parent), engine_(engine), hub_(hub), reminder_(reminder), config_(std::move(config)) {
    // a scale or mode switch fires several geometry signals in a row: rebuild once they settle
    rebuildTimer_.setSingleShot(true);
    rebuildTimer_.setInterval(250);
    connect(&rebuildTimer_, &QTimer::timeout, this, &ScreenManager::rebuildPending);
    connect(reminder_, &ReminderController::shown, this, &ScreenManager::showReminders);
    connect(reminder_, &ReminderController::gone, this, &ScreenManager::hideReminders);
    hub::onInterrupt(hub_, this, [this](const QVariantMap &card) { reminder_->show(card); });
}

ScreenManager::~ScreenManager() {
    for (const Slot &s : std::as_const(slots_)) {
        delete s.island;
        delete s.reminder;
    }
}

void ScreenManager::start() {
    connect(qGuiApp, &QGuiApplication::screenAdded, this, &ScreenManager::addScreen);
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, &ScreenManager::removeScreen);
    for (QScreen *s : QGuiApplication::screens())
        addScreen(s);
}

SurfaceWindow *ScreenManager::makeIsland(QScreen *s) {
    SurfaceWindow::Spec spec;
    spec.component = QStringLiteral("IslandSurface");
    spec.layer.overlay = config_.islandOverlay;
    spec.layer.exclusiveZone = config_.exclusiveZone;
    spec.layer.topMargin = config_.topMargin(kPad);
    spec.layer.size = QSize(kIslandWidth, kIslandHeight);
    spec.smallSize = QSize(kIslandWidth, kPillHeight + 2 * kPad);
    spec.releaseAfterMs = config_.releaseAfterMs;
    auto *w = new SurfaceWindow(engine_, s, spec, {{QStringLiteral("hub"), QVariant::fromValue(hub_)}});
    connect(w, &SurfaceWindow::expandedChanged, this, &ScreenManager::syncExpanded);
    return w;
}

// Drops out of the island: just under the pill, Overlay layer so it is above fullscreen windows too
SurfaceWindow *ScreenManager::makeReminder(QScreen *s) {
    SurfaceWindow::Spec spec;
    spec.component = QStringLiteral("ReminderSurface");
    spec.layer.overlay = true;
    spec.layer.exclusiveZone = config_.exclusiveZone;
    spec.layer.topMargin = config_.topMargin(kPad) + kPillHeight + kReminderDrop;
    spec.layer.size = QSize(kReminderWidth, kReminderHeight);
    return new SurfaceWindow(engine_, s, spec, {{QStringLiteral("controller"), QVariant::fromValue<QObject *>(reminder_)}});
}

void ScreenManager::addScreen(QScreen *s) {
    if (slots_.contains(s))
        return;
    Slot slot;
    slot.island = makeIsland(s);
    slot.island->map();
    if (reminder_->showing()) {
        slot.reminder = makeReminder(s);
        slot.reminder->map();
    }
    slots_.insert(s, slot);
    connect(s, &QScreen::geometryChanged, this, [this, s] { scheduleRebuild(s); });
    connect(s, &QScreen::physicalDotsPerInchChanged, this, [this, s] { scheduleRebuild(s); });
    connect(s, &QScreen::logicalDotsPerInchChanged, this, [this, s] { scheduleRebuild(s); });
    qInfo("[screens] + %s %dx%d+%d+%d dpr %.2f", qPrintable(s->name()), s->geometry().width(), s->geometry().height(),
          s->geometry().x(), s->geometry().y(), s->devicePixelRatio());
}

void ScreenManager::removeScreen(QScreen *s) {
    const Slot slot = slots_.take(s);
    disconnect(s, nullptr, this, nullptr);
    delete slot.island;
    delete slot.reminder;
    syncExpanded();
    qInfo("[screens] - %s", qPrintable(s->name()));
}

void ScreenManager::scheduleRebuild(QScreen *s) {
    if (!pending_.contains(s))
        pending_.append(QPointer<QScreen>(s));
    rebuildTimer_.start();
}

void ScreenManager::rebuildPending() {
    const auto pending = std::exchange(pending_, {});
    for (const QPointer<QScreen> &s : pending) {
        if (!s || !slots_.contains(s))
            continue;
        removeScreen(s);
        addScreen(s);
    }
}

void ScreenManager::showReminders() {
    for (auto it = slots_.begin(); it != slots_.end(); ++it) {
        if (!it->reminder)
            it->reminder = makeReminder(it.key());
        it->reminder->map();
    }
}

void ScreenManager::hideReminders() {
    for (Slot &s : slots_) {
        delete s.reminder; // destroyed, not hidden: nothing of it stays resident between reminders
        s.reminder = nullptr;
    }
}

void ScreenManager::syncExpanded() {
    bool any = false;
    for (const Slot &s : std::as_const(slots_))
        any = any || (s.island && s.island->expanded());
    if (any == expanded_)
        return;
    expanded_ = any;
    hub::setExpanded(hub_, any);
}

} // namespace island
