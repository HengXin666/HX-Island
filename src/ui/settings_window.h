// SettingsWindow: the one settings window of this island (qml/settings/SettingsWindow.qml), made when it is first
// asked for and destroyed when it is closed (the island's idle memory stays where it was). open() on an open window
// only switches the section and raises it. The D-Bus object SettingsService lets `hx-island --settings` ask a
// running island to open it instead of starting a second island:
//   org.hx.Island1 /org/hx/Island1/Settings org.hx.Island1.Settings.Open(s section)
#pragma once

#include <QObject>
#include <QPointer>
#include <QString>

class QQmlEngine;
class QQuickWindow;

namespace island {

class SettingsController;

class SettingsWindow : public QObject {
    Q_OBJECT
public:
    SettingsWindow(QQmlEngine *engine, const QString &configPath, QObject *parent = nullptr);

    QQuickWindow *window() const { return m_window; }
    SettingsController *controller() const { return m_controller; }

    // a section (SettingsController::section) or a page key (the gear); empty keeps the section
    void open(const QString &section = {});
    // screenshots: every section to dir/settings-<section>.png, then returns the failures
    int shoot(const QString &dir);

private:
    QQmlEngine *m_engine; // the island's: only its Theme's accent is read (the window runs in an engine of its own)
    SettingsController *m_controller;
    QPointer<QQuickWindow> m_window;
};

class SettingsService : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.hx.Island1.Settings")
public:
    explicit SettingsService(SettingsWindow *window);
    // on the session bus beside the island's own org.hx.Island1 (registers the name when the dbus provider is off)
    bool exportOnBus();
public slots:
    Q_SCRIPTABLE void Open(const QString &section);

private:
    SettingsWindow *m_window;
};

// `hx-island --settings [section]` asks an island already running: Opened (this process then quits), NoIsland (start
// one with the window open), Refused (an island runs but did not take it, an older build: never start a second one)
enum class SettingsAsk { Opened, NoIsland, Refused };
SettingsAsk askRunningIslandToOpenSettings(const QString &section);

} // namespace island
