#include "ui/app_options.h"

#include <QCommandLineParser>

namespace island {

AppOptions parseOptions(const QStringList &args) {
    QCommandLineParser cli;
    cli.setApplicationDescription(QStringLiteral("HX-Island: 灵动岛"));
    cli.addHelpOption();
    cli.addVersionOption();
    const QCommandLineOption fixturesOpt(QStringLiteral("fixtures"), QStringLiteral("cards from DIR/cards.json"),
                                         QStringLiteral("dir"));
    const QCommandLineOption sceneOpt(QStringLiteral("scene"), QStringLiteral("fixture scene"), QStringLiteral("name"));
    const QCommandLineOption dirOpt(QStringLiteral("screenshot-dir"), QStringLiteral("where to write shots"),
                                    QStringLiteral("dir"));
    const QCommandLineOption allOpt(QStringLiteral("screenshot-all"), QStringLiteral("shoot every state and quit"));
    const QCommandLineOption themeOpt(QStringLiteral("theme"), QStringLiteral("dark, light or system"),
                                      QStringLiteral("mode"));
    const QCommandLineOption memOpt(QStringLiteral("report-memory"),
                                    QStringLiteral("print VmRSS after SEC seconds idle and quit"), QStringLiteral("sec"),
                                    QStringLiteral("3"));
    const QCommandLineOption plainOpt(QStringLiteral("no-layer-shell"), QStringLiteral("plain windows"));
    const QCommandLineOption settingsOpt(QStringLiteral("settings"),
                                         QStringLiteral("open the settings window (general, pages, weather, aiquota, providers, about)"),
                                         QStringLiteral("section"), QStringLiteral("general"));
    const QCommandLineOption settingsShotsOpt(QStringLiteral("settings-shots"),
                                              QStringLiteral("render every settings section to DIR and quit"), QStringLiteral("dir"));
    cli.addOptions({fixturesOpt, sceneOpt, dirOpt, allOpt, themeOpt, memOpt, plainOpt, settingsOpt, settingsShotsOpt});

    // --report-memory takes an optional value: a bare flag means 3 s
    QStringList argv = args;
    const qsizetype at = argv.indexOf(QStringLiteral("--report-memory"));
    if (at >= 0 && (at + 1 >= argv.size() || argv.at(at + 1).startsWith(QLatin1Char('-'))))
        argv.insert(at + 1, QStringLiteral("3"));
    // so does --settings: a bare flag opens 通用
    const qsizetype st = argv.indexOf(QStringLiteral("--settings"));
    if (st >= 0 && (st + 1 >= argv.size() || argv.at(st + 1).startsWith(QLatin1Char('-'))))
        argv.insert(st + 1, QStringLiteral("general"));
    cli.process(argv);

    AppOptions o;
    o.fixtures = cli.value(fixturesOpt);
    o.scene = cli.value(sceneOpt);
    o.shotDir = cli.value(dirOpt);
    o.shootAll = cli.isSet(allOpt);
    o.theme = cli.value(themeOpt);
    if (cli.isSet(memOpt))
        o.reportMemorySec = qMax(0, cli.value(memOpt).toInt());
    o.noLayerShell = cli.isSet(plainOpt);
    o.settings = cli.isSet(settingsOpt);
    o.settingsSection = cli.value(settingsOpt);
    o.settingsShots = cli.value(settingsShotsOpt);
    return o;
}

} // namespace island
