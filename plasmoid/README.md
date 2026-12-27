# HX Tray (Plasma 6 widget)

The tray items you use most, on the panel where Plasma's tray icons used to be; every other item is one click away in a popup. It is for panels whose StatusNotifierItems were hidden from Plasma's own tray (`hx-island tray --hide-in-plasma`).

- Items come from Plasma's own StatusNotifierItem host (`StatusNotifierModel`), so the widget starts no host and polls nothing.
- Left click, middle click, scroll and right click go to the item over D-Bus as in Plasma's tray; an item's dbusmenu opens inside the popup.
- Each click is counted (LocalStorage, shared by all panels). The panel row shows the pinned items, then the most used ones, `inlineCount` in all (default 4). An item asking for attention joins the row while it asks, so nothing waits unseen behind the button. Pinned and hidden items are set in the widget's settings.
- The grid button opens the popup. It is not an arrow, so it never looks like the `^` of Plasma's tray beside it.

Pure QML; nothing to build.

## Install

```sh
kpackagetool6 --type Plasma/Applet -i plasmoid/io.github.hengxin666.hxisland.tray   # -u to update
```

Then add "HX Tray" from Add Widgets, or put it right before the system tray on every panel that has one:

```sh
qdbus6 org.kde.plasmashell /PlasmaShell evaluateScript "$(sed 's/@HIDDEN@//' plasmoid/tools/place.js)"
qdbus6 org.kde.plasmashell /PlasmaShell evaluateScript "$(cat plasmoid/tools/check.js)"   # read-only
```

`@HIDDEN@` takes comma separated item ids the new widgets should never show. Remove with `kpackagetool6 --type Plasma/Applet -r io.github.hengxin666.hxisland.tray` after taking the widget off the panels.

## Test

```sh
qmltestrunner -input plasmoid/tests              # ranking: pinned, most used, stable order
plasmoid/tools/shell.sh /tmp/shots               # real plasmashell on a hidden Xvfb display; THEME=dark
```

`shell.sh` never touches the desktop you are on. It starts plasmashell with its own config on Xvfb, a bottom panel whose tray hides every item, fake items from `tools/fake_sni.py`, then runs `place.js` and `check.js` and writes `before.png`, `after.png`, `popup.png`, `menu.png`, `check.txt` and `sni.log` (every call the fake items received). It needs Xvfb, xdotool, ImageMagick, python3-dbus and python3-gi.
