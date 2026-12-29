#!/bin/sh
# Builds and runs search_test.c: search_test.sh [ROUNDS [SEED]]. Run build.sh first; it uses that build's pieces.
set -eu
cd "$(dirname "$0")/.."
: "${CC:=cc}" "${DEV_ROOT:=}"
if [ -n "$DEV_ROOT" ]; then export PKG_CONFIG_SYSROOT_DIR=$DEV_ROOT PKG_CONFIG_LIBDIR=$DEV_ROOT/usr/lib/pkgconfig:$DEV_ROOT/usr/share/pkgconfig; fi
P='pangocairo gio-unix-2.0 gdk-pixbuf-2.0'; R=vendor/rofi
# The rest of rofi isn't needed, only declared.
$CC -O2 -w -std=gnu11 -D_GNU_SOURCE -Itheme -Ibin/theme-objects -I$R -I$R/include -I$R/libnkutils/core/include -I$R/libnkutils/bindings/include $(pkg-config --cflags $P) ${DEV_ROOT:+-isystem $DEV_ROOT/usr/include} \
  -ffunction-sections -Wl,--gc-sections,--unresolved-symbols=ignore-all -o bin/search_test tools/search_test.c theme/search.c $R/source/helper.c $R/config/config.c ${DEV_ROOT:+-L$DEV_ROOT/usr/lib -Wl,-rpath-link,$DEV_ROOT/usr/lib} $(pkg-config --libs $P) -lm
bin/search_test "$@"
