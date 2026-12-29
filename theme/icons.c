/* Makes icons cheap after the first time: remembers where they are, and keeps small copies of them.

   Remembering where: Looking one up takes hundreds of file checks, more for one that doesn't exist, and the answers hardly
   ever change. They're kept for a day, or until vein notices that the installed apps changed and deletes the file.

   Small copies: apps ship icons of up to 1024 pixels, and unpacking those only to shrink them is most of the work of drawing a list. Each copy
   goes with its file's path, size and time, so a changed icon is noticed. */
#include <glib.h>
#include <glib/gstdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include "nkutils-xdg-theme.h"
#include "inside.h"

/* vein-modes loads icons in several threads at once. */
static GMutex lock;
static GHashTable *known;
static gboolean added;
static char *file;
static const gchar *const *fallbacks;
static NkXdgThemeContext *real;

/* Reading what icon themes there are is slow as well, so that waits until something isn't known yet. */
NkXdgThemeContext *vein_icon_themes(const gchar *const *icons, G_GNUC_UNUSED const gchar *const *sounds) { fallbacks = icons; return NULL; }
void vein_no_preload(G_GNUC_UNUSED NkXdgThemeContext *c, G_GNUC_UNUSED const gchar *const *themes) {}

static void load(void) {
  known = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
  file = g_build_filename(g_get_user_cache_dir(), "vein", "icons", NULL);
  char *text = NULL;
  if (!g_file_get_contents(file, &text, NULL, NULL)) return;
  // The time it was started, then a line for each: what was asked, a tab, and the path, or nothing if there's none.
  char *line = strtok(text, "\n");
  gint64 since = line ? g_ascii_strtoll(line, NULL, 10) : 0;
  if (since > 0 && since <= time(NULL) && time(NULL) - since < 86400) {
    g_hash_table_insert(known, g_strdup(""), g_strdup(line));
    while ((line = strtok(NULL, "\n"))) {
      char *tab = strchr(line, '\t');
      if (tab) { *tab = 0; g_hash_table_insert(known, g_strdup(line), g_strdup(tab + 1)); }
    }
  }
  g_free(text);
}

static gchar *get_icon(const gchar *const *themes, const gchar *kind, const gchar *name, gint size, gint scale, gboolean svg) {
  if (!known) load();
  char *key = g_strdup_printf("%s %s %d %d %d %s", themes && themes[0] ? themes[0] : "", kind ? kind : "", size, scale, svg, name);
  const char *was = strpbrk(key, "\t\n") ? NULL : g_hash_table_lookup(known, key);
  if (was && (!*was || access(was, R_OK) == 0)) { g_free(key); return *was ? g_strdup(was) : NULL; }
  if (!real) { real = nk_xdg_theme_context_new(fallbacks, NULL); nk_xdg_theme_preload_themes_icon(real, themes); }
  gchar *found = nk_xdg_theme_get_icon(real, themes, kind, name, size, scale, svg);
  if (strpbrk(key, "\t\n") || (found && strchr(found, '\n'))) g_free(key); else { g_hash_table_insert(known, key, g_strdup(found ? found : "")); added = TRUE; }
  return found;
}

gchar *vein_get_icon(G_GNUC_UNUSED NkXdgThemeContext *none, const gchar *const *themes, const gchar *kind, const gchar *name, gint size, gint scale, gboolean svg) {
  g_mutex_lock(&lock);
  gchar *found = get_icon(themes, kind, name, size, scale, svg);
  g_mutex_unlock(&lock);
  return found;
}

/* A copy in the file: this, then the path with its NUL, then the pixels, rows back to back. */
struct copy { guint32 length, asked_w, asked_h, w, h, alpha; guint64 changed, bytes; };
static GHashTable *copies;
static GString *fresh;
static char *copies_file;
static const char *old;
static gsize old_length;
/* Bigger pictures are backgrounds, not icons. */
enum { LARGEST = 256, MOST = 32 << 20 };
static const char COPIES[8] = "VICONS1";

static char *copy_key(const char *path, int w, int h) { return g_strdup_printf("%d %d %s", w, h, path); }

static void load_copies(void) {
  copies = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
  fresh = g_string_new(NULL);
  copies_file = g_build_filename(g_get_user_cache_dir(), "vein", "icon-copies", NULL);
  int fd = open(copies_file, O_RDONLY | O_CLOEXEC);
  struct stat st;
  if (fd < 0) return;
  if (fstat(fd, &st) == 0 && st.st_size > (off_t)sizeof COPIES && st.st_size < MOST) {
    const char *d = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (d != MAP_FAILED && !memcmp(d, COPIES, sizeof COPIES)) {
      gsize at = sizeof COPIES, end = st.st_size;
      struct copy c;
      while (end - at > sizeof c) {
        memcpy(&c, d + at, sizeof c);
        const char *path = d + at + sizeof c;
        if (c.length <= sizeof c || c.length > end - at || c.w > LARGEST || c.h > LARGEST || !c.w || !c.h) break;
        gsize pixels = (gsize)c.w * c.h * (c.alpha ? 4 : 3), room = c.length - sizeof c;
        if (pixels >= room || path[room - pixels - 1]) break;
        g_hash_table_insert(copies, copy_key(path, c.asked_w, c.asked_h), (gpointer)(d + at));
        at += c.length;
      }
      old = d;
      old_length = at;
    }
  }
  close(fd);
}

GdkPixbuf *vein_load_icon(const char *path, int w, int h, gboolean keep_shape, GError **error) {
  struct stat st;
  gboolean small = w <= LARGEST && h <= LARGEST && (w > 0 || h > 0) && keep_shape && stat(path, &st) == 0;
  if (!small) return gdk_pixbuf_new_from_file_at_scale(path, w, h, keep_shape, error);
  g_mutex_lock(&lock);
  if (!copies) load_copies();
  guint64 changed = st.st_mtim.tv_sec * 1000000000ull + st.st_mtim.tv_nsec;
  char *key = copy_key(path, w, h);
  const char *was = g_hash_table_lookup(copies, key);
  g_mutex_unlock(&lock);
  struct copy c;
  if (was) {
    memcpy(&c, was, sizeof c);
    if (c.changed == changed && c.bytes == (guint64)st.st_size) {
      g_free(key);
      int row = c.w * (c.alpha ? 4 : 3);
      GdkPixbuf *p = gdk_pixbuf_new(GDK_COLORSPACE_RGB, c.alpha, 8, c.w, c.h);
      for (guint32 y = 0; p && y < c.h; y++) memcpy(gdk_pixbuf_get_pixels(p) + y * gdk_pixbuf_get_rowstride(p), was + c.length - (gsize)row * (c.h - y), row);
      return p;
    }
  }
  g_free(key);
  GdkPixbuf *p = gdk_pixbuf_new_from_file_at_scale(path, w, h, keep_shape, error);
  if (p && gdk_pixbuf_get_bits_per_sample(p) == 8 && gdk_pixbuf_get_width(p) <= LARGEST && gdk_pixbuf_get_height(p) <= LARGEST) {
    c = (struct copy){.asked_w = w, .asked_h = h, .w = gdk_pixbuf_get_width(p), .h = gdk_pixbuf_get_height(p), .alpha = gdk_pixbuf_get_has_alpha(p), .changed = changed, .bytes = st.st_size};
    int row = c.w * (c.alpha ? 4 : 3);
    if (gdk_pixbuf_get_n_channels(p) == (c.alpha ? 4 : 3)) {
      c.length = sizeof c + strlen(path) + 1 + row * c.h;
      g_mutex_lock(&lock);
      g_string_append_len(fresh, (char *)&c, sizeof c);
      g_string_append_len(fresh, path, strlen(path) + 1);
      for (guint32 y = 0; y < c.h; y++) g_string_append_len(fresh, (char *)gdk_pixbuf_read_pixels(p) + y * gdk_pixbuf_get_rowstride(p), row);
      g_mutex_unlock(&lock);
    }
  }
  return p;
}

static void keep_copies(void) {
  if (!fresh || !fresh->len) return;
  // Out-of-date copies stay in the file until it's too big; then it starts over. Later ones win over earlier ones.
  GString *out = g_string_new_len(COPIES, sizeof COPIES);
  if (old && old_length + fresh->len < MOST) g_string_append_len(out, old + sizeof COPIES, old_length - sizeof COPIES);
  if (fresh->len < MOST) g_string_append_len(out, fresh->str, fresh->len);
  g_file_set_contents(copies_file, out->str, out->len, NULL);
  g_string_free(out, TRUE);
  g_string_truncate(fresh, 0);
}

void vein_keep_icons(void) {
  g_mutex_lock(&lock);
  if (added || (fresh && fresh->len)) { char *dir = g_build_filename(g_get_user_cache_dir(), "vein", NULL); g_mkdir_with_parents(dir, 0700); g_free(dir); }
  keep_copies();
  if (!added) { g_mutex_unlock(&lock); return; }
  added = FALSE;
  const char *since = g_hash_table_lookup(known, "");
  GString *out = g_string_new(NULL);
  if (since) g_string_append(out, since); else g_string_append_printf(out, "%lld", (long long)time(NULL));
  g_string_append_c(out, '\n');
  GHashTableIter it; gpointer k, v;
  g_hash_table_iter_init(&it, known);
  while (g_hash_table_iter_next(&it, &k, &v)) if (*(char *)k) g_string_append_printf(out, "%s\t%s\n", (char *)k, (char *)v);
  g_file_set_contents(file, out->str, out->len, NULL);
  g_string_free(out, TRUE);
  g_mutex_unlock(&lock);
}
