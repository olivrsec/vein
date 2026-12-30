/* The user's running programs, for "!kill". One that has many processes, such as a browser, is one row. The biggest comes first. */
#include <glib.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "extra.h"

typedef struct { char *name; int many; guint64 kb; } program;
static void clear(gpointer p) { g_free(((program *)p)->name); }
static int biggest(gconstpointer a, gconstpointer b) {
  const program *x = a, *y = b;
  return x->kb != y->kb ? (x->kb < y->kb ? 1 : -1) : strcmp(x->name, y->name);
}
/** What a process is called: the file it runs, unless that only runs others. NULL if it's someone else's, a part of the system or this one. */
static char *name_of(int pid) {
  char file[64], exe[4096];
  struct stat s;
  g_snprintf(file, sizeof file, "/proc/%d", pid);
  if (pid < 2 || pid == getpid() || stat(file, &s) || s.st_uid != getuid()) return NULL;
  g_snprintf(file, sizeof file, "/proc/%d/exe", pid);
  ssize_t n = readlink(file, exe, sizeof exe - 1);
  if (n <= 0) return NULL;
  exe[n] = 0;
  // Updated since it was started.
  if (g_str_has_suffix(exe, " (deleted)")) exe[n - 10] = 0;
  char *name = g_path_get_basename(exe), *comm = NULL;
  static const char *const runners[] = {"python", "perl", "ruby", "node", "bash", "dash", "sh", "zsh", "java", "wine", "electron", "busybox", "ld-linux", "gjs"};
  for (gsize i = 0; i < G_N_ELEMENTS(runners); i++) if (g_str_has_prefix(name, runners[i])) {
    g_snprintf(file, sizeof file, "/proc/%d/comm", pid);
    if (g_file_get_contents(file, &comm, NULL, NULL) && *g_strchomp(comm)) { g_free(name); return comm; }
    g_free(comm);
    break;
  }
  return name;
}
static guint64 memory(int pid) {
  char file[64];
  unsigned long all = 0, mapped = 0, shared = 0;
  g_snprintf(file, sizeof file, "/proc/%d/statm", pid);
  FILE *f = fopen(file, "re");
  if (!f) return 0;
  if (fscanf(f, "%lu %lu %lu", &all, &mapped, &shared) != 3) mapped = shared = 0;
  fclose(f);
  return (guint64)(mapped > shared ? mapped - shared : 0) * (sysconf(_SC_PAGESIZE) / 1024);
}

void vein_programs(const char *text) {
  GDir *proc = g_dir_open("/proc", 0, NULL);
  if (!proc) return;
  GArray *all = g_array_new(FALSE, FALSE, sizeof(program));
  g_array_set_clear_func(all, clear);
  char *want = g_ascii_strdown(text, -1);
  g_strstrip(want);
  for (const char *d; (d = g_dir_read_name(proc));) {
    int pid = atoi(d);
    char *name = name_of(pid), *low = name ? g_ascii_strdown(name, -1) : NULL;
    if (name && strstr(low, want)) {
      program *p = NULL;
      for (guint i = 0; i < all->len && !p; i++) if (!strcmp(g_array_index(all, program, i).name, name)) p = &g_array_index(all, program, i);
      if (!p) { program new = {g_strdup(name), 0, 0}; g_array_append_val(all, new); p = &g_array_index(all, program, all->len - 1); }
      p->many++;
      p->kb += memory(pid);
    }
    g_free(low);
    g_free(name);
  }
  g_dir_close(proc);
  g_array_sort(all, biggest);
  for (guint i = 0; i < all->len; i++) {
    program *p = &g_array_index(all, program, i);
    char *size = p->kb < 1024 * 1024 ? g_strdup_printf("%d MB", (int)((p->kb + 512) / 1024)) : g_strdup_printf("%.1f GB", p->kb / 1048576.0);
    char *many = p->many > 1 ? g_strdup_printf(", %d processes", p->many) : g_strdup("");
    vein_row(g_strdup_printf("%s  %s%s", p->name, size, many), g_strconcat("k", p->name, NULL), g_strdup("application-x-executable"));
    g_free(many);
    g_free(size);
  }
  g_free(want);
  g_array_free(all, TRUE);
}
/** Asks all of `name`'s processes to stop, or with `force` stops them without asking. */
void vein_kill(const char *name, gboolean force) {
  GDir *proc = g_dir_open("/proc", 0, NULL);
  if (!proc) return;
  for (const char *d; (d = g_dir_read_name(proc));) {
    int pid = atoi(d);
    char *its = name_of(pid);
    if (its && !strcmp(its, name)) kill(pid, force ? SIGKILL : SIGTERM);
    g_free(its);
  }
  g_dir_close(proc);
}
