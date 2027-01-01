// The icons providers put on cards and actions, in one place so tests/tst_icons.cpp can check each one draws:
// a Lucide name from HX-UI-Qt's bundled set (Icons.names), "hx:face" / "hx:mic" (drawn by the island), or
// "app:<theme icon>" (an application's own icon from the icon theme, e.g. HX-Hako's hx-hako; the island falls back
// to the provider's glyph, island.js providerGlyph, when the theme has no such icon). A name outside these draws
// nothing, which is how the Hako card ended up blank ("archive" is not in the bundled set).
#pragma once

#include <QString>
#include <QStringList>

namespace island::icon {

inline const QString hako = QStringLiteral("app:hx-hako");
inline const QString media = QStringLiteral("music"); // a song without album art
inline const QString video = QStringLiteral("film");  // a video without a thumbnail
inline const QString pxy = QStringLiteral("app:hx-pxy"); // HX-Pxy's own icon (falls back to providerGlyph pxy); net is the line rate
inline const QString webx = QStringLiteral("server");
inline const QString top = QStringLiteral("app:com.hengxin666.HXTop"); // HX-Top's own icon (falls back to providerGlyph top)
inline const QString voice = QStringLiteral("hx:mic");
inline const QString reminder = QStringLiteral("bell");
inline const QString audio = QStringLiteral("volume-2");
inline const QString audioMuted = QStringLiteral("volume-x");
inline const QString net = QStringLiteral("arrow-up-down");
inline const QString agenda = QStringLiteral("calendar"); // the day's page, a meeting
inline const QString todo = QStringLiteral("circle-check");
inline const QString focus = QStringLiteral("timer");

// weather (weather_parse.cpp weatherIcon, the rain card, the weather page's rows)
inline QStringList weather() {
    return {QStringLiteral("sun"), QStringLiteral("moon"), QStringLiteral("cloud"), QStringLiteral("cloud-sun"),
            QStringLiteral("cloud-moon"), QStringLiteral("cloud-fog"), QStringLiteral("cloud-drizzle"),
            QStringLiteral("cloud-rain"), QStringLiteral("cloud-snow"), QStringLiteral("cloud-lightning"),
            QStringLiteral("umbrella"), QStringLiteral("droplets"), QStringLiteral("wind"), QStringLiteral("sunrise"),
            QStringLiteral("sunset"), QStringLiteral("thermometer"), QStringLiteral("map-pin")};
}
inline const QString shelf = QStringLiteral("package");
inline const QString clip = QStringLiteral("clipboard");
// the shelf's rows by file kind (shelf_provider.cpp)
inline const QStringList shelfFiles = {QStringLiteral("folder"), QStringLiteral("image"), QStringLiteral("file-music"),
                                       QStringLiteral("film"), QStringLiteral("file-text"), QStringLiteral("file")};

// the osd provider's glyphs (osd_event.cpp): volume, brightness, lock keys, input method, power, Bluetooth
inline QStringList osd() {
    return {QStringLiteral("volume"), QStringLiteral("volume-1"), QStringLiteral("volume-2"), QStringLiteral("volume-x"),
            QStringLiteral("sun"), QStringLiteral("sun-dim"), QStringLiteral("arrow-big-up"),
            QStringLiteral("arrow-big-up-dash"), QStringLiteral("hash"), QStringLiteral("languages"),
            QStringLiteral("keyboard"), QStringLiteral("plug-zap"), QStringLiteral("battery"),
            QStringLiteral("battery-low"), QStringLiteral("battery-medium"), QStringLiteral("battery-full"),
            QStringLiteral("bluetooth-connected"), QStringLiteral("bluetooth-off"), QStringLiteral("headphones"),
            QStringLiteral("mouse"), QStringLiteral("gamepad-2")};
}

// every icon a provider can put on a card or an action (the test walks this list)
inline QStringList all() {
    return QStringList{hako, media, video, pxy, webx, top, voice, reminder, audio, audioMuted, net, agenda, todo, focus,
            shelf, clip,
            // actions
            QStringLiteral("skip-back"), QStringLiteral("skip-forward"), QStringLiteral("play"), QStringLiteral("pause"),
            QStringLiteral("zap"), QStringLiteral("volume-x"), QStringLiteral("clock"), QStringLiteral("check"),
            QStringLiteral("save"), QStringLiteral("external-link"), QStringLiteral("x"), QStringLiteral("plus")}
           + weather() + shelfFiles + osd();
}

} // namespace island::icon
