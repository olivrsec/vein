#!/bin/sh
# Tries the programs of a release on other distributions, each in a container with its own hidden display.
# Usage: distros.sh FOLDER [image...]. FOLDER holds the unpacked programs. Needs Docker.
dir=$(cd "$1" && pwd); shift
[ $# -gt 0 ] || set -- ubuntu:22.04 ubuntu:24.04 debian:13 fedora:latest archlinux:latest
here=$(cd "$(dirname "$0")" && pwd)
fails=0
out=$(mktemp)
for image; do
  case $image in
    ubuntu*|debian*) get='apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends xvfb xdotool imagemagick fonts-dejavu-core libpangocairo-1.0-0 libgdk-pixbuf-2.0-0 libxkbcommon0 libxkbcommon-x11-0 libxcb-util1 libxcb-ewmh2 libxcb-icccm4 libxcb-cursor0 libxcb-keysyms1 libxcb-randr0 libxcb-xinerama0 libxcb-xkb1 libstartup-notification0 libwayland-cursor0 x11-utils' ;;
    fedora*) get='dnf install -y -q xorg-x11-server-Xvfb xdotool ImageMagick dejavu-sans-mono-fonts pango gdk-pixbuf2 libxkbcommon libxkbcommon-x11 xcb-util xcb-util-wm xcb-util-cursor xcb-util-keysyms startup-notification libwayland-cursor xwininfo diffutils' ;;
    arch*) get='pacman -Syu --noconfirm --needed xorg-server-xvfb xdotool imagemagick ttf-dejavu pango gdk-pixbuf2 libxkbcommon libxkbcommon-x11 xcb-util xcb-util-wm xcb-util-cursor xcb-util-keysyms startup-notification wayland xorg-xwininfo diffutils' ;;
  esac
  tag=vein-try-$(echo "$image" | tr :/ --)
  printf 'FROM %s\nRUN %s\n' "$image" "$get" | docker build -q -t "$tag" - >/dev/null || { echo "$image: could not prepare"; fails=1; continue; }
  docker run --rm --init -v "$dir:/vein:ro" -v "$here:/tools:ro" "$tag" sh /tools/distro.sh >"$out" 2>&1 || fails=1
  sed "s/^/$image: /" "$out"
done
rm -f "$out"
exit $fails
