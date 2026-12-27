// Which screen's island shows the live activities: the output of the focused window. Header only (QtCore), shared by
// the window side (ScreenManager) and tests/tst_hub.cpp.
//   reported  what KWin said: the hx-island KWin script's SetActiveOutput(name), or KWin's activeOutputName() at start
//   hovered   fallback when KWin never said: the screen whose island the pointer last entered ([island] allScreens,
//             the only mode with an island on more than one screen)
//   primary   QGuiApplication::primaryScreen()
// The first of these that is a connected screen wins; else the first screen; empty when there are no screens.
#pragma once

#include <QString>
#include <QStringList>

namespace island {

struct ActiveOutputInputs {
    QStringList screens;
    QString reported;
    QString hovered;
    QString primary;
};

inline QString pickActiveOutput(const ActiveOutputInputs &in) {
    for (const QString &name : {in.reported, in.hovered, in.primary})
        if (!name.isEmpty() && in.screens.contains(name))
            return name;
    return in.screens.value(0);
}

} // namespace island
