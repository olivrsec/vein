#!/bin/sh
# Tests the calculator. Needs glib's development files.
set -eu
cd "$(dirname "$0")/.."
: "${CC:=cc}" "${DEV_ROOT:=}"
if [ -n "$DEV_ROOT" ]; then export PKG_CONFIG_SYSROOT_DIR=$DEV_ROOT PKG_CONFIG_LIBDIR=$DEV_ROOT/usr/lib/pkgconfig:$DEV_ROOT/usr/share/pkgconfig; fi
mkdir -p bin
$CC -g -O1 -fsanitize=address,undefined -D_GNU_SOURCE -Imodes -Ivendor/rofi/include -o bin/calc_test tools/calc_test.c modes/calc.c modes/when.c $(pkg-config --cflags --libs glib-2.0 cairo) ${DEV_ROOT:+-L$DEV_ROOT/usr/lib} -lm
bin/calc_test "$@"
