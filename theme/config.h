/* What rofi's meson build would write, for a build whose only display is vein (see backend.c). */
#define PACKAGE_NAME "rofi"
#define PACKAGE_VERSION "2.0.0"
#define VERSION "2.0.0"
#define GETTEXT_PACKAGE "rofi"
#define PACKAGE_BUGREPORT ""
#define PACKAGE_URL ""
#define ENABLE_DRUN 1
#define WINDOW_MODE 1
/* rofi's "Wayland" display is swapped for vein's: backend.c defines the two names it's reached by. */
#define ENABLE_WAYLAND 1
#define WAYLAND_VERSION "vein"
#define MANPAGE_PATH "/usr/share/man/"
#ifndef SYSCONFDIR
#define SYSCONFDIR "/etc"
#endif
#define PLUGIN_PATH "/usr/lib/rofi"
#ifndef THEME_DIR
#define THEME_DIR "/usr/share/rofi/themes"
#endif
