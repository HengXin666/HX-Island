// Input method environment for the settings window's text fields on Plasma Wayland. The owner's session exports
// QT_IM_MODULE=fcitx (and XMODIFIERS=@im=fcitx), but the AppImage's Qt has no fcitx plugin unless the build host had
// fcitx5-qt6, so the fields got no input method at all. On Wayland the compositor already speaks text-input-v3
// (KWin with Fcitx 5 as its virtual keyboard), and Qt's wayland plugin implements it without any plugin: the
// decision below puts "wayland" first and keeps the requested module as the fallback. Nothing here is X11: on Wayland
// QT_QPA_PLATFORM is pinned to wayland so Qt never falls back to xcb (the AppImage does not ship it either).
//   applyImEnvironment() before QGuiApplication; decideImEnvironment() is the pure part (tests/tst_im_env.cpp)
#pragma once

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>

namespace island {

struct ImEnvInput {
    QString qpaPlatform;      // QT_QPA_PLATFORM
    QString waylandDisplay;   // WAYLAND_DISPLAY
    QString sessionType;      // XDG_SESSION_TYPE
    QString imModule;         // QT_IM_MODULE
    QString imModules;        // QT_IM_MODULES (Qt >= 6.7 reads this list before QT_IM_MODULE)
    int qtVersion = 0;        // runtime Qt, as QT_VERSION_CHECK
    bool requestedPluginPresent = false; // a platforminputcontexts plugin for imModule is installed
};

struct ImEnvDecision {
    bool wayland = false;
    // env changes in order: second is the new value, a null QString means unset
    QList<QPair<QByteArray, QString>> set;
    QString mode;   // what Qt will use: "wayland;fcitx", "wayland", "fcitx", "none"
    QString reason; // one line for the log
};

ImEnvDecision decideImEnvironment(const ImEnvInput &in);

// Reads the real environment, applies the decision, logs "[ime] ...". Call before QGuiApplication.
ImEnvDecision applyImEnvironment();
// true when a platforminputcontexts plugin answering `key` (fcitx, fcitx5, ibus, ...) is installed beside the
// executable (AppImage: usr/plugins), in Qt's plugin dir or in QT_PLUGIN_PATH
bool imPluginPresent(const QString &key);

} // namespace island
