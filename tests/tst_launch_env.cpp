// Processes the island starts get the environment it was started with, not the variables it set for itself (#117)
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <QTest>

#include "core/provider.h"

using namespace island;

class TstLaunchEnv : public QObject {
    Q_OBJECT

    static QString childEnv(const QTemporaryDir &dir, bool viaCommand) {
        const QString out = dir.filePath(viaCommand ? QStringLiteral("cmd.env") : QStringLiteral("clean.env"));
        const QString script = QStringLiteral("env > '%1.tmp' && mv '%1.tmp' '%1'").arg(out);
        if (viaCommand)
            [&] { QVERIFY(launchDetached(QStringLiteral("sh -c \"%1\"").arg(script))); }();
        else
            [&] { QVERIFY(startDetachedClean(QStringLiteral("sh"), {QStringLiteral("-c"), script})); }();
        QFile f(out);
        [&] { QTRY_VERIFY_WITH_TIMEOUT(f.exists(), 5000); }();
        if (!f.open(QIODevice::ReadOnly))
            return {};
        return QString::fromLocal8Bit(f.readAll());
    }

private slots:
    void childrenGetTheOriginalEnvironment() {
        qunsetenv("QT_QUICK_CONTROLS_STYLE");
        qunsetenv("QSG_RENDER_LOOP");
        qputenv("QT_IM_MODULE", "fcitx");
        qputenv("QT_QPA_PLATFORM", "xcb");
        qunsetenv("QT_IM_MODULES");
        captureLaunchEnvironment();
        // what main() does for the island itself afterwards
        qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");
        qputenv("QSG_RENDER_LOOP", "basic");
        qputenv("QT_IM_MODULES", "wayland;fcitx");
        qunsetenv("QT_IM_MODULE");
        qunsetenv("QT_QPA_PLATFORM");

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        for (bool viaCommand : {false, true}) {
            const QString env = childEnv(dir, viaCommand);
            QVERIFY2(!env.isEmpty(), "child wrote nothing");
            QVERIFY(!env.contains(QLatin1String("QT_QUICK_CONTROLS_STYLE=")));
            QVERIFY(!env.contains(QLatin1String("QSG_RENDER_LOOP=")));
            QVERIFY(!env.contains(QLatin1String("QT_IM_MODULES=")));
            QVERIFY(env.contains(QLatin1String("QT_IM_MODULE=fcitx\n")));
            QVERIFY(env.contains(QLatin1String("QT_QPA_PLATFORM=xcb\n")));
        }
        const QProcessEnvironment e = launchEnvironment();
        QCOMPARE(e.value(QStringLiteral("QT_IM_MODULE")), QStringLiteral("fcitx"));
        QVERIFY(!e.contains(QStringLiteral("QSG_RENDER_LOOP")));
    }

    // a click handed over with an xdg-activation token: the child gets exactly that token, never the island's own
    void activationTokenReachesTheChild() {
        QProcessEnvironment start = QProcessEnvironment::systemEnvironment();
        start.insert(QStringLiteral("XDG_ACTIVATION_TOKEN"), QStringLiteral("spent-start-token"));
        captureLaunchEnvironment(start);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto run = [&](const QString &name, const QString &token, QString &env) {
            const QString out = dir.filePath(name);
            QVERIFY(launchDetached(QStringLiteral("sh -c \"env > '%1.tmp' && mv '%1.tmp' '%1'\"").arg(out), token));
            QFile f(out);
            QTRY_VERIFY_WITH_TIMEOUT(f.exists(), 5000);
            QVERIFY(f.open(QIODevice::ReadOnly));
            env = QString::fromLocal8Bit(f.readAll());
        };
        QString with, without;
        run(QStringLiteral("with.env"), QStringLiteral("tok-42"), with);
        run(QStringLiteral("without.env"), QString(), without);
        QVERIFY(with.contains(QLatin1String("XDG_ACTIVATION_TOKEN=tok-42\n")));
        QVERIFY(!without.contains(QLatin1String("XDG_ACTIVATION_TOKEN=")));
    }
};

QTEST_GUILESS_MAIN(TstLaunchEnv)
#include "tst_launch_env.moc"
