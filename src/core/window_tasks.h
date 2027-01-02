// The left rail's 运行中的程序 (running windows) source: the open application windows, the foreground one marked,
// read-only from KWin's org_kde_plasma_window_management (the same protocol Plasma's LibTaskManager / task bar reads;
// src/ui/plasma_windows.cpp feeds it) or from a fixture (HX_ISLAND_FAKE_WINDOWS=1 / --fixtures: windows.json).
// Nothing here writes KWin config or loads scripts; the only request ever sent is "activate this window" on a click.
// QML-facing (context property `windows`):
//   windows.windows: [{ id, title, appId, icon ("" | theme name | absolute path), active, minimized }] in the order
//                    the windows appeared (a task bar's order), the island itself and skip-taskbar windows left out
//   windows.available: a source is feeding the list (false off Plasma Wayland: the rail says so instead of a list)
//   windows.activate(id)
#pragma once

#include <QList>
#include <QObject>
#include <QVariantList>
#include <functional>

namespace island {

// one window as the compositor describes it
struct WindowState {
    QString id;        // the compositor's uuid
    QString title;
    QString appId;     // desktop-entry id or Wayland app_id, e.g. "org.kde.dolphin"
    QString themedIcon; // the themed icon name KWin sends, may be empty
    qint64 pid = 0;
    quint32 flags = 0; // org_kde_plasma_window_management.state bits
    bool mapped = true;
    quint64 seq = 0;   // order of appearance
};

namespace winstate {
constexpr quint32 kActive = 0x1;
constexpr quint32 kMinimized = 0x2;
constexpr quint32 kSkipTaskbar = 0x1000;
constexpr quint32 kSkipSwitcher = 0x40000;
} // namespace winstate

// the rail's rows from the compositor's windows: mapped, on the task bar, not ours (selfPid), in appearance order.
// iconFor resolves an icon when KWin sent no themed one (desktop entry by process / app id); may be empty
QVariantList windowRows(QList<WindowState> states, qint64 selfPid,
                        const std::function<QString(const WindowState &)> &iconFor = {});

class WindowTasks : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList windows READ windows NOTIFY windowsChanged)
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
public:
    explicit WindowTasks(QObject *parent = nullptr);
    // the fixture with HX_ISLAND_FAKE_WINDOWS=1 or a fixtures dir (its windows.json, else the bundled one), else an
    // empty list a backend (installPlasmaWindows) fills
    static WindowTasks *create(const QString &fixturesDir, QObject *parent);
    static WindowTasks *fromFixture(const QString &file, QObject *parent);

    QVariantList windows() const { return rows_; }
    bool available() const { return available_; }
    bool fake() const { return fake_; }
    Q_INVOKABLE void activate(const QString &id);

    // backend side
    void setAvailable(bool on);
    void upsert(const WindowState &w);   // new or changed window
    void remove(const QString &id);
    std::function<void(const QString &id)> activator; // sends the activate request; unset in the fixture

signals:
    void windowsChanged();
    void availableChanged();

private:
    void publish();
    QList<WindowState> states_;
    QVariantList rows_;
    QHash<qint64, QString> iconCache_;
    quint64 seq_ = 0;
    bool available_ = false;
    bool fake_ = false;
};

} // namespace island
