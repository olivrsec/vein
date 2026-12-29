/* rofi's app mode, which reads every .desktop file on each start. What it read is kept in a file instead, for as long as vein's own list of apps
   is up to date: vein-index notes there when each folder was changed, and vein has it made again when one is, or after a day. */
#include <stdio.h>
#include <gio/gio.h>
#include <glib/gstdio.h>
static FILE *vein_open(const char *path, const char *how);
#define fopen vein_open
#include "source/modes/drun.c"
#undef fopen
#include "inside.h"
#include <sys/stat.h>
#include <time.h>

const char *vein_drun_id(const void *data, unsigned int line) {
  const DRunModePrivateData *d = data;
  return d && line < d->cmd_list_length && d->entry_list[line].desktop_id ? d->entry_list[line].desktop_id : "";
}

/* Which list the file goes with: the time vein-index made that, or 0 when there's none to rely on. */
static guint64 made;

static guint32 u32(const char *d) { guint32 v; memcpy(&v, d, 4); return v; }
static guint64 u64(const char *d) { guint64 v; memcpy(&v, d, 8); return v; }

/* As vein has it (Session.read_env in vein/main.blood): stands for the variables the list depends on. */
static guint64 surroundings(void) {
  static const char *const names[] = {"HOME", "XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_DATA_DIRS", "XDG_CURRENT_DESKTOP", "LC_ALL", "LC_MESSAGES", "LC_COLLATE", "LANG", "LANGUAGE", "PATH", "TERMINAL"};
  guint64 all = 0;
  for (gsize i = 0; i < G_N_ELEMENTS(names); i++) {
    const char *v = g_getenv(names[i]);
    // Empty ones don't count there.
    if (!v || !*v) continue;
    guint64 h = 14695981039346656037ull;
    for (const char *c = names[i]; *c; c++) h = (h ^ (guint8)*c) * 1099511628211ull;
    h = (h ^ '=') * 1099511628211ull;
    for (const char *c = v; *c; c++) h = (h ^ (guint8)*c) * 1099511628211ull;
    all += h;
  }
  return all;
}

/* Reads the head of vein's list, whose layout is in kit/kit.blood, and looks whether its folders are as they were. */
static guint64 list_made(void) {
  char *path = g_build_filename(g_get_user_cache_dir(), "vein", "apps", NULL), *d = NULL;
  gsize n = 0;
  gboolean fine = g_file_get_contents(path, &d, &n, NULL) && n > 48 && !memcmp(d, "VAP4", 4) && u32(d + 4) == n && u64(d + 8) == surroundings();
  g_free(path);
  guint64 when = fine ? u64(d + 16) : 0, now = (guint64)time(NULL);
  fine = fine && when / 1000000000 + 86400 > now;
  gsize at = fine ? u32(d + 24) : 0, end = fine ? at + u32(d + 28) : 0;
  fine = fine && end <= n;
  while (fine && at + 10 < end) {
    gsize size = (guint8)d[at + 8] | (guint8)d[at + 9] << 8;
    if (!size || at + 10 + size > end || d[at + 9 + size]) { fine = FALSE; break; }
    struct stat st;
    guint64 ns = stat(d + at + 10, &st) ? 0 : st.st_mtim.tv_sec * 1000000000ull + st.st_mtim.tv_nsec;
    fine = ns == u64(d + at);
    at += 10 + size;
  }
  g_free(d);
  return fine ? when : 0;
}

/* The file is rofi's own cache of apps, after the time of the list it goes with and a sum of the rest: rofi would believe anything it reads. */
static FILE *vein_open(const char *path, const char *how) {
  FILE *f = (fopen)(path, how);
  guint64 head[2] = {made, 0};
  if (f && made && (*how == 'w' ? fwrite(head, sizeof head, 1, f) != 1 : fseek(f, sizeof head, SEEK_SET))) { fclose(f); return NULL; }
  return f;
}
static guint64 sum(const char *d, gsize n) {
  guint64 h = n;
  for (; n >= 8; d += 8, n -= 8) h = (h ^ u64(d)) * 0x9E3779B97F4A7C15ull, h ^= h >> 29;
  for (; n; d++, n--) h = (h ^ (guint8)*d) * 1099511628211ull;
  return h;
}
static gboolean sound(const char *path) {
  char *d = NULL;
  gsize n = 0;
  gboolean fine = g_file_get_contents(path, &d, &n, NULL) && n > 16 && u64(d) == made && u64(d + 8) == sum(d + 16, n - 16);
  g_free(d);
  return fine;
}
static void finish(const char *part, const char *path) {
  char *d = NULL;
  gsize n = 0;
  if (g_file_get_contents(part, &d, &n, NULL) && n > 16) {
    guint64 s = sum(d + 16, n - 16);
    memcpy(d + 8, &s, 8);
    g_file_set_contents(path, d, n, NULL);
  }
  g_unlink(part);
  g_free(d);
}

/* Anything that changes which apps are read, or what of them. */
static gboolean usual(void) {
  if (config.drun_show_actions || config.drun_use_desktop_cache || (config.drun_categories && *config.drun_categories) || (config.drun_exclude_categories && *config.drun_exclude_categories)) return FALSE;
  ThemeWidget *w = rofi_config_find_widget(drun_mode.name, NULL, TRUE);
  static const char *const names[] = {"scan-desktop", "parse-user", "parse-system", "DBusActivatable"};
  for (gsize i = 0; i < G_N_ELEMENTS(names); i++) if (w && rofi_theme_find_property(w, P_BOOLEAN, names[i], TRUE)) return FALSE;
  return TRUE;
}

static int vein_drun_init(Mode *sw) {
  if (mode_get_private_data(sw) || !usual() || !(made = list_made())) { made = 0; return drun_mode_init(sw); }
  char *path = g_build_filename(g_get_user_cache_dir(), "vein", "entries", NULL), *part = g_strdup_printf("%s.%d", path, getpid());
  DRunModePrivateData *pd = g_malloc0(sizeof *pd);
  // rofi's reader and writer only work with this on.
  config.drun_use_desktop_cache = TRUE;
  if (!sound(path) || drun_read_cache(pd, path)) {
    guint64 keep = made;
    config.drun_use_desktop_cache = FALSE;
    made = 0;
    drun_mode_init(sw);
    made = keep;
    config.drun_use_desktop_cache = TRUE;
    write_cache(mode_get_private_data(sw), part);
    finish(part, path);
    g_free(pd);
  } else {
    // What drun_mode_init does besides reading apps.
    pd->disabled_entries = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    const char *desktop = g_getenv("XDG_CURRENT_DESKTOP");
    pd->current_desktop_list = desktop ? g_strsplit(desktop, ":", 0) : NULL;
    for (unsigned i = 0; i < pd->cmd_list_length; i++) {
      pd->entry_list[i].pd = pd;
      pd->entry_list[i].sort_index = -1;
    }
    mode_set_private_data(sw, pd);
    drun_mode_parse_entry_fields();
    drun_mode_parse_display_format();
    get_apps_history(pd);
    g_qsort_with_data(pd->entry_list, pd->cmd_list_length, sizeof(DRunModeEntry), drun_int_sort_list, NULL);
  }
  config.drun_use_desktop_cache = FALSE;
  made = 0;
  g_free(path);
  g_free(part);
  return TRUE;
}
__attribute__((constructor)) static void swap(void) { drun_mode._init = vein_drun_init; }
