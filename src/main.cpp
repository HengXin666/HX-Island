// hx-island: 灵动岛. Options (see --help):
//   --fixtures DIR           cards from DIR/cards.json instead of islandcore; --scene NAME picks a scene
//   --screenshot-dir DIR     with --screenshot-all: render every island state and the reminder in dark and light to
//   --screenshot-all         DIR/<theme>-<NN>-<name>.png, then quit (run with QT_QPA_PLATFORM=offscreen)
//   --report-memory [SEC]    print VmRSS/RssAnon after SEC s idle, then quit
//   --theme MODE             dark | light | system; --no-layer-shell: plain windows on Wayland too
//   hx-island tray --list | --hide-in-plasma | --restore-plasma   tray takeover helper (src/ui/tray_cli.h)
//   hx-island todo add "..." --at 15:00 | list | done | rm | import   the agenda's todos (src/ui/todo_cli.h)
#include <QQuickWindow>
#include <QSGRendererInterface>
#include "ui/app_icon_provider.h"
#include "ui/art_provider.h"
#include "ui/app_options.h"
#include "ui/art_palette.h"
#include "ui/audio_levels.h"
#include "ui/fixture_hub.h"
#include "ui/glow_provider.h"
#include "ui/island_config.h"
#include "ui/layer_shell.h"
#include "ui/memory_report.h"
#include "ui/page_focus.h"
#include "ui/reminder_controller.h"
#include "ui/screen_manager.h"
#include "ui/shooter.h"

#ifdef ISLAND_REAL_HUB
#include "core/bootstrap.h"
#include "core/tray_host.h"
#include "ui/fixture_tray.h"
#include "ui/todo_cli.h"
#include "ui/tray_cli.h"
#include "ui/tray_icon_provider.h"
#endif

#include <HxUi/HxUi.h>

#include <QColor>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QUrl>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QTimer>

#include <cstdio>
#ifdef __GLIBC__
#include <malloc.h>
#endif

namespace {

using namespace island;

// Software renderer + basic loop by default. Measured on the owner's machine (NVIDIA 620, Qt 6.12, two screens,
// 2026-12-27): GL Pss 146 MB (the NVIDIA GL driver alone maps ~300 MB), software Pss 51 MB, both 0 CPU idle.
// The island is a few small surfaces, so rasterising them is cheap; [render] backend=gl loop=threaded brings the
// GPU path back. Shots always use basic: one thread, deterministic grabs
void setupEnvironment(const IslandConfig &cfg, bool shooting) {
    if (qEnvironmentVariableIsEmpty("QT_QUICK_BACKEND") && cfg.renderBackend == QLatin1String("software"))
        QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
    if (qEnvironmentVariableIsEmpty("QSG_RENDER_LOOP"))
        qputenv("QSG_RENDER_LOOP", shooting ? "basic" : cfg.renderLoop.toLatin1());
    // HX-UI-Qt imports QtQuick.Controls.Basic itself; Basic loads no style images or fonts
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE"))
        qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");
    if (shooting)
        qputenv("HXUI_REDUCED_MOTION", "1"); // every Behavior lands on its end state at once
}

void applyTheme(QQmlEngine &engine, const IslandConfig &cfg, const QString &modeOverride) {
    QObject *theme = engine.singletonInstance<QObject *>("HxUi", "Theme");
    if (!theme) {
        qWarning("[theme] HxUi.Theme not found");
        return;
    }
    theme->setProperty("mode", modeOverride.isEmpty() ? cfg.theme : modeOverride);
    const QColor accent = QColor::fromString(cfg.accent);
    if (accent.isValid())
        theme->setProperty("brandOverride", accent);
}

QObject *makeHub(QQmlEngine &engine, const AppOptions &opt, FixtureHub **fixturesOut) {
    if (opt.fixtures.isEmpty()) {
#ifdef ISLAND_REAL_HUB
        // islandcore: providers from ~/.config/hx-island config; also the QML singleton Island.Hub
        ProviderHub *hub = createHub(Config::load(), &engine);
        registerHubSingleton(hub);
        return hub;
#else
        Q_UNUSED(engine);
        qInfo("[hub] built with ISLAND_FAKE_HUB: no providers, pass --fixtures DIR for cards");
#endif
    }
    auto *fixtures = new FixtureHub(&engine);
    if (!opt.fixtures.isEmpty()) {
        fixtures->load(opt.fixtures);
        if (!opt.scene.isEmpty())
            fixtures->setScene(opt.scene);
    }
    *fixturesOut = fixtures;
    return fixtures;
}

QVariantMap settingsOf(const IslandConfig &cfg) {
    return {{QStringLiteral("alwaysShowPill"), cfg.alwaysShowPill},
            {QStringLiteral("pillTop"), cfg.pillTop(ScreenManager::kPillHeight)},
            {QStringLiteral("inPanel"), cfg.inPanel},
            {QStringLiteral("hoverHoldMs"), cfg.hoverHoldMs},
            {QStringLiteral("frameLog"), qEnvironmentVariableIntValue("HX_ISLAND_FRAMELOG") > 0}};
}

// The tray drawer's model: fixtures/tray.json with --fixtures, else the session bus host; null when [tray] is off
QObject *makeTray(QQmlEngine &engine, const IslandConfig &cfg, const AppOptions &opt) {
#ifdef ISLAND_REAL_HUB
    if (!cfg.trayEnabled)
        return nullptr;
    auto *model = new TrayModel(&engine);
    model->setPinnedIds(cfg.trayPinned);
    engine.addImageProvider(QStringLiteral("tray"), new TrayIconProvider(model));
    if (!opt.fixtures.isEmpty()) {
        auto *fixture = new FixtureTray(model);
        QObject::connect(model, &QObject::destroyed, [fixture] { delete fixture; });
        fixture->load(opt.fixtures);
    } else {
        (new TrayHost(model, model))->start();
    }
    return model;
#else
    Q_UNUSED(engine); Q_UNUSED(cfg); Q_UNUSED(opt);
    return nullptr;
#endif
}

// A card's "settings:<section>" action (the weather card's 去设置). Until the settings window lands (#69) this opens
// config.json in the default editor, creating it with an empty weather city when there is none
void openSettings(const QString &section) {
    Q_UNUSED(section);
#ifdef ISLAND_REAL_HUB
    const QString path = Config::defaultPath();
    if (!QFile::exists(path)) {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile f(path);
        if (f.open(QIODevice::WriteOnly))
            f.write("{\n  \"providers\": {\n    \"weather\": {\"city\": \"\", \"ip_locate\": false}\n  }\n}\n");
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
#endif
}

int runShots(QGuiApplication &app, QQmlEngine &engine, const QVariantMap &props, const AppOptions &opt) {
    auto *view = new QQuickView(&engine, nullptr);
    view->setColor(Qt::transparent);
    view->setResizeMode(QQuickView::SizeViewToRootObject);
    view->setInitialProperties(props);
    view->loadFromModule("IslandUi", "ShotStage");
    if (!view->rootObject())
        return 1;
    view->show();
    auto *shooter = new Shooter(view, view->rootObject(), opt.shotDir, &app);
    QObject::connect(shooter, &Shooter::finished, &app, [](int failures) {
        std::printf("[memory] after shots: %s\n", qPrintable(memoryReport()));
        QCoreApplication::exit(failures ? 2 : 0);
    });
    shooter->start();
    const int rc = app.exec();
    delete view;
    return rc;
}

} // namespace

int main(int argc, char *argv[]) {
#ifdef __GLIBC__
    // one malloc arena: the D-Bus, network and Wayland threads allocate little, and each thread arena keeps its
    // freed pages (several MB on the real machine after a few expands)
    mallopt(M_ARENA_MAX, 1);
#endif
#ifdef ISLAND_REAL_HUB
    if (argc > 1 && qstrcmp(argv[1], "tray") == 0)
        return runTrayCli(argc, argv);
    if (argc > 1 && qstrcmp(argv[1], "todo") == 0)
        return runTodoCli(argc, argv);
#endif
    for (int i = 1; i < argc; ++i) {
        if (qstrcmp(argv[i], "--version") == 0) { // without a display (CI smoke test)
            std::printf("hx-island %s\n", HX_ISLAND_VERSION);
            return 0;
        }
    }
    const IslandConfig cfg = IslandConfig::load();
    bool shooting = false;
    for (int i = 1; i < argc; ++i)
        shooting = shooting || qstrcmp(argv[i], "--screenshot-all") == 0;
    setupEnvironment(cfg, shooting);

    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("hx-island"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("HX-Island"));
    QGuiApplication::setApplicationVersion(QStringLiteral(HX_ISLAND_VERSION));
    QGuiApplication::setOrganizationName(QStringLiteral("HXLoLi"));
    QGuiApplication::setDesktopFileName(QStringLiteral("hx-island"));
    // QIcon(file) reads the PNG only when something asks for a pixmap (a task switcher, a portal dialog)
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/qt/qml/IslandUi/assets/hx-island.png")));
    QGuiApplication::setQuitOnLastWindowClosed(false);
    const AppOptions opt = parseOptions(app.arguments());
    if (opt.noLayerShell)
        disableLayerShell();

    hxui::init(app);
    QQmlEngine engine;
    engine.addImageProvider(QStringLiteral("appicon"), new AppIconProvider);
    engine.addImageProvider(QStringLiteral("art"), new ArtProvider);
    engine.addImageProvider(QStringLiteral("glow"), new GlowProvider);
    applyTheme(engine, cfg, opt.theme);
    FixtureHub *fixtures = nullptr;
    QObject *hub = makeHub(engine, opt, &fixtures);
    if (fixtures)
        QObject::connect(fixtures, &FixtureHub::settingsRequested, &app, &openSettings);
#ifdef ISLAND_REAL_HUB
    else if (auto *real = qobject_cast<ProviderHub *>(hub))
        QObject::connect(real, &ProviderHub::settingsRequested, &app, &openSettings);
#endif
    QObject *tray = makeTray(engine, cfg, opt);
    // screenshots never read or write the user's pin
    const QString pagerFile = opt.shooting() ? QDir::temp().filePath(QStringLiteral("hx-island-shots-pager.conf")) : QString();
    if (!pagerFile.isEmpty())
        QFile::remove(pagerFile);
    auto *pager = new PageFocus(pagerFile, &engine);
    auto *palette = new ArtPalette(&engine);
    auto *audio = new AudioLevels(&engine);
    QVariantMap props{{QStringLiteral("hub"), QVariant::fromValue(hub)},
                      {QStringLiteral("pager"), QVariant::fromValue<QObject *>(pager)},
                      {QStringLiteral("palette"), QVariant::fromValue<QObject *>(palette)},
                      {QStringLiteral("audio"), QVariant::fromValue<QObject *>(audio)},
                      {QStringLiteral("tray"), QVariant::fromValue(tray)},
                      {QStringLiteral("settings"), settingsOf(cfg)}};

    if (opt.shooting()) {
        audio->showStill(0.55, 0.5, {0.75f, 0.45f, 0.35f}); // screenshots have no output to listen to: a mid-loud song
        return runShots(app, engine, props, opt);
    }

    ReminderController reminder(hub);
    props.insert(QStringLiteral("controller"), QVariant::fromValue<QObject *>(&reminder));
    ScreenManager screens(&engine, props, &reminder, cfg);
    screens.start();
    if (fixtures && !opt.fixtures.isEmpty() && opt.reportMemorySec < 0) {
        fixtures->setLiveLevel(true);
        QTimer::singleShot(1500, fixtures, &FixtureHub::fireInterrupt); // the scene's urgency-3 card, if any
    }
    if (opt.reportMemorySec >= 0) {
        QTimer::singleShot(opt.reportMemorySec * 1000, &app, [] {
            std::printf("[memory] idle: %s\n", qPrintable(memoryReport()));
            std::fflush(stdout);
            QCoreApplication::quit();
        });
    }
    return app.exec();
}
