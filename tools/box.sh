#!/bin/sh
# Runs a test in a box: box.sh COMMAND [ARGUMENTS]. The scripts here that press keys put themselves in it.
#
# They press Enter in menus of everything that's installed, so sooner or later something real gets started. In here that can't do any harm: there's a
# hidden display of its own, no other display, no network, no system services, no other processes, and of the home folder only what a launcher reads,
# which can't be written. Two tests at once can't get each other's keys either.
# SHOTS: the folder for its pictures, /tmp/vein-shots without it. Tests that run at the same time need one each.
# Needs bubblewrap and Xvfb. BOX_BIND: more folders to let in, with colons between them, for an Xvfb that isn't installed.
set -eu
W=$(cd "$(dirname "$0")/.." && pwd)
SHOTS=${SHOTS:-/tmp/vein-shots}; mkdir -p "$SHOTS"
set -- "$@"
binds=
add() { [ ! -e "$1" ] || binds="$binds $2 $1 $1"; }
for d in .config/rofi .config/fontconfig .config/i3 .local/share/applications .local/share/icons .local/share/fonts .fonts .icons .local/share/flatpak/exports .cache/fontconfig .cache/rofi3.druncache; do add "$HOME/$d" --ro-bind; done
old=$IFS; IFS=:; for d in ${BOX_BIND:-}; do IFS=$old; add "$d" --ro-bind; done; IFS=$old
add "$W" --bind
# shellcheck disable=SC2086
exec bwrap --unshare-all --die-with-parent --new-session --clearenv --ro-bind / / --dev /dev --proc /proc --tmpfs /run --dir /run/user/box --tmpfs /tmp --bind "$SHOTS" /tmp/vein-shots \
  --tmpfs /home --tmpfs /root --dir "$HOME" $binds --chdir "$W" \
  --setenv HOME "$HOME" --setenv USER "${USER:-user}" --setenv PATH "$PATH" --setenv LANG "${LANG:-C.UTF-8}" --setenv LC_COLLATE C --setenv DISPLAY :77 --setenv XDG_RUNTIME_DIR /run/user/box --setenv VEIN_BOX 1 \
  ${VEIN:+--setenv VEIN "$VEIN"} ${ICONS:+--setenv ICONS "$ICONS"} ${MODE:+--setenv MODE "$MODE"} ${LD_LIBRARY_PATH:+--setenv LD_LIBRARY_PATH "$LD_LIBRARY_PATH"} \
  sh -c 'Xvfb :77 -screen 0 1920x1080x24 -nolisten tcp -dpi 96 -noreset >/dev/null 2>&1 & for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20; do [ -e /tmp/.X11-unix/X77 ] && break; sleep .1; done; "$@"' box "$@"
