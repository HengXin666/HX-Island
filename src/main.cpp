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
#include "ui/im_env.h"
#include "ui/island_config.h"
#include "ui/layer_shell.h"
#include "ui/xdg_activation.h"
#include "ui/plasma_windows.h"
#include "ui/edge_light_window.h"
#include "ui/memory_report.h"
#include "ui/page_focus.h"
#include "ui/page_registry.h"
#include "ui/reminder_controller.h"
#include "ui/screen_manager.h"
#include "ui/shooter.h"

#ifdef ISLAND_REAL_HUB
#include "core/bootstrap.h"
#include "core/provider.h"
#include "providers/messengers_provider.h"
#include "core/window_tasks.h"
#include "providers/notify_provider.h"
#include "core/tray_host.h"
#include "ui/fixture_tray.h"
#include "ui/settings_controller.h"
#include "ui/settings_window.h"
#include "ui/swap_check.h"
#include "ui/todo_cli.h"
#include "ui/tray_cli.h"
#include "ui/tray_icon_provider.h"
#endif

#include <HxUi/HxUi.h>

#include <QColor>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlContext>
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
    if (cfg.frameLog && qEnvironmentVariableIsEmpty("HX_ISLAND_FRAMELOG"))
        qputenv("HX_ISLAND_FRAMELOG", "1"); // [render] frameLog: trace a session without editing the unit's env
    if (qEnvironmentVariableIsEmpty("QSG_RENDER_LOOP"))
        qputenv("QSG_RENDER_LOOP", shooting ? "basic" : cfg.renderLoop.toLatin1());
    // HX-UI-Qt imports QtQuick.Controls.Basic itself; Basic loads no style images or fonts
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE"))
        qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");
    // 岛仔 sizes its text in px (theme.rs); QML writes px as pointSize * 0.75, which only holds at 96 logical dpi, so pin
    // the font dpi: a forced font DPI in KDE (forceFontDPI) no longer shifts the island's type (#118)
    if (qEnvironmentVariableIsEmpty("QT_FONT_DPI"))
        qputenv("QT_FONT_DPI", "96");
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
        // islandcore: providers from ~/.config/hx-island config; also the QML singleton Island.Hub. A weather section
        // from before #152 (ip_locate, a broken cities list, a city not in cities) is put right once, first
        Config::migrateFile();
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

#ifdef ISLAND_REAL_HUB
// --fixtures runs never touch the user's config: the settings window edits a temp copy of fixtures/settings-config.json
QString fixtureConfig(const QString &fixturesDir) {
    const QString tmp = QDir::temp().filePath(QStringLiteral("hx-island-fixture-config.json"));
    QFile::remove(tmp);
    QFile::copy(QDir(fixturesDir).filePath(QStringLiteral("settings-config.json")), tmp);
    QFile::setPermissions(tmp, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    return tmp;
}
#endif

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
    // before anything below exports island-only variables: children get the user's own environment (#117)
    captureLaunchEnvironment();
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
    // text fields (settings window) get the compositor's input method over Wayland text-input, never X11
    const ImEnvDecision ime = applyImEnvironment();

    QGuiApplication app(argc, argv);
    // the platform is chosen (the IM list stays, Qt re-reads it when the compositor re-announces text-input);
    // commands the island starts get the environment captured at the top of main(), not these values
    for (const auto &[name, value] : ime.set)
        if (name == "QT_QPA_PLATFORM")
            qunsetenv(name.constData());
    QGuiApplication::setApplicationName(QStringLiteral("hx-island"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("HX-Island"));
    QGuiApplication::setApplicationVersion(QStringLiteral(HX_ISLAND_VERSION));
    QGuiApplication::setOrganizationName(QStringLiteral("HXLoLi"));
    QGuiApplication::setDesktopFileName(QStringLiteral("hx-island"));
    // QIcon(file) reads the PNG only when something asks for a pixmap (a task switcher, a portal dialog)
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/qt/qml/IslandUi/assets/hx-island.png")));
    QGuiApplication::setQuitOnLastWindowClosed(false);
    CleanUrlOpener::install(&app);
    installXdgActivation(&app); // tokens for the apps a notification click hands focus to
    const AppOptions opt = parseOptions(app.arguments());
#ifdef ISLAND_REAL_HUB
    if (opt.fixtures.isEmpty() && !opt.shooting())
        if (const auto rc = guardSwapStartup())
            return *rc;
#endif
    if (opt.noLayerShell)
        disableLayerShell();

    hxui::init(app);
#ifdef ISLAND_REAL_HUB
    if (opt.settings && opt.fixtures.isEmpty() && opt.settingsShots.isEmpty()) {
        switch (askRunningIslandToOpenSettings(opt.settingsSection)) {
        case SettingsAsk::Opened:
            return 0;
        case SettingsAsk::Refused:
            std::fprintf(stderr, "hx-island: 正在运行的岛没有接受打开设置 (旧版本?), 重启岛后再试\n");
            return 1;
        case SettingsAsk::NoIsland:
            break; // start the island with the window open
        }
    }
#endif
    QQmlEngine engine;
    engine.addImageProvider(QStringLiteral("appicon"), new AppIconProvider);
    engine.addImageProvider(QStringLiteral("art"), new ArtProvider);
    engine.addImageProvider(QStringLiteral("glow"), new GlowProvider);
    applyTheme(engine, cfg, opt.theme);
#ifdef ISLAND_REAL_HUB
    if (!opt.settingsShots.isEmpty()) {
        SettingsWindow shots(&engine, fixtureConfig(opt.fixtures.isEmpty() ? QStringLiteral("fixtures") : opt.fixtures));
        return shots.shoot(opt.settingsShots) ? 2 : 0;
    }
#endif
    FixtureHub *fixtures = nullptr;
    QObject *hub = makeHub(engine, opt, &fixtures);
    // the pages the island shows: on (页面管理) and with content, live from the hub (page_registry.h). One list for
    // the pager, the page dots and settings, so a context property every window of this engine sees
    auto *pageRegistry = new PageRegistry(&engine);
    pageRegistry->setHub(hub);
    engine.rootContext()->setContextProperty(QStringLiteral("PageRegistry"), pageRegistry);
#ifdef ISLAND_REAL_HUB
    // the settings window: the weather card's 去设置, the tray drawer's 设置…, hx-island --settings (also from a
    // second process, over D-Bus); config.json changes (the window's writes, hand edits) apply live
    SettingsWindow *settingsWindow = nullptr;
    if (!opt.shooting()) {
        const QString configPath = fixtures ? fixtureConfig(opt.fixtures) : Config::defaultPath();
        settingsWindow = new SettingsWindow(&engine, configPath, &app);
        if (!fixtures)
            (new SettingsService(settingsWindow))->exportOnBus();
        const auto open = [settingsWindow](const QString &section) { settingsWindow->open(section); };
        if (fixtures) {
            QObject::connect(fixtures, &FixtureHub::settingsRequested, settingsWindow, open);
        } else if (auto *real = qobject_cast<ProviderHub *>(hub)) {
            QObject::connect(real, &ProviderHub::settingsRequested, settingsWindow, open);
            auto *watcher = new ConfigWatcher(Config::load(configPath), configPath, &app);
            // 消息提醒's status line reads the notify provider itself (接管中 / 镜像中 / 未连接), never the config
            SettingsController *ctl = settingsWindow->controller();
            const auto hookNotify = [real, ctl] {
                if (auto *n = qobject_cast<NotifyProvider *>(real->provider(QStringLiteral("notify"))))
                    QObject::connect(n, &NotifyProvider::monitoringChanged, ctl, &SettingsController::refreshNotifyState,
                                     Qt::UniqueConnection);
                ctl->refreshNotifyState();
            };
            ctl->setNotifyProbe([real] {
                auto *n = qobject_cast<NotifyProvider *>(real->provider(QStringLiteral("notify")));
                return !n ? QStringLiteral("off") : n->serving() ? QStringLiteral("serving")
                                                 : n->monitoring() ? QStringLiteral("mirror") : QStringLiteral("none");
            });
            hookNotify();
            QObject::connect(watcher, &ConfigWatcher::changed, real,
                             [real, hookNotify](const Config &next, const Config &previous) {
                                 applyConfig(real, next, previous);
                                 hookNotify();
                             });
        }
        if (opt.settings)
            QTimer::singleShot(0, settingsWindow, [settingsWindow, section = opt.settingsSection] { settingsWindow->open(section); });
    }
#endif
    QObject *tray = makeTray(engine, cfg, opt);
    // WeChat / QQ instances for the 消息 pill (context property `messengers`, messengers_provider.h): the fixture with
    // --fixtures or HX_ISLAND_FAKE_MESSENGERS=1, else the session bus; null without islandcore
    QObject *messengers = nullptr;
#ifdef ISLAND_REAL_HUB
    messengers = MessengersProvider::create(opt.fixtures, &engine);
#endif
    engine.rootContext()->setContextProperty(QStringLiteral("messengers"), messengers);
    // the left rail's 运行中的程序 (core/window_tasks.h): the fixture with --fixtures or HX_ISLAND_FAKE_WINDOWS=1, else
    // KWin's window list read over org_kde_plasma_window_management (ui/plasma_windows.h); null without islandcore
    QObject *windows = nullptr;
#ifdef ISLAND_REAL_HUB
    {
        auto *tasks = WindowTasks::create(opt.fixtures, &engine);
        installPlasmaWindows(&app, tasks);
        windows = tasks;
    }
#endif
    // screenshots never read or write the user's pin
    const QString pagerFile = opt.shooting() ? QDir::temp().filePath(QStringLiteral("hx-island-shots-pager.conf")) : QString();
    if (!pagerFile.isEmpty())
        QFile::remove(pagerFile);
    auto *pager = new PageFocus(pagerFile, &engine);
#ifdef ISLAND_REAL_HUB
    if (settingsWindow) // 打开 on a feature card in the settings window: the island shows that page when it opens
        QObject::connect(settingsWindow->controller(), &SettingsController::pageRequested, pager,
                         [pager](const QString &key) { pager->choose(QStringLiteral("dz:") + key); });
#endif
    // the music ambient light's strips on the screen edges (#v1): layer-shell surfaces, Wayland only
    qmlRegisterType<EdgeLightWindow>("HxIsland.Ambient", 1, 0, "EdgeLightWindow");
    auto *palette = new ArtPalette(&engine);
    auto *audio = new AudioLevels(&engine);
    QVariantMap props{{QStringLiteral("hub"), QVariant::fromValue(hub)},
                      {QStringLiteral("pager"), QVariant::fromValue<QObject *>(pager)},
                      {QStringLiteral("palette"), QVariant::fromValue<QObject *>(palette)},
                      {QStringLiteral("audio"), QVariant::fromValue<QObject *>(audio)},
                      {QStringLiteral("tray"), QVariant::fromValue(tray)},
                      {QStringLiteral("settings"), settingsOf(cfg)}};
    // 消息 (WeChat / QQ): the island reads the `messengers` provider (the fixture with --fixtures /
    // HX_ISLAND_FAKE_MESSENGERS=1) as its own property; without islandcore it stays null and the 消息 UI hides
    if (messengers)
        props.insert(QStringLiteral("messengers"), QVariant::fromValue(messengers));
    if (windows)
        props.insert(QStringLiteral("windows"), QVariant::fromValue(windows));

    if (opt.shooting()) {
        audio->showStill(0.55, 0.5, {0.75f, 0.45f, 0.35f}); // screenshots have no output to listen to: a mid-loud song
        return runShots(app, engine, props, opt);
    }

#ifdef ISLAND_REAL_HUB
    // the settings window's values, read live by the island (音乐 > 氛围光: music.ambient.*)
    props.insert(QStringLiteral("prefs"), QVariant::fromValue<QObject *>(settingsWindow ? settingsWindow->controller() : nullptr));
#endif
    ReminderController reminder(hub);
    props.insert(QStringLiteral("controller"), QVariant::fromValue<QObject *>(&reminder));
    ScreenManager screens(&engine, props, &reminder, cfg);
    screens.start();
#ifdef ISLAND_REAL_HUB
    if (opt.fixtures.isEmpty())
        QTimer::singleShot(0, &app, confirmSwapOnBus);
#endif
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
