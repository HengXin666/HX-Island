// OSD events: what the system just did (volume, brightness, a lock key, the input method, power, a Bluetooth device)
// and the short-lived island card each one becomes. Pure functions: the sources (osd_sources.h) only fill OsdEvent
//   osdCard({OsdKind::Volume, 45, false, "扬声器"}, now) -> Card osd/notice "音量" 45% volume-1
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

#include "../core/card.h"

namespace island {

enum class OsdKind { Volume, Brightness, CapsLock, NumLock, InputMethod, Power, LowBattery, Bluetooth, BluetoothLow };

struct OsdEvent {
    OsdKind kind = OsdKind::Volume;
    int percent = -1;  // 0..100 (volume may pass 100), -1 unknown
    bool on = false;   // Volume: muted; CapsLock / NumLock: lit; Power: on mains; Bluetooth: connected
    QString name;      // the sink, display, input method or device as the user knows it
    QString icon;      // Bluetooth: BlueZ Device1.Icon ("audio-headset"); InputMethod: fcitx unique name
    bool operator==(const OsdEvent &) const = default;
};

// The one card the provider shows: a newer event replaces it
inline constexpr char kOsdCardId[] = "osd/notice";

// config.json providers.osd key that turns this kind off ("volume", "brightness", "locks", "input_method", "power",
// "bluetooth")
QString osdSetting(OsdKind kind);
// how long the card stays: base for the quick ones (volume, brightness, locks, input method), twice that for power
// and Bluetooth, which carry a name and a level to read
int osdLingerMs(OsdKind kind, int baseMs);
// the letter box an input method shows in the notice: 中 / EN / あ / 한, else the first letters of its name
QString imBadge(const QString &uniqueName, const QString &name);
Card osdCard(const OsdEvent &e, qint64 now);

// pactl subscribe prints one line per event: "Event 'change' on sink #56", "Event 'change' on server #-1"
enum class PaChange { None, Sink, Server };
PaChange parsePactlEvent(const QByteArray &line);

struct PaSink {
    QString name;        // node name, as pactl get-default-sink prints it
    QString description; // what the user sees ("Built-in Audio 模拟立体声")
    int percent = -1;    // the loudest channel
    bool mute = false;
    bool operator==(const PaSink &) const = default;
};
// pactl --format=json list sinks; entries without a name are skipped
QList<PaSink> parsePactlSinks(const QByteArray &json);

// a Lucide glyph for a BlueZ device icon ("audio-headset" -> headphones, "input-mouse" -> mouse)
QString bluezGlyph(const QString &bluezIcon, bool connected);
QString batteryGlyph(int percent);

} // namespace island
