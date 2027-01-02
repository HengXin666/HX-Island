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
    connect(reminder_, &ReminderController::shown, this, [this] {
        setOverlay(true);
        syncShown();
    });
    connect(reminder_, &ReminderController::gone, this, [this] {
        setOverlay(config_.islandOverlay);
        syncShown();
    });
    hub::onInterrupt(hub_, this, [this](const QVariantMap &card) { reminder_->show(card); });
    hub::onInterruptEnded(hub_, this, [this](const QString &id) { reminder_->drop(id); });
    hub::onProperty(hub_, "activeOutput", this, [this](const QVariant &name) {
        reported_ = name.toString();
        syncActive();
    });
    // 全屏时隐藏 (general.hide_fullscreen, default on): off keeps the island over fullscreen windows
    hub::onProperty(hub_, "general", this, [this](const QVariant &general) {
        const QVariant v = general.toMap().value(QStringLiteral("hide_fullscreen"));
        const bool hide = !v.isValid() || v.toBool();
        if (hide == hideFullscreen_)
            return;
        hideFullscreen_ = hide;
        syncShown();
    });
    // 位置 › 显示屏 (position.display): "primary" pins the island to the primary screen; else it follows the focus
    hub::onProperty(hub_, "position", this, [this](const QVariant &position) {
        const bool pin = position.toMap().value(QStringLiteral("display")).toString() == QLatin1String("primary");
        if (pin == pinPrimary_)
            return;
        pinPrimary_ = pin;
        qInfo("[screens] display: %s", pin ? "primary" : "follow focus");
        if (!slots_.isEmpty()) // before start() the first addScreen picks with it
            syncActive();
    });
    hub::onProperty(hub_, "fullscreenOutputs", this, [this](const QVariant &names) {
        fullscreen_ = names.toStringList();
        syncShown();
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
    // collapsed: the strip the pill sits in (the panel's height in placement=panel) and room below it for the light;
    // the input mask keeps that room click-through
    spec.smallSize = QSize(kIslandWidth, kPillHeight + 2 * config_.pillTop(kPillHeight) + kLightRoom);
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
    const QString active = pickActiveOutput({names, pinPrimary_ ? QString() : reported_, pinPrimary_ ? QString() : hovered_,
                                             primary ? primary->name() : QString()});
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
            if (!slots_.contains(s))
                slots_.insert(s, makeIsland(s));
    } else if (target && !slots_.contains(target)) {
        SurfaceWindow *w = slots_.isEmpty() ? makeIsland(target) : slots_.take(slots_.begin().key());
        w->unmap();
        slots_.insert(target, w);
    }
    syncShown();
}

// Every island is on screen except where KWin reports a fullscreen window (a video): it is unmapped there, its scene
// kept, and comes back when the fullscreen ends. An interrupt (water reminder, high-risk approval) still shows
void ScreenManager::syncShown() {
    const bool interrupt = reminder_->showing();
    for (auto it = slots_.cbegin(); it != slots_.cend(); ++it) {
        const bool hide = !interrupt && hideFullscreen_ && fullscreen_.contains(it.key()->name());
        if (hide == hidden_.contains(it.key()->name()) && (hide || it.value()->isVisible()))
            continue;
        if (hide) {
            it.value()->unmap();
            hidden_.insert(it.key()->name());
            qInfo("[screens] %s: fullscreen window, island hidden", qPrintable(it.key()->name()));
        } else {
            if (hidden_.remove(it.key()->name()))
                qInfo("[screens] %s: fullscreen ended, island back", qPrintable(it.key()->name()));
            it.value()->moveTo(it.key());
        }
    }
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
