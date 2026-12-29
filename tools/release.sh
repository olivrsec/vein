#!/bin/sh
# Makes the archive for a release: release.sh VERSION. Needs Docker, and what build.sh needs for vein itself.
# The parts in C are built on Ubuntu 22.04, because programs run on systems newer than the one they're built on, but not on older ones.
set -eu
cd "$(dirname "$0")/.."
v=$1; name=vein-x86_64-linux; out=bin/release
HELPERS=0 ./build.sh
bin/vein --version | grep -q "^vein $v\$" || { echo "vein says it isn't $v" >&2; exit 1; }
docker build -q -t vein-build - <<'D' >/dev/null
FROM ubuntu:22.04
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends gcc libc6-dev flex bison pkg-config libglib2.0-dev-bin libpango1.0-dev libgdk-pixbuf-2.0-dev libxkbcommon-dev \
  libxkbcommon-x11-dev libcairo2-dev libxcb-util-dev libxcb-ewmh-dev libxcb-icccm4-dev libxcb-cursor-dev libxcb-keysyms1-dev libxcb-xkb-dev libxcb-randr0-dev libxcb-xinerama0-dev libstartup-notification0-dev libwayland-dev wayland-protocols
D
rm -rf "$out"; mkdir -p "$out/src" "$out/$name/themes"
git ls-files -z --cached --others --exclude-standard | xargs -0 cp --parents -t "$out/src"
docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp -v "$PWD/$out/src:/src" -w /src vein-build sh -c 'for part in theme modes; do [ ! -e $part/build.sh ] || ./$part/build.sh; done'
cp bin/vein bin/vein-index "$out/src/bin/vein-theme" "$out/$name/"
[ ! -e "$out/src/bin/vein-modes" ] || cp "$out/src/bin/vein-modes" "$out/$name/"
cp themes/*.rasi "$out/$name/themes/"; cp README.md LICENSE "$out/$name/"; cp vendor/rofi/COPYING "$out/$name/COPYING.rofi"
tar -C "$out" --owner=0 --group=0 --sort=name -czf "$out/$name.tar.gz" "$name"
(cd "$out" && sha256sum "$name.tar.gz" > "$name.tar.gz.sha256" && cat "$name.tar.gz.sha256")
