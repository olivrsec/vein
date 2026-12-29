/* What rofi's meson build would write, for the whole of rofi. */
#define PACKAGE_NAME "rofi"
#define PACKAGE_VERSION "2.0.0"
#define VERSION "2.0.0"
#define GETTEXT_PACKAGE "rofi"
#define PACKAGE_BUGREPORT "https://github.com/olivrsec/vein/issues"
#define PACKAGE_URL "https://github.com/olivrsec/vein"
#define ENABLE_DRUN 1
#define WINDOW_MODE 1
#define ENABLE_XCB 1
#ifdef VEIN_WAYLAND
#define ENABLE_WAYLAND 1
#define WAYLAND_VERSION "yes"
#endif
#define MANPAGE_PATH "/usr/share/man/"
#ifndef SYSCONFDIR
#define SYSCONFDIR "/etc"
#endif
#ifndef PLUGIN_PATH
#define PLUGIN_PATH "/usr/lib/rofi"
#endif
#ifndef THEME_DIR
#define THEME_DIR "/usr/share/rofi/themes"
#endif
