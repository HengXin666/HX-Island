// The settings window, its D-Bus door and the --settings client (settings_window.h)
#include "ui/settings_window.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDir>
#include <QEventLoop>
#include <QGuiApplication>
#include <QImage>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QTimer>

#include <cstdio>

#include "ui/settings_controller.h"

namespace island {

namespace {

const QString kService = QStringLiteral("org.hx.Island1");
const QString kPath = QStringLiteral("/org/hx/Island1/Settings");
const QString kIface = QStringLiteral("org.hx.Island1.Settings");

} // namespace

SettingsWindow::SettingsWindow(QQmlEngine *engine, const QString &configPath, QObject *parent)
    : QObject(parent), m_engine(engine), m_controller(new SettingsController(configPath, this)) {}

void SettingsWindow::open(const QString &section) {
    if (!section.isEmpty())
        m_controller->setSection(section);
    if (!m_window) {
        // its own QML engine, so its own HxUi Theme: 主题 (general.settings_theme) themes this window only and the
        // island's Theme is never touched (one engine = one Theme singleton). The island's accent is copied over once;
        // the engine goes with the window, so nothing of it stays while the island idles
        auto *engine = new QQmlEngine(this);
        if (m_engine) {
            QObject *island = m_engine->singletonInstance<QObject *>("HxUi", "Theme");
            QObject *own = engine->singletonInstance<QObject *>("HxUi", "Theme");
            if (island && own)
                own->setProperty("brandOverride", island->property("brandOverride"));
        }
        QQmlComponent component(engine, QStringLiteral("IslandUi"), QStringLiteral("SettingsWindow"));
        QObject *obj = component.createWithInitialProperties({{QStringLiteral("controller"), QVariant::fromValue<QObject *>(m_controller)}});
        m_window = qobject_cast<QQuickWindow *>(obj);
        if (!m_window) {
            qWarning("[settings] cannot make the window: %s", qPrintable(component.errorString()));
            delete obj;
            engine->deleteLater();
            return;
        }
        QQmlEngine::setObjectOwnership(m_window, QQmlEngine::CppOwnership);
        connect(m_window, &QObject::destroyed, engine, &QObject::deleteLater);
        // closed = gone: the next open makes a fresh one, nothing is kept around while the island idles
        connect(m_window, &QWindow::visibleChanged, this, [this](bool visible) {
            if (!visible && m_window)
                m_window->deleteLater();
        });
    }
    m_window->show();
    m_window->raise();
    m_window->requestActivate();
}

int SettingsWindow::shoot(const QString &dir) {
    QDir().mkpath(dir);
    const qreal dpr = qApp->devicePixelRatio();
    const QString suffix = dpr > 1.5 ? QStringLiteral("@2x") : QString();
    int failures = 0;
    // every section in both themes (shotTheme overrides general.settings_theme; the PageHost builds synchronously).
    // 置物架 shows only while its page is on: the fixture config turns it on
    const QStringList sections{QStringLiteral("general"), QStringLiteral("appearance"), QStringLiteral("pages"),
                               QStringLiteral("notify"),  QStringLiteral("music"),      QStringLiteral("focus"),
                               QStringLiteral("shelf"),   QStringLiteral("quota"),      QStringLiteral("calendar"),
                               QStringLiteral("weather"), QStringLiteral("about")};
    // the island's Theme must not follow the window's (it runs in its own engine): checked on every shot
    QObject *islandTheme = m_engine ? m_engine->singletonInstance<QObject *>("HxUi", "Theme") : nullptr;
    const QString islandMode = islandTheme ? islandTheme->property("mode").toString() : QString();
    for (const QString &mode : {QStringLiteral("dark"), QStringLiteral("light")}) {
        for (const QString &s : sections) {
            open(s);
            if (!m_window)
                return 1;
            m_window->setProperty("shotTheme", mode);
            QEventLoop wait;
            QTimer::singleShot(500, &wait, &QEventLoop::quit);
            wait.exec();
            if (islandTheme && islandTheme->property("mode").toString() != islandMode) {
                qWarning("[settings] the island's Theme.mode changed to %s with the window open",
                         qPrintable(islandTheme->property("mode").toString()));
                ++failures;
            }
            const QImage img = m_window->grabWindow();
            const QString file = QDir(dir).filePath(QStringLiteral("settings-%1-%2%3.png").arg(mode, s, suffix));
            if (img.isNull() || !img.save(file)) {
                qWarning("[settings] shot %s failed", qPrintable(file));
                ++failures;
            } else {
                std::printf("[settings] %s %dx%d\n", qPrintable(file), img.width(), img.height());
            }
        }
    }
    return failures;
}

SettingsService::SettingsService(SettingsWindow *window) : QObject(window), m_window(window) {}

bool SettingsService::exportOnBus() {
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return false;
    if (!bus.registerObject(kPath, this, QDBusConnection::ExportScriptableSlots))
        return false;
    // the dbus provider registers the same name; registering it again from the same connection is a no-op
    const auto owner = bus.interface()->serviceOwner(kService);
    if (!owner.isValid() || owner.value() != bus.baseService())
        bus.registerService(kService);
    return true;
}

void SettingsService::Open(const QString &section) { m_window->open(section); }

SettingsAsk askRunningIslandToOpenSettings(const QString &section) {
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || !bus.interface()->isServiceRegistered(kService).value())
        return SettingsAsk::NoIsland;
    QDBusMessage call = QDBusMessage::createMethodCall(kService, kPath, kIface, QStringLiteral("Open"));
    call << section;
    const QDBusMessage reply = bus.call(call, QDBus::Block, 3000);
    return reply.type() == QDBusMessage::ReplyMessage ? SettingsAsk::Opened : SettingsAsk::Refused;
}

} // namespace island
