#!/bin/sh
# Run by distros.sh inside a container.
export DISPLAY=:9 HOME=/tmp/home XDG_RUNTIME_DIR=/tmp LANG=C.UTF-8
mkdir -p $HOME/.config/rofi $HOME/.local/share/applications
Xvfb :9 -screen 0 1280x800x24 >/dev/null 2>&1 & sleep 1.5
fails=0
for n in Alpha Beta Gamma; do printf '[Desktop Entry]\nType=Application\nName=%s\nExec=sh -c "echo %s > /tmp/started"\n' $n $n > $HOME/.local/share/applications/$n.desktop; done
[ -e /vein/vein-modes ] && miss=$(ldd /vein/vein-modes | grep 'not found') && { echo "FAIL missing: $miss"; fails=$((fails+1)); }
try() { # name, then the command
  name=$1; shift; rm -f /tmp/started
  "$@" 2>/tmp/err & p=$!; sleep 1
  # What's on screen has to have more than one colour in it.
  colours=$(import -window root png:- | identify -format %k -)
  xdotool type "bet"; sleep .3; xdotool key Return; sleep .4
  if [ "$colours" -gt 3 ] && [ "$(cat /tmp/started 2>/dev/null)" = Beta ]; then echo "ok   $name"; else echo "FAIL $name: $colours colours, started '$(cat /tmp/started 2>/dev/null)', $(head -c 300 /tmp/err)"; fails=$((fails+1)); fi
  kill $p 2>/dev/null; wait $p 2>/dev/null
}
printf '@theme "/vein/themes/void.rasi"\n' > $HOME/.config/rofi/config.rasi
try "plain theme" /vein/vein
try "plain theme, saved picture" /vein/vein
printf 'configuration { show-icons: true; }\nwindow { border-radius: 20px; background-color: #203040; } listview { columns: 2; }\n' > $HOME/.config/rofi/config.rasi
try "elaborate theme" /vein/vein
if [ -e /vein/vein-modes ]; then
  try "vein -show drun -theme-str" /vein/vein -show drun -theme-str 'window {width: 50%;}'
  printf '#!/bin/sh\necho Beta > /tmp/started\n' > /usr/local/bin/betty; chmod +x /usr/local/bin/betty
  try "vein -show run" /vein/vein -show run
  sh -c 'printf "Alpha\nBeta\n" | /vein/vein -dmenu -i -p pick > /tmp/started2' & sleep 1; xdotool type bet; sleep .3; xdotool key Return; sleep .4
  [ "$(cat /tmp/started2)" = Beta ] && echo "ok   vein -dmenu" || { echo "FAIL vein -dmenu: $(cat /tmp/started2)"; fails=$((fails+1)); }
fi
exit $fails
