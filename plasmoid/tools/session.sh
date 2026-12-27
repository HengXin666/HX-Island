#!/bin/bash
# usage: session.sh <applet dir> <out dir> <script after start (bash, gets $DISPLAY)>
set -u
APPLET=$1; OUT=$2; STEPS=${3:-}
mkdir -p "$OUT"
export DISPLAY=:${XDISP:-91}
Xvfb $DISPLAY -screen 0 ${XSIZE:-900x600}x24 >/dev/null 2>&1 &
XPID=$!
sleep 1
export XDG_RUNTIME_DIR=$(mktemp -d) HOME_ORIG=$HOME
export XDG_CONFIG_HOME=$OUT/config XDG_DATA_HOME=$OUT/data XDG_CACHE_HOME=$OUT/cache
mkdir -p $XDG_CONFIG_HOME $XDG_DATA_HOME
if [ "${THEME:-light}" = dark ]; then
  { cat /usr/share/color-schemes/BreezeDark.colors; printf '\n[General]\nColorScheme=BreezeDark\n[Icons]\nTheme=breeze-dark\n'; } > $XDG_CONFIG_HOME/kdeglobals
  printf '[Theme]\nname=breeze-dark\n' > $XDG_CONFIG_HOME/plasmarc
else
  { cat /usr/share/color-schemes/BreezeLight.colors; printf '\n[General]\nColorScheme=BreezeLight\n[Icons]\nTheme=breeze\n'; } > $XDG_CONFIG_HOME/kdeglobals
  printf '[Theme]\nname=breeze-light\n' > $XDG_CONFIG_HOME/plasmarc
fi
export FAKE_SNI_LOG=$OUT/sni.log; : > $FAKE_SNI_LOG
export QT_QUICK_CONTROLS_STYLE=org.kde.desktop
dbus-run-session -- bash -c "
  /usr/bin/python3 $(dirname $0)/fake_sni.py & sleep 1.5
  kpackagetool6 -t Plasma/Applet -i '$APPLET' >/dev/null 2>&1 || kpackagetool6 -t Plasma/Applet -u '$APPLET' >/dev/null 2>&1
  ID=\$(python3 -c 'import json,sys;print(json.load(open(sys.argv[1]))[\"KPlugin\"][\"Id\"])' '$APPLET/metadata.json')
  ${VIEWER:-plasmoidviewer} ${CONTAINMENT:+-c $CONTAINMENT} -a \$ID -f ${FF:-horizontal} -l ${LOC:-bottomedge} -s ${VSIZE:-600x44} -x 0 -y ${VY:-0} > $OUT/viewer.log 2>&1 &
  sleep ${WAIT:-6}
  $STEPS
  kill %2 %1 2>/dev/null
"
kill $XPID
