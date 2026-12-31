#!/bin/sh
# Builds vein-modes, everything of rofi that vein doesn't do itself, from rofi's source. Run by build.sh, after theme/build.sh.
# On top of what that needs: the development files of xcb-util, xcb-util-wm, xcb-util-cursor, xcb-util-keysyms and
# startup-notification, and for Wayland (left out with WAYLAND=0) wayland and wayland-protocols.
set -eu
cd "$(dirname "$0")/.."
: "${CC:=cc}" "${DEV_ROOT:=}" "${WAYLAND:=1}"
if [ -n "$DEV_ROOT" ]; then export PKG_CONFIG_SYSROOT_DIR=$DEV_ROOT PKG_CONFIG_LIBDIR=$DEV_ROOT/usr/lib/pkgconfig:$DEV_ROOT/usr/share/pkgconfig PATH=$PATH:$DEV_ROOT/usr/bin; fi
P='fontconfig pangocairo gio-unix-2.0 gmodule-2.0 gdk-pixbuf-2.0 xkbcommon cairo-xcb xcb-aux xcb-xkb xkbcommon-x11 xcb-ewmh xcb-icccm xcb-randr xcb-cursor xcb-xinerama xcb-keysyms libstartup-notification-1.0'
T=bin/theme-objects; B=bin/modes-objects; R=vendor/rofi; mkdir -p $B
SRC="$T/theme-lexer.c $T/theme-parser.c $T/resources.c $R/config/config.c $R/libgwater-xcb/libgwater-xcb.c $(ls $R/source/*.c $R/source/widgets/*.c $R/source/xcb/*.c $R/source/modes/*.c | grep -v -e wayland -e modes/run.c -e modes/drun.c -e /rofi.c -e fetcher -e source/view.c -e xcb/display.c) theme/view_inside.c modes/display_inside.c modes/extra.c modes/calc.c modes/when.c modes/files.c modes/procs.c modes/copy.c modes/rofi_inside.c modes/run_inside.c theme/drun_inside.c modes/quick.c theme/icons.c theme/fonts.c theme/search.c"
W=
if [ "$WAYLAND" = 1 ]; then
  P="$P wayland-client wayland-cursor"; W=-DVEIN_WAYLAND
  dir=$(pkg-config --variable=pkgdatadir wayland-protocols)
  case $dir in "$DEV_ROOT"*) ;; *) dir=$DEV_ROOT$dir ;; esac
  # Protocols older than 1.32 don't have this one, and rofi does without it then.
  shape="$dir/staging/cursor-shape/cursor-shape-v1.xml $dir/unstable/tablet/tablet-unstable-v2.xml"
  if [ -e "$dir/staging/cursor-shape/cursor-shape-v1.xml" ]; then W="$W -DHAVE_WAYLAND_CURSOR_SHAPE"; else shape=; fi
  for x in "$dir/stable/xdg-shell/xdg-shell.xml" "$dir/unstable/primary-selection/primary-selection-unstable-v1.xml" "$dir/unstable/keyboard-shortcuts-inhibit/keyboard-shortcuts-inhibit-unstable-v1.xml" \
    $shape $R/protocols/*.xml; do
    n=$(basename "$x" .xml)-protocol
    wayland-scanner public-code "$x" "$B/$n.c"; wayland-scanner client-header "$x" "$B/$n.h"
    SRC="$SRC $B/$n.c"
  done
  SRC="$SRC $R/source/modes/wayland-window.c $R/source/wayland/view.c $R/source/wayland/display.c $R/libgwater-wayland/libgwater-wayland.c"
fi
F="-O2 -std=gnu11 -w -ffunction-sections -fdata-sections -D_GNU_SOURCE $W -DG_LOG_DOMAIN=\"Rofi\" -Imodes -Itheme -I$B -I$T -I$R -I$R/include -I$R/libgwater-xcb -I$R/libgwater-wayland -I$R/libnkutils/core/include -I$R/libnkutils/bindings/include -DNK_EXPORT= -DNK_ENABLE_BINDINGS $(pkg-config --cflags $P)"
[ -z "$DEV_ROOT" ] || F="$F -isystem $DEV_ROOT/usr/include"
# See theme/search.c.
M=-Dhelper_token_match=vein_match
V="$M -Dhelper_tokenize=vein_tokenize -Dhelper_tokenize_free=vein_forget -Drofi_scorer_fuzzy_evaluate=vein_score -Dlevenshtein=vein_distance -Dg_qsort_with_data=vein_order"
O=
build() { o=$B/$(echo "$1" | tr / _).o; $CC $F $2 -include modes/config.h -c "$1" -o "$o" & O="$O $o"; }
for f in $SRC; do
  case $f in
    */xcb/view.c) build $f '-Dpango_cairo_font_map_get_default=vein_font_map -Dg_timeout_add=vein_refresh' ;;
    */wayland/view.c) build $f -Dpango_cairo_font_map_get_default=vein_font_map ;;
    theme/view_inside.c) build $f "$V -DVEIN_MODES" ;;
    */modes/*|*/run_inside.c|*/drun_inside.c) build $f $M ;;
    *) build $f '' ;;
  esac
done
build $R/source/rofi-icon-fetcher.c '-Dg_thread_pool_push=vein_fetch -Dnk_xdg_theme_get_icon=vein_get_icon -Dgdk_pixbuf_new_from_file_at_scale=vein_load_icon -Dnk_xdg_theme_context_new=vein_icon_themes -Dnk_xdg_theme_preload_themes_icon=vein_no_preload'
for f in enum format-string colour xdg-de gtk-settings xdg-theme; do build $R/libnkutils/core/src/$f.c ''; done
# As in its meson.build: without the first one, accent keys do nothing.
build $R/libnkutils/bindings/src/bindings.c '-DNK_XKBCOMMON_HAS_COMPOSE -DNK_XKBCOMMON_HAS_CONSUMED2'
wait
# Plugins look for rofi's functions in the program that loads them, hence -rdynamic.
$CC -rdynamic -o bin/vein-modes $O -Wl,--as-needed -s ${DEV_ROOT:+-L$DEV_ROOT/usr/lib -Wl,-rpath-link,$DEV_ROOT/usr/lib} $(pkg-config --libs $P) -lm
