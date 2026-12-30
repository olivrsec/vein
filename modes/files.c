/* Finds files in the home folder by name. There's no index that has to be kept up to date: every folder is read when the first letter is typed,
   by several threads and the nearest folders first, so the results grow while you type. Hidden files are left out. */
#include <dirent.h>
#include <fcntl.h>
#include <glib.h>
#include <glib/gstdio.h>
#include <gio/gio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "extra.h"
#include "history.h"
#include "rofi.h"
#include "rofi-icon-fetcher.h"
#include "view.h"

enum { THREADS = 8, SHOWN = 200, WORDS = 8, MOST = 4000000, RANKS = 1024 };
typedef struct { const char *path, *low; int depth; } folder;
/* `low` is the name as it's searched: small letters without accents. */
typedef struct { const char *name, *low; guint32 in; gboolean folder; } entry;

static GMutex lock;
static GCond more;
// All of these are guarded by `lock`. What the texts point to never moves or changes.
static GStringChunk *texts;
static GArray *folders, *entries;
static guint next, busy;
static gboolean finished;

/** Small letters without accents, so that "gestao" finds "Gestão". */
static char *plain(const char *t) {
  gboolean ascii = TRUE;
  for (const char *c = t; ascii && *c; c++) ascii = !(*c & 128);
  char *parts = ascii ? NULL : g_utf8_normalize(t, -1, G_NORMALIZE_ALL);
  if (!parts) return g_ascii_strdown(t, -1);
  char *low = g_utf8_strdown(parts, -1), *to = low;
  g_free(parts);
  for (const char *c = low, *end; *c; c = end) {
    gunichar u = g_utf8_get_char(c);
    // Before moving it, as that can write over where it was.
    end = g_utf8_next_char(c);
    if (u >= 0x300 && u < 0x370) continue;
    memmove(to, c, end - c);
    to += end - c;
  }
  *to = 0;
  return low;
}
static const char *keep(const char *t) { return g_string_chunk_insert(texts, t); }

static void add_folder(const char *path, int depth) {
  char *low = plain(path + strlen(g_get_home_dir()));
  folder f = {keep(path), keep(low), depth};
  g_free(low);
  g_array_append_val(folders, f);
}
typedef struct { char *name, *low; gboolean folder; } found;
static void clear_found(gpointer f) { g_free(((found *)f)->name); g_free(((found *)f)->low); }

static gpointer walk(G_GNUC_UNUSED gpointer d) {
  GArray *here = g_array_new(FALSE, FALSE, sizeof(found));
  g_array_set_clear_func(here, clear_found);
  g_mutex_lock(&lock);
  for (;;) {
    while (next == folders->len && busy) g_cond_wait(&more, &lock);
    if (next == folders->len || entries->len > MOST) break;
    guint in = next++;
    folder f = g_array_index(folders, folder, in);
    busy++;
    g_mutex_unlock(&lock);
    DIR *dir = opendir(f.path);
    for (struct dirent *e; dir && (e = readdir(dir));) {
      if (*e->d_name == '.' || !strcmp(e->d_name, "node_modules") || !strcmp(e->d_name, "__pycache__")) continue;
      int kind = e->d_type;
      struct stat s;
      if (kind == DT_UNKNOWN && !fstatat(dirfd(dir), e->d_name, &s, AT_SYMLINK_NOFOLLOW)) kind = S_ISDIR(s.st_mode) ? DT_DIR : S_ISREG(s.st_mode) ? DT_REG : S_ISLNK(s.st_mode) ? DT_LNK : DT_UNKNOWN;
      if (kind != DT_DIR && kind != DT_REG && kind != DT_LNK) continue;
      found n = {g_strdup(e->d_name), plain(e->d_name), kind == DT_DIR};
      g_array_append_val(here, n);
    }
    if (dir) closedir(dir);
    g_mutex_lock(&lock);
    for (guint i = 0; i < here->len; i++) {
      found *n = &g_array_index(here, found, i);
      entry e = {keep(n->name), NULL, in, n->folder};
      e.low = strcmp(n->name, n->low) ? keep(n->low) : e.name;
      g_array_append_val(entries, e);
      // Longer paths can't be opened anyway, and it ends folders that contain themselves.
      if (n->folder && strlen(f.path) + strlen(n->name) < 4000) { char *path = g_build_filename(f.path, n->name, NULL); add_folder(path, f.depth + 1); g_free(path); }
    }
    g_array_set_size(here, 0);
    busy--;
    g_cond_broadcast(&more);
  }
  if (!busy) finished = TRUE;
  g_cond_broadcast(&more);
  g_mutex_unlock(&lock);
  g_array_free(here, TRUE);
  return NULL;
}
static gboolean show_more(G_GNUC_UNUSED gpointer d) {
  static guint seen;
  g_mutex_lock(&lock);
  gboolean new = entries->len != seen, end = finished;
  seen = entries->len;
  g_mutex_unlock(&lock);
  if (new || end) rofi_view_reload();
  return !end;
}
static void begin(void) {
  if (texts) return;
  texts = g_string_chunk_new(1 << 20);
  folders = g_array_new(FALSE, FALSE, sizeof(folder));
  entries = g_array_new(FALSE, FALSE, sizeof(entry));
  add_folder(g_get_home_dir(), 0);
  for (int i = 0; i < THREADS; i++) g_thread_unref(g_thread_new("files", walk, NULL));
  g_timeout_add(60, show_more, NULL);
}

// ---- used before ----

static GPtrArray *used;
static char *history(void) { return g_build_filename(cache_dir, "vein", "files", NULL); }
/** The files opened from here, the most used first, and then those that other programs say they opened. */
static void load_used(void) {
  if (used) return;
  used = g_ptr_array_new();
  unsigned int n = 0;
  char *file = history(), **old = history_get_list(file, &n);
  for (unsigned int i = 0; i < n; i++) g_ptr_array_add(used, g_strdup(old[i]));
  g_strfreev(old);
  g_free(file);
}
void vein_opened(const char *path) {
  char *file = history(), *dir = g_path_get_dirname(file);
  g_mkdir_with_parents(dir, 0755);
  history_set(file, path);
  g_free(dir);
  g_free(file);
}

typedef struct { gint64 when; char *path; } visit;
static int newest(gconstpointer a, gconstpointer b) { gint64 x = ((const visit *)a)->when, y = ((const visit *)b)->when; return x < y ? 1 : x > y ? -1 : 0; }
static void clear_visit(gpointer v) { g_free(((visit *)v)->path); }

static char *icon_of(const char *path, const char *name, gboolean folder) {
  if (folder) return g_strdup("folder");
  if (rofi_icon_fetcher_file_is_image(path)) return g_strdup(path);
  char *type = g_content_type_guess(name, NULL, 0, NULL), *icon = g_content_type_get_generic_icon_name(type);
  g_free(type);
  return icon ? icon : g_strdup("text-x-generic");
}
/** The end of a long path, which says more than its start: "~/…/2026/invoices". */
static char *shorten(const char *path, int most) {
  int n = g_utf8_strlen(path, -1);
  if (n <= most) return g_strdup(path);
  const char *from = g_utf8_offset_to_pointer(path, n - most + 4), *slash = strchr(from, '/');
  return g_strconcat(*path == '~' ? "~/…" : "/…", slash ? slash : from, NULL);
}
/** Takes `path`. */
static void show(char *path, gboolean folder) {
  char *name = g_path_get_basename(path), *in = g_path_get_dirname(path), *n = g_utf8_make_valid(name, -1), *p = g_utf8_make_valid(in, -1);
  gsize home = strlen(g_get_home_dir());
  gboolean ours = !strncmp(p, g_get_home_dir(), home) && (!p[home] || p[home] == '/');
  char *whole = g_strconcat(ours ? "~" : "", ours ? p + home : p, NULL), *part = shorten(whole, MAX(22, 48 - (int)g_utf8_strlen(n, -1)));
  vein_row(g_markup_printf_escaped("%s%s  <span alpha=\"55%%\">%s</span>", n, folder ? "/" : "", part), path, icon_of(path, name, folder));
  g_free(part);
  g_free(whole);
  g_free(p);
  g_free(n);
  g_free(in);
  g_free(name);
}
static int by_name(gconstpointer a, gconstpointer b) {
  const entry *x = *(entry *const *)a, *y = *(entry *const *)b;
  return x->folder != y->folder ? y->folder - x->folder : strcmp(x->low, y->low);
}
/** What's in the home folder itself. */
static void show_home(GHashTable *seen) {
  g_mutex_lock(&lock);
  GPtrArray *here = g_ptr_array_new();
  // The home folder is read first, before there are others.
  for (guint i = 0; i < entries->len && !g_array_index(entries, entry, i).in; i++) g_ptr_array_add(here, &g_array_index(entries, entry, i));
  g_ptr_array_sort(here, by_name);
  for (guint i = 0; i < here->len; i++) {
    const entry *e = here->pdata[i];
    char *path = g_build_filename(g_get_home_dir(), e->name, NULL);
    if (g_hash_table_contains(seen, path)) g_free(path); else show(path, e->folder);
  }
  g_ptr_array_free(here, TRUE);
  g_mutex_unlock(&lock);
}
static void show_used(void) {
  GHashTable *seen = g_hash_table_new(g_str_hash, g_str_equal);
  for (guint i = 0; i < used->len; i++) {
    char *path = used->pdata[i];
    if (g_hash_table_add(seen, path) && g_file_test(path, G_FILE_TEST_EXISTS)) show(g_strdup(path), g_file_test(path, G_FILE_TEST_IS_DIR));
  }
  GBookmarkFile *b = g_bookmark_file_new();
  char *file = g_build_filename(g_get_user_data_dir(), "recently-used.xbel", NULL);
  GArray *visits = g_array_new(FALSE, FALSE, sizeof(visit));
  g_array_set_clear_func(visits, clear_visit);
  if (g_bookmark_file_load_from_file(b, file, NULL)) {
    char **all = g_bookmark_file_get_uris(b, NULL);
    for (char **u = all; *u; u++) {
      GDateTime *t = g_bookmark_file_get_modified_date_time(b, *u, NULL);
      visit v = {t ? g_date_time_to_unix(t) : 0, g_filename_from_uri(*u, NULL, NULL)};
      if (v.path) g_array_append_val(visits, v);
    }
    g_strfreev(all);
  }
  g_array_sort(visits, newest);
  int most = 30;
  for (guint i = 0; i < visits->len && most; i++) {
    char *path = g_array_index(visits, visit, i).path;
    if (g_hash_table_add(seen, path) && g_file_test(path, G_FILE_TEST_EXISTS)) { show(g_strdup(path), g_file_test(path, G_FILE_TEST_IS_DIR)); most--; }
  }
  show_home(seen);
  g_array_free(visits, TRUE);
  g_free(file);
  g_bookmark_file_free(b);
  g_hash_table_destroy(seen);
}

// ---- searching ----

/** Where `w` is in a name: 0 at its start, 1 at the start of a word, 2 somewhere in it, 3 not at all. */
static int place(const char *name, const char *w) {
  const char *c = strstr(name, w);
  if (!c) return 3;
  if (c == name) return 0;
  for (; c; c = strstr(c + 1, w)) if (!g_ascii_isalnum(c[-1])) return 1;
  return 2;
}
typedef struct { guint32 which; int rank; } hit;
static int by_rank(gconstpointer a, gconstpointer b) {
  const hit *x = a, *y = b;
  if (x->rank != y->rank) return x->rank - y->rank;
  const entry *e = &g_array_index(entries, entry, x->which), *f = &g_array_index(entries, entry, y->which);
  int m = strlen(e->name), n = strlen(f->name), c = m != n ? m - n : strcmp(e->name, f->name);
  return c ? c : strcmp(g_array_index(folders, folder, e->in).path, g_array_index(folders, folder, f->in).path);
}

void vein_files(const char *text) {
  begin();
  load_used();
  char *low = plain(text), *words[WORDS];
  int n = 0;
  for (char *w = strtok(low, " "); w && n < WORDS; w = strtok(NULL, " ")) words[n++] = w;
  if (!n) { show_used(); g_free(low); return; }
  GArray *hits = g_array_new(FALSE, FALSE, sizeof(hit));
  int many[RANKS] = {0};
  g_mutex_lock(&lock);
  // Which words the path to each folder has.
  guint8 *paths = g_malloc0(folders->len);
  for (guint i = 0; i < folders->len; i++) for (int w = 0; w < n; w++) if (strstr(g_array_index(folders, folder, i).low, words[w])) paths[i] |= 1 << w;
  for (guint i = 0; i < entries->len; i++) {
    const entry *e = &g_array_index(entries, entry, i);
    int worst = 0, named = 0;
    for (int w = 0; w < n && worst < RANKS; w++) {
      int p = place(e->low, words[w]);
      if (p == 3 && !(paths[e->in] >> w & 1)) worst = RANKS;
      worst += p;
      named += p < 3;
    }
    // At least one word has to be in the name itself. Otherwise all that's in a folder would come along with it.
    if (worst >= RANKS || !named) continue;
    // Below 32 are those used before.
    hit h = {i, 32 + worst * 32 + MIN(g_array_index(folders, folder, e->in).depth, 31) + (strlen(e->low) == strlen(words[0]) ? 0 : 1)};
    many[h.rank]++;
    g_array_append_val(hits, h);
  }
  g_free(paths);
  // Those used before go first.
  for (guint k = 0; k < used->len && hits->len; k++) {
    const char *path = used->pdata[k];
    for (guint i = 0; i < hits->len; i++) {
      hit *h = &g_array_index(hits, hit, i);
      const entry *e = &g_array_index(entries, entry, h->which);
      const char *in = g_array_index(folders, folder, e->in).path;
      gsize s = strlen(in);
      if (strncmp(path, in, s) || path[s] != '/' || strcmp(path + s + 1, e->name)) continue;
      many[h->rank]--;
      h->rank = MIN(k, 31);
      many[h->rank]++;
      break;
    }
  }
  // Only the best are worth sorting.
  int last = 0;
  for (int sum = many[0]; last < RANKS - 1 && sum < SHOWN;) sum += many[++last];
  GArray *best = g_array_new(FALSE, FALSE, sizeof(hit));
  for (guint i = 0; i < hits->len; i++) if (g_array_index(hits, hit, i).rank <= last) g_array_append_val(best, g_array_index(hits, hit, i));
  g_array_sort(best, by_rank);
  for (guint i = 0; i < MIN(best->len, SHOWN); i++) {
    const entry *e = &g_array_index(entries, entry, g_array_index(best, hit, i).which);
    show(g_build_filename(g_array_index(folders, folder, e->in).path, e->name, NULL), e->folder);
  }
  g_mutex_unlock(&lock);
  g_array_free(best, TRUE);
  g_array_free(hits, TRUE);
  g_free(low);
}
