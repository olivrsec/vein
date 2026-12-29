#!/bin/sh
# Usage: bench.sh RUNS name=command[,args]...        speed, from bench.c
#        TOOL=usage bench.sh RUNS XVFB_PID name=command[,args]...   processor time, memory and wake-ups, from usage.c
# Needs what box.sh does, and the development files of xcb. Runs in that box, with i3's environment and a
# stand-in home folder whose path is as long as the real one. Its contents link to the real home, except the cache.
[ -n "${VEIN_BOX:-}" ] || exec "$(dirname "$0")/box.sh" env ${TOOL:+TOOL="$TOOL"} ${OPEN_ONLY:+OPEN_ONLY=1} "$0" "$@"
W=$(cd "$(dirname "$0")/.." && pwd)
T=${TOOL:-bench}; mkdir -p "$W/bin"
[ "$W/bin/$T" -nt "$W/tools/$T.c" ] || ${CC:-cc} -O2 -w -DIDLE=60 -o "$W/bin/$T" "$W/tools/$T.c" -lxcb -lxcb-xtest -lxcb-damage
H=/tmp/$(printf '%s' "$HOME" | sed 's#^/home/##;s#/#_#g')_; while [ ${#H} -lt ${#HOME} ]; do H=${H}_; done
mkdir -p "$H/.cache"; ln -sfn "$HOME/.local" "$H/.local"; ln -sfn "$HOME/.config" "$H/.config"; ln -sfn "$HOME/.Xauthority" "$H/.Xauthority"
[ -e "$H/.cache/rofi3.druncache" ] || cp "$HOME/.cache/rofi3.druncache" "$H/.cache/"
exec env -i HOME="$H" PATH="$PATH" USER="$USER" LANG=en_US.UTF-8 LC_COLLATE=C DISPLAY="${BENCH_DISPLAY:-:77}" ${OPEN_ONLY:+OPEN_ONLY=1 O=1} ${HOLD:+HOLD=1} ${XDG_CONFIG_HOME:+XDG_CONFIG_HOME="$XDG_CONFIG_HOME"} XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/tmp}" ${BENCH_LOG:+BENCH_LOG="$BENCH_LOG"} \
  XDG_DATA_DIRS="$HOME/.local/share/flatpak/exports/share:/var/lib/flatpak/exports/share:/usr/local/share:/usr/share" "$W/bin/${TOOL:-bench}" "$@"
