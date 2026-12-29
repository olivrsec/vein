#!/bin/sh
# Builds vein, vein-index and vein-theme into ./bin.
# BLOOD_MUSL_SYSROOT must hold musl's include/ and lib/. On Void, that is /usr/lib/musl from the musl-bootstrap package.
set -eu
cd "$(dirname "$0")"
PATH="$HOME/.blood/bin:$PATH"
: "${BLOOD_MUSL_SYSROOT:=/usr/lib/musl}"
export BLOOD_MUSL_SYSROOT
mkdir -p bin
lib=$(mktemp --suffix=.a); trap 'rm -f "$lib"' EXIT
# vein itself is linked with its own start-up (vein/start.blood), and packed so that few memory pages are touched (order.ld).
blood build vein --emit staticlib --opt s --target x86_64-unknown-linux-musl -o "$lib"
clang --target=x86_64-unknown-linux-musl -static -nostdlib -s \
  -Wl,--gc-sections,-z,norelro,-z,noseparate-code,--build-id=none,--defsym=main=0,--section-ordering-file=order.ld \
  "$BLOOD_MUSL_SYSROOT/lib/crt1.o" "$lib" "$BLOOD_MUSL_SYSROOT/lib/libc.a" -o bin/vein
blood build veinindex.main --opt s --target x86_64-unknown-linux-musl -o bin/vein-index
# The parts made from rofi's source. They need more: see theme/build.sh. HELPERS=0 leaves them out.
if [ "${HELPERS:-1}" != 0 ]; then ./theme/build.sh; ./modes/build.sh; fi
