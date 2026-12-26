#include "ui/screen_manager.h"

#include "ui/hub_access.h"
#include "ui/reminder_controller.h"

#include <QGuiApplication>
#include <QQmlEngine>
#include <QScreen>

namespace island {

ScreenManager::ScreenManager(QQmlEngine *engine, QVariantMap props, ReminderController *reminder, IslandConfig config,
                             QObject *parent)
    : QObject(parent), engine_(engine), props_(std::move(props)), hub_(props_.value(QStringLiteral("hub")).value<QObject *>()),
      reminder_(reminder), config_(std::move(config)) {
    // a scale or mode switch fires several geometry signals in a row: rebuild once they settle
    rebuildTimer_.setSingleShot(true);
    rebuildTimer_.setInterval(250);
    connect(&rebuildTimer_, &QTimer::timeout, this, &ScreenManager::rebuildPending);
    connect(reminder_, &ReminderController::shown, this, [this] { setOverlay(true); });
    connect(reminder_, &ReminderController::gone, this, [this] { setOverlay(config_.islandOverlay); });
    hub::onInterrupt(hub_, this, [this](const QVariantMap &card) { reminder_->show(card); });
}

ScreenManager::~ScreenManager() {
    qDeleteAll(slots_);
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
    spec.layer.overlay = config_.islandOverlay || reminder_->showing();
    spec.layer.exclusiveZone = config_.exclusiveZone;
    spec.layer.topMargin = config_.topMargin(kPad);
    spec.layer.size = QSize(kIslandWidth, kIslandHeight);
    spec.smallSize = QSize(kIslandWidth, kPillHeight + 2 * kPad);
    spec.releaseAfterMs = config_.releaseAfterMs;
    auto *w = new SurfaceWindow(engine_, s, spec, props_);
    connect(w, &SurfaceWindow::expandedChanged, this, &ScreenManager::syncExpanded);
    return w;
}

void ScreenManager::addScreen(QScreen *s) {
    if (slots_.contains(s))
        return;
    SurfaceWindow *w = makeIsland(s);
    w->map();
    slots_.insert(s, w);
    connect(s, &QScreen::geometryChanged, this, [this, s] { scheduleRebuild(s); });
    connect(s, &QScreen::physicalDotsPerInchChanged, this, [this, s] { scheduleRebuild(s); });
    connect(s, &QScreen::logicalDotsPerInchChanged, this, [this, s] { scheduleRebuild(s); });
    qInfo("[screens] + %s %dx%d+%d+%d dpr %.2f", qPrintable(s->name()), s->geometry().width(), s->geometry().height(),
          s->geometry().x(), s->geometry().y(), s->devicePixelRatio());
}

void ScreenManager::removeScreen(QScreen *s) {
    delete slots_.take(s);
    disconnect(s, nullptr, this, nullptr);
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

// Layer is fixed when a layer surface is created, so the islands are re-mapped on the other layer; the QML scene
// (and its expanded state) stays
void ScreenManager::setOverlay(bool on) {
    for (SurfaceWindow *w : std::as_const(slots_))
        w->setOverlay(on);
}

void ScreenManager::syncExpanded() {
    bool any = false;
    for (const SurfaceWindow *w : std::as_const(slots_))
        any = any || w->expanded();
    if (any == expanded_)
        return;
    expanded_ = any;
    hub::setExpanded(hub_, any);
}

} // namespace island
