// The OSD provider's sources: each wakes only on its own event (a D-Bus signal, a line from pactl, an evdev LED
// event) and sends an OsdEvent when something the user did changed; the first reading is the baseline, not an event.
// None runs a periodic timer; the single-shot ones are pactl's restart back-off and the evdev rescan after a plug.
//   PactlVolume       pactl subscribe (PulseAudio / pipewire-pulse); on a sink change: pactl --format=json list sinks
//   ScreenBrightness  org.kde.ScreenBrightness BrightnessChanged (Plasma 6.2+), per display, label and max read once
//   LockLeds          /dev/input/event* EV_LED (the input group may read them, no root), EVIOCSMASK so key presses
//                     never reach the island
//   FcitxIm           fcitx5 org.fcitx.Fcitx.InputContext1 CurrentIM, seen through a monitor connection (the signal is
//                     sent to the focused app only)
//   UPowerWatch       UPower OnBattery and the DisplayDevice WarningLevel (system bus)
//   BluezWatch        BlueZ Device1 Connected and Battery1 Percentage (system bus)
#pragma once

#include <QDBusConnection>
#include <QDBusObjectPath>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <QVariantMap>

#include <functional>

#include "osd_event.h"

class QDBusMessage;
class QFileSystemWatcher;
class QProcess;
class QSocketNotifier;

namespace island {

class OsdSource : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
signals:
    void event(const island::OsdEvent &e);
};

class PactlVolume : public OsdSource {
    Q_OBJECT
public:
    explicit PactlVolume(QString program, QObject *parent = nullptr);
    ~PactlVolume() override;
    // a reading of the default sink: an event when it is the same sink as before and its level or mute moved
    void take(const QString &defaultSink, const QList<PaSink> &sinks);

private:
    void subscribe();
    void query();
    void run(const QStringList &args, std::function<void(const QByteArray &)> done);

    QString m_program;
    QProcess *m_sub = nullptr;
    QProcess *m_query = nullptr;
    QTimer m_retry;
    int m_backoffMs = 2000;
    bool m_dirty = false;
    bool m_needDefault = true;
    QString m_default;
    PaSink m_last;
};

class ScreenBrightness : public OsdSource {
    Q_OBJECT
public:
    explicit ScreenBrightness(QDBusConnection bus, QObject *parent = nullptr);
    void take(const QString &display, int value);

private slots:
    void onChanged(const QString &display, int value, const QString &client, const QString &context);
    void onRange(const QString &display, int max, int value);

private:
    struct Display {
        QString label;
        int max = 0;
        int percent = -1;
    };
    QDBusConnection m_bus;
    QHash<QString, Display> m_displays;
    QHash<QString, int> m_pending; // display -> value while its label and max are read
};

class LockLeds : public OsdSource {
    Q_OBJECT
public:
    explicit LockLeds(QString dir = QStringLiteral("/dev/input"), QObject *parent = nullptr);
    ~LockLeds() override;
    // an LED changed on some keyboard; every keyboard reports the same change, so only a new state is an event
    void take(int led, bool lit);

private:
    void scan();
    void readable(int fd);
    void drop(int fd);

    QString m_dir;
    QFileSystemWatcher *m_watch = nullptr;
    QTimer m_rescan;
    QHash<int, QSocketNotifier *> m_fds;
    QSet<QString> m_seen; // device nodes already open (or not a keyboard with LEDs)
    int m_caps = -1;      // -1 unknown, 0 off, 1 on
    int m_num = -1;
    bool m_deniedLogged = false;
};

class FcitxIm : public OsdSource {
    Q_OBJECT
public:
    explicit FcitxIm(QObject *parent = nullptr);
    ~FcitxIm() override;
    void take(const QString &name, const QString &uniqueName);

private slots:
    void onCurrentIM(const QString &name, const QString &uniqueName, const QString &langCode);

private:
    QString m_connName;
    QString m_current;
};

class UPowerWatch : public OsdSource {
    Q_OBJECT
public:
    explicit UPowerWatch(QDBusConnection bus, QObject *parent = nullptr);
    // what UPower reported; keys as its properties (OnBattery, Percentage, WarningLevel). Baseline until both the
    // daemon's and the display device's first readings are in
    void takeDaemon(const QVariantMap &props);
    void takeDisplay(const QVariantMap &props);

signals:
    // the display device's charge for the resident bar's 电脑电量 (general.show_battery): percent 0-100, or -1 when
    // there is no battery (a desktop); charging while on mains. Emitted when either changes
    void level(int percent, bool charging);

private slots:
    void onDaemon(const QString &iface, const QVariantMap &changed, const QStringList &invalidated);
    void onDisplay(const QString &iface, const QVariantMap &changed, const QStringList &invalidated);

private:
    QDBusConnection m_bus;
    int m_onBattery = -1;
    int m_percent = -1;
    int m_warning = -1;
    int m_levelSent = -2;
    bool m_chargingSent = false;
    void sendLevel();
};

class BluezWatch : public OsdSource {
    Q_OBJECT
public:
    explicit BluezWatch(QDBusConnection bus, QObject *parent = nullptr);
    // one object's interface properties (org.bluez.Device1 / org.bluez.Battery1); baseline = the first reading
    void take(const QString &path, const QString &iface, const QVariantMap &props, bool baseline, qint64 now);

private slots:
    void onProps(const QString &iface, const QVariantMap &changed, const QStringList &invalidated,
                 const QDBusMessage &msg);
    void onAdded(const QDBusMessage &msg);
    void onRemoved(const QDBusObjectPath &path, const QStringList &ifaces);

private:
    struct Device {
        QString name;
        QString icon;
        bool connected = false;
        int percent = -1;
        qint64 connectedAt = 0;
    };
    void emitDevice(const Device &d, OsdKind kind);
    QDBusConnection m_bus;
    QHash<QString, Device> m_devices;
};

} // namespace island
