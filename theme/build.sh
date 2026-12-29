#!/bin/sh
# Builds vein-theme from rofi's source. Needs flex, bison, and the development files of Pango, gdk-pixbuf and xkbcommon.
# DEV_ROOT may point at a folder holding those, if they aren't installed.
set -eu
cd "$(dirname "$0")/.."
: "${CC:=cc}" "${DEV_ROOT:=}"
if [ -n "$DEV_ROOT" ]; then export PKG_CONFIG_SYSROOT_DIR=$DEV_ROOT PKG_CONFIG_LIBDIR=$DEV_ROOT/usr/lib/pkgconfig:$DEV_ROOT/usr/share/pkgconfig PATH=$PATH:$DEV_ROOT/usr/bin; fi
P='fontconfig pangocairo gio-unix-2.0 gmodule-2.0 gdk-pixbuf-2.0 xkbcommon cairo'
B=bin/theme-objects; R=vendor/rofi; mkdir -p $B
flex -o $B/theme-lexer.c $R/lexer/theme-lexer.l
bison -d --defines=$B/theme-parser.h --output=$B/theme-parser.c $R/lexer/theme-parser.y
glib-compile-resources --sourcedir=$R --generate-source --target=$B/resources.c $R/resources/resources.xml
glib-compile-resources --sourcedir=$R --generate-header --target=$B/resources.h $R/resources/resources.xml
echo '#define NK_PACKAGE_VERSION ""' > $B/nkutils-git-version.h
echo '' > $B/wayland-version.h
F="-O2 -std=gnu11 -w -ffunction-sections -fdata-sections -D_GNU_SOURCE -DG_LOG_DOMAIN=\"vein\" -Itheme -I$B -I$R -I$R/include -I$R/libnkutils/core/include -I$R/libnkutils/bindings/include -DNK_EXPORT= -DNK_ENABLE_BINDINGS $(pkg-config --cflags $P)"
[ -z "$DEV_ROOT" ] || F="$F -isystem $DEV_ROOT/usr/include"
# See theme/search.c.
M=-Dhelper_token_match=vein_match
V="$M -Dhelper_tokenize=vein_tokenize -Dhelper_tokenize_free=vein_forget -Drofi_scorer_fuzzy_evaluate=vein_score -Dlevenshtein=vein_distance -Dg_qsort_with_data=vein_order"
O=
build() { o=$B/$(echo "$1" | tr / _).o; $CC $F $2 -include theme/config.h -c "$1" -o "$o" & O="$O $o"; }
for f in $B/theme-lexer.c $B/theme-parser.c $B/resources.c theme/backend.c theme/icons.c theme/fonts.c theme/search.c theme/drun_inside.c theme/box_inside.c theme/listview_inside.c theme/keyb_inside.c theme/view_inside.c modes/run_inside.c $R/config/config.c; do
  case $f in theme/view_inside.c) build $f "$V" ;; */run_inside.c|*/drun_inside.c) build $f $M ;; *) build $f '' ;; esac
done
for f in $R/source/*.c $R/source/widgets/*.c $R/source/modes/*.c; do
  case $f in
    */modes/drun.c|*/modes/run.c|*/modes/ssh.c|*/modes/window.c|*wayland*|*/widgets/box.c|*/widgets/listview.c|*/source/keyb.c|*/source/view.c) ;;
    */rofi.c) build $f '-Dmain=rofi_main -Dg_main_loop_run=vein_loop -Dcreate_pid_file=vein_no_lock -Dconfig_parse_dump_config_rasi_format=vein_settings' ;;
    */rofi-icon-fetcher.c) build $f '-Dg_thread_pool_push=vein_run_now -Dnk_xdg_theme_get_icon=vein_get_icon -Dgdk_pixbuf_new_from_file_at_scale=vein_load_icon -Dnk_xdg_theme_context_new=vein_icon_themes -Dnk_xdg_theme_preload_themes_icon=vein_no_preload' ;;
    */modes/*) build $f $M ;;
    *) build $f '' ;;
  esac
done
for f in enum format-string colour xdg-de gtk-settings xdg-theme; do build $R/libnkutils/core/src/$f.c ''; done
build $R/libnkutils/bindings/src/bindings.c ''
wait
$CC -o bin/vein-theme $O -Wl,--gc-sections,--as-needed -s ${DEV_ROOT:+-L$DEV_ROOT/usr/lib -Wl,-rpath-link,$DEV_ROOT/usr/lib} $(pkg-config --libs $P) -lm
