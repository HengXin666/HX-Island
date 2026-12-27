#include "ui/screen_manager.h"

#include "ui/hub_access.h"
#include "ui/reminder_controller.h"
#include "core/active_output.h"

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
    hub::onInterruptEnded(hub_, this, [this](const QString &id) { reminder_->drop(id); });
    hub::onActiveOutput(hub_, this, [this](const QString &name) {
        reported_ = name;
        syncActive();
    });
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
    spec.layer.exclusiveZone = config_.effectiveExclusiveZone();
    spec.layer.topMargin = config_.topMargin(kPillHeight);
    spec.layer.size = QSize(kIslandWidth, kIslandHeight);
    // collapsed: just the strip the pill sits in (the panel's height in placement=panel)
    spec.smallSize = QSize(kIslandWidth, kPillHeight + 2 * config_.pillTop(kPillHeight));
    spec.releaseAfterMs = config_.releaseAfterMs;
    auto *w = new SurfaceWindow(engine_, s, spec, props_);
    connect(w, &SurfaceWindow::expandedChanged, this, &ScreenManager::syncExpanded);
    connect(w, &SurfaceWindow::pointerEntered, this, [this, w] {
        if (w->output())
            hovered_ = w->output()->name();
        syncActive();
    });
    return w;
}

void ScreenManager::addScreen(QScreen *s) {
    connect(s, &QScreen::geometryChanged, this, [this, s] { scheduleRebuild(s); });
    connect(s, &QScreen::physicalDotsPerInchChanged, this, [this, s] { scheduleRebuild(s); });
    connect(s, &QScreen::logicalDotsPerInchChanged, this, [this, s] { scheduleRebuild(s); });
    qInfo("[screens] + %s %dx%d+%d+%d dpr %.2f", qPrintable(s->name()), s->geometry().width(), s->geometry().height(),
          s->geometry().x(), s->geometry().y(), s->devicePixelRatio());
    syncActive();
}

void ScreenManager::removeScreen(QScreen *s) {
    delete slots_.take(s);
    disconnect(s, nullptr, this, nullptr);
    qInfo("[screens] - %s", qPrintable(s->name()));
    syncExpanded();
    syncActive();
}

void ScreenManager::scheduleRebuild(QScreen *s) {
    if (!pending_.contains(s))
        pending_.append(QPointer<QScreen>(s));
    rebuildTimer_.start();
}

// a screen whose geometry or scale changed gets a fresh surface
void ScreenManager::rebuildPending() {
    const auto pending = std::exchange(pending_, {});
    for (const QPointer<QScreen> &s : pending)
        if (s)
            delete slots_.take(s);
    syncExpanded();
    syncActive();
}

// Layer is fixed when a layer surface is created, so the islands are re-mapped on the other layer; the QML scene
// (and its expanded state) stays
void ScreenManager::setOverlay(bool on) {
    for (SurfaceWindow *w : std::as_const(slots_))
        w->setOverlay(on);
}

// The island lives only on the active screen (the focused window's output): one surface that moves there, its scene
// and state kept, and nothing at all on the other screens. [island] allScreens=true puts one on every screen
void ScreenManager::syncActive() {
    const QList<QScreen *> screens = QGuiApplication::screens();
    QStringList names;
    for (QScreen *s : screens)
        names << s->name();
    QScreen *primary = QGuiApplication::primaryScreen();
    const QString active = pickActiveOutput({names, reported_, hovered_, primary ? primary->name() : QString()});
    if (active != active_) {
        active_ = active;
        const char *why = names.contains(reported_) && reported_ == active ? "kwin"
                          : names.contains(hovered_) && hovered_ == active   ? "hover"
                                                                              : "primary";
        qInfo("[screens] active %s (%s)%s", qPrintable(active), why, config_.allScreens ? ", allScreens" : "");
    }
    QScreen *target = nullptr;
    for (QScreen *s : screens)
        if (s->name() == active)
            target = s;
    if (config_.allScreens) {
        for (QScreen *s : screens)
            if (!slots_.contains(s)) {
                SurfaceWindow *w = makeIsland(s);
                slots_.insert(s, w);
                w->moveTo(s);
            }
        return;
    }
    if (!target || slots_.contains(target))
        return;
    SurfaceWindow *w = slots_.isEmpty() ? makeIsland(target) : slots_.take(slots_.begin().key());
    slots_.insert(target, w);
    w->moveTo(target);
}

void ScreenManager::syncExpanded() {
    bool any = false;
    for (const SurfaceWindow *w : std::as_const(slots_))
        any = any || w->warm();
    if (any == expanded_)
        return;
    expanded_ = any;
    hub::setExpanded(hub_, any);
}

} // namespace island
