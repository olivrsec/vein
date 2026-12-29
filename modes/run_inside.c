/* rofi's run mode, which reads every folder in PATH on each start. The list is kept in a file instead, for as long as those folders
   stay the same, and for a day at most because a file can also be made executable without its folder changing. */
#include "source/modes/run.c"
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>

/* The file: this, the folders as below, then for each command its name and how to type it in a shell, all ending in NUL. */
struct head { char kind[8]; gint64 made; guint32 folders, commands, bytes, unused; };
static const char KIND[8] = "VCMDS1";

/* PATH and the home folder, and when each folder was changed. */
static GString *folders(void) {
  const char *path = g_getenv("PATH");
  GString *s = g_string_new(g_get_home_dir());
  g_string_append_c(s, '\n');
  char **dirs = g_strsplit(path ? path : "", ":", -1);
  for (int i = 0; dirs[i]; i++) {
    char *full = rofi_expand_path(dirs[i]);
    struct stat st = {0};
    if (stat(full, &st)) memset(&st, 0, sizeof st);
    g_string_append_printf(s, "%s %lld.%ld\n", dirs[i], (long long)st.st_mtim.tv_sec, st.st_mtim.tv_nsec);
    g_free(full);
  }
  g_strfreev(dirs);
  return s;
}

static char *list_path(void) { return g_build_filename(g_get_user_cache_dir(), "vein", "commands", NULL); }

/* The saved list, if it's still right. */
static const struct head *saved(const GString *where) {
  char *path = list_path();
  int fd = open(path, O_RDONLY | O_CLOEXEC);
  g_free(path);
  struct stat st;
  const struct head *h = NULL;
  if (fd >= 0 && !fstat(fd, &st) && st.st_size > (off_t)sizeof *h) {
    void *d = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE | MAP_POPULATE, fd, 0);
    if (d != MAP_FAILED) {
      h = d;
      gint64 age = time(NULL) - h->made;
      if (memcmp(h->kind, KIND, 8) || age < 0 || age > 86400 || h->folders != where->len + 1 || h->folders > st.st_size - sizeof *h ||
          h->bytes != st.st_size - sizeof *h - h->folders || memcmp(h + 1, where->str, where->len) || ((char *)d)[st.st_size - 1]) { munmap(d, st.st_size); h = NULL; }
    }
  }
  if (fd >= 0) close(fd);
  return h;
}

static void save(const GString *where, const RunEntry *list, unsigned n) {
  struct head h = {.made = time(NULL), .folders = where->len + 1};
  memcpy(h.kind, KIND, 8);
  GString *out = g_string_sized_new(1 << 17);
  g_string_append_len(out, (char *)&h, sizeof h);
  g_string_append_len(out, where->str, where->len + 1);
  for (unsigned i = 0; i < n; i++) {
    if (list[i].from_history) continue;
    g_string_append_len(out, list[i].entry, strlen(list[i].entry) + 1);
    g_string_append_len(out, list[i].exec, strlen(list[i].exec) + 1);
    h.commands++;
  }
  h.bytes = out->len - sizeof h - h.folders;
  memcpy(out->str, &h, sizeof h);
  char *path = list_path(), *dir = g_path_get_dirname(path);
  g_mkdir_with_parents(dir, 0700);
  g_file_set_contents(path, out->str, out->len, NULL);
  g_free(dir); g_free(path);
  g_string_free(out, TRUE);
}

static char *history_file(void) { return g_build_filename(cache_dir, RUN_CACHE_FILE, NULL); }

/* As get_apps(), but from the file. Commands in the history come first, and aren't repeated. */
static RunEntry *quick(unsigned *length) {
  if (!g_getenv("PATH") || (config.run_list_command && *config.run_list_command)) return get_apps(length);
  GString *where = folders();
  const struct head *h = saved(where);
  if (!h) {
    // What's in the history isn't in the list, so make it without one.
    const char *keep = cache_dir;
    cache_dir = "/nonexistent";
    unsigned n = 0;
    RunEntry *all = get_apps(&n);
    cache_dir = keep;
    if (all) save(where, all, n);
    h = saved(where);
  }
  g_string_free(where, TRUE);
  if (!h) return get_apps(length);
  char *path = history_file();
  unsigned n = 0;
  char **was = history_get_list(path, &n);
  g_free(path);
  RunEntry *list = g_malloc0(((gsize)n + h->commands + 1) * sizeof *list);
  for (unsigned i = 0; i < n; i++) {
    char *cut = strchr(was[i], '\x1f');
    if (cut) *cut = 0;
    list[i].entry = was[i];
    list[i].exec = cut ? cut + 1 : was[i];
    list[i].from_history = TRUE;
  }
  const unsigned recent = n;
  const char *at = (const char *)(h + 1) + h->folders, *end = at + h->bytes;
  for (guint32 i = 0; i < h->commands && at < end; i++) {
    const char *name = at, *exec = name + strlen(name) + 1;
    if (exec >= end) break;
    at = exec + strlen(exec) + 1;
    gboolean seen = FALSE;
    for (unsigned k = 0; k < recent && !seen; k++) seen = list[k].entry[0] == name[0] && !strcmp(list[k].entry, name);
    if (!seen) { list[n].entry = (char *)name; list[n].exec = (char *)exec; n++; }
  }
  *length = n;
  return list;
}

static int vein_run_init(Mode *sw) {
  if (!sw->private_data) {
    RunModePrivateData *pd = g_malloc0(sizeof *pd);
    sw->private_data = pd;
    pd->cmd_list = quick(&pd->cmd_list_length);
  }
  return TRUE;
}
/* The texts are in the file's memory, not each on its own, so there's little to free, and it only happens when an entry is deleted. */
static void vein_run_destroy(Mode *sw) {
  RunModePrivateData *pd = sw->private_data;
  if (pd && pd->completer) { mode_destroy(pd->completer); g_free(pd->completer); }
  g_free(pd);
  sw->private_data = NULL;
}
static ModeMode vein_run_result(Mode *sw, int what, char **input, unsigned line) {
  RunModePrivateData *pd = sw->private_data;
  if ((what & MENU_ENTRY_DELETE) && !(what & MENU_OK) && !((what & MENU_CUSTOM_INPUT) && *input && **input) && !pd->file_complete && line < pd->cmd_list_length) {
    delete_entry(&pd->cmd_list[line]);
    vein_run_destroy(sw);
    vein_run_init(sw);
    return RELOAD_DIALOG;
  }
  return run_mode_result(sw, what, input, line);
}
__attribute__((constructor)) static void swap(void) { run_mode._init = vein_run_init; run_mode._destroy = vein_run_destroy; run_mode._result = vein_run_result; }

const char *vein_run_id(const void *data, unsigned int line) {
  static char *id;
  const RunModePrivateData *d = data;
  g_free(id);
  id = d && line < d->cmd_list_length ? g_strdup_printf("%s\x1f%s", d->cmd_list[line].entry, d->cmd_list[line].exec) : g_strdup("");
  return id;
}
