#!/bin/bash
# Real plasmashell on a hidden X display (Xvfb), never the desktop you are on: a bottom panel with a system tray
# whose StatusNotifierItems are hidden (as hx-island tray --hide-in-plasma leaves it; Plasma 6.8 reads the applet's
# General group, older Plasma an inner containment, so both are written), fake items from fake_sni.py,
# then tools/place.js adds HX Tray. Writes before.png, after.png, popup.png, menu.png, check.txt and sni.log to OUT.
# KEY=disabledStatusNotifiers writes the ids there instead of hiddenItems (what Plasma's own tray drops entirely).
#   THEME=dark plasmoid/tools/shell.sh /tmp/shots
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
PKG=$HERE/../io.github.hengxin666.hxisland.tray
OUT=$(mkdir -p "$1" && cd "$1" && pwd)
T=$(mktemp -d)
export DISPLAY=:${XDISP:-95} XDG_CONFIG_HOME=$T/config XDG_DATA_HOME=$T/data XDG_CACHE_HOME=$T/cache
export XDG_RUNTIME_DIR=$T/run FAKE_SNI_LOG=$OUT/sni.log
mkdir -p $XDG_CONFIG_HOME $XDG_DATA_HOME $XDG_RUNTIME_DIR && chmod 700 $XDG_RUNTIME_DIR && : > $FAKE_SNI_LOG
scheme=BreezeLight icons=breeze desk=breeze-light
[ "${THEME:-light}" = dark ] && scheme=BreezeDark icons=breeze-dark desk=breeze-dark
{ cat /usr/share/color-schemes/$scheme.colors; printf '\n[General]\nColorScheme=%s\n[Icons]\nTheme=%s\n' $scheme $icons; } > $XDG_CONFIG_HOME/kdeglobals
printf '[Theme]\nname=%s\n' $desk > $XDG_CONFIG_HOME/plasmarc
hidden=$(/usr/bin/python3 -c 'import sys; sys.path.insert(0, sys.argv[1]); import fake_sni; print(",".join(i["id"] for i in fake_sni.ITEMS))' "$HERE")
cat > $XDG_CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc <<CFG
[Containments][1]
formfactor=2
immutability=1
lastScreen=0
location=4
plugin=org.kde.panel
wallpaperplugin=org.kde.image

[Containments][1][Applets][2]
immutability=1
plugin=org.kde.plasma.kickoff

[Containments][1][Applets][3]
immutability=1
plugin=org.kde.plasma.systemtray

[Containments][1][Applets][3][General]
${KEY:-hiddenItems}=$hidden
showAllItems=false

[Containments][1][Applets][3][Configuration]
SystrayContainmentId=6

[Containments][1][Applets][4]
immutability=1
plugin=org.kde.plasma.digitalclock

[Containments][1][General]
AppletOrder=2;3;4

[Containments][6]
formfactor=2
immutability=1
lastScreen=0
location=4
plugin=org.kde.plasma.private.systemtray

[Containments][6][General]
${KEY:-hiddenItems}=$hidden
showAllItems=false

[Containments][5]
formfactor=0
immutability=1
lastScreen=0
location=0
plugin=org.kde.desktopcontainment
wallpaperplugin=org.kde.image
CFG
W=1280 H=720
Xvfb $DISPLAY -screen 0 ${W}x${H}x24 >/dev/null 2>&1 &
XPID=$!
sleep 1
export HERE PKG OUT W H T
dbus-run-session -- bash -c '
  ev() { qdbus6 org.kde.plasmashell /PlasmaShell evaluateScript "$1"; }
  panel() { import -window root -crop 720x64+0+$((H - 64)) "$OUT/$1"; }
  /usr/bin/python3 "$HERE/fake_sni.py" &
  sleep 1
  kpackagetool6 -t Plasma/Applet -i "$PKG" >/dev/null 2>&1
  plasmashell --no-respawn > "$T/shell.log" 2>&1 &
  sleep ${WAIT:-14}
  panel before.png
  ev "$(cat "$HERE/place.js")" > "$OUT/check.txt"
  sleep 3
  ev "$(cat "$HERE/check.js")" >> "$OUT/check.txt"
  panel after.png
  geo=$(ev "var w = panels()[0].widgets(\"io.github.hengxin666.hxisland.tray\")[0].geometry; print([w.x, w.width, panels()[0].height].join(\" \"))")
  read gx gw ph <<< "$geo"
  y=$((H - ph / 2)); cell=$(( (${gw%.*}) / 5 ))
  xdotool mousemove $(( ${gx%.*} + ${gw%.*} - cell / 2 )) $y click 1; sleep 2
  import -window root -crop 520x420+0+$((H - 420)) "$OUT/popup.png"
  xdotool key Escape; sleep 1; xdotool mousemove 900 200; sleep 1
  xdotool mousemove $(( ${gx%.*} + cell / 2 )) $y click 3; sleep 2
  import -window root -crop 520x420+0+$((H - 420)) "$OUT/menu.png"
  cp "$T/shell.log" "$OUT/shell.log"
  kill %2 %1
'
kill $XPID
rm -rf "$T"
