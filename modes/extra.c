/* What vein has and rofi doesn't: a calculator, emoji, web search, files, and turning the computer off. They're modes like any other, so
   `-show calc` and -modes work, and from the lists of apps and commands they're one sign away: "=2+3", ":heart", "?cats", "/report", "!sleep". Which one is showing is decided by theme/view_inside.c's
   vein_look, before every search. A plugin or script with the same name goes first. */
#include <fontconfig/fontconfig.h>
#include <glib.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include "calc.h"
#include "extra.h"
#include "helper.h"
#include "history.h"
#include "mode-private.h"
#include "rofi.h"
#include "rofi-icon-fetcher.h"
#include "settings.h"
#include "theme.h"
#include "widgets/textbox.h"
#include "modes/modes.h"

typedef struct { char *shown, *worth, *icon; } row;
static GArray *rows;
static const char *note;
char *vein_copied;

static void clear_row(gpointer r) { g_free(((row *)r)->shown); g_free(((row *)r)->worth); g_free(((row *)r)->icon); }
void vein_row(char *shown, char *worth, char *icon) { row r = {shown, worth, icon}; g_array_append_val(rows, r); }
static void add(char *shown, char *worth) { vein_row(shown, worth, NULL); }

/** A setting from `configuration { vein { ... } }`. */
static Property *setting(PropertyType type, const char *name) {
  ThemeWidget *w = rofi_config_find_widget("vein", NULL, TRUE);
  Property *p = w ? rofi_theme_find_property(w, type, name, TRUE) : NULL;
  return p && p->type == type ? p : NULL;
}

// ---- calc ----

/* The last sums, the newest first, each as "15% of 80 = 12". The text after the last " = " is the result. */
enum { SUMS = 20 };
static char *sums(void) { return g_build_filename(cache_dir, "vein", "sums", NULL); }
static char **old_sums(void) {
  char *file = sums(), *all = NULL;
  if (!g_file_get_contents(file, &all, NULL, NULL) || !g_utf8_validate(all, -1, NULL)) { g_free(all); all = g_strdup(""); }
  char **lines = g_strsplit(all, "\n", SUMS + 1);
  g_free(all);
  g_free(file);
  return lines;
}
static const char *result_of(const char *line) { const char *r = g_strrstr(line, " = "); return r && r[3] ? r + 3 : NULL; }
static void keep_sum(const char *text, const char *result) {
  while (*text == ' ' || *text == '=') text++;
  if (!*text || strchr(text, '\n')) return;
  char *t = g_strchomp(g_strdup(text)), *file = sums(), *dir = g_path_get_dirname(file), **old = old_sums();
  GString *all = g_string_new(NULL);
  g_string_printf(all, "%s = %s\n", t, result);
  gsize same = all->len - 1;
  int n = 1;
  for (char **o = old; *o && n < SUMS; o++) if (result_of(*o) && !(strlen(*o) == same && !strncmp(*o, all->str, same))) { g_string_append_printf(all, "%s\n", *o); n++; }
  g_mkdir_with_parents(dir, 0755);
  // A sum can be about money: nobody else's business.
  g_file_set_contents_full(file, all->str, all->len, G_FILE_SET_CONTENTS_CONSISTENT, 0600, NULL);
  g_string_free(all, TRUE);
  g_strfreev(old);
  g_free(dir);
  g_free(file);
  g_free(t);
}
/** `text` with the last result for every "ans". */
static char *with_answer(const char *text) {
  if (!strstr(text, "ans")) return g_strdup(text);
  char **old = old_sums();
  const char *last = *old ? result_of(*old) : NULL;
  // Not in "time in Kansas".
  GRegex *word = g_regex_new("\\bans\\b", 0, 0, NULL);
  char *in = g_strdup_printf("(%s)", last ? last : "0"), *all = g_regex_replace_literal(word, text, -1, 0, in, 0, NULL);
  g_regex_unref(word);
  g_free(in);
  g_strfreev(old);
  return all ? all : g_strdup(text);
}
static void fill_sum(const char *text) {
  gboolean comma = *localeconv()->decimal_point == ',';
  struct calc c;
  note = "Enter copies it";
  // First, or 2027-03-01 would be a sum.
  GDateTime *now = g_date_time_new_now_local();
  gboolean date = vein_when(text, now);
  g_date_time_unref(now);
  if (date) return;
  note = "A sum, <b>15% of 80</b>, <b>5 km in miles</b>, <b>today + 90 days</b> or <b>time in Tokyo</b>";
  if (!calc(text, comma, &c)) return;
  note = "Enter copies it";
  char *t = calc_text(c.v, comma);
  add(*c.unit ? g_strdup_printf("%s %.*s", t, (int)strcspn(c.unit, " "), c.unit) : g_strdup(t), t);
  if (!c.bits) return;
  t = g_strdup_printf("0x%" G_GINT64_MODIFIER "x", (guint64)c.v);
  add(g_strdup(t), t);
  GString *b = g_string_new("0b");
  for (int i = 63 - (c.v >= 1 ? __builtin_clzll((guint64)c.v) : 63); i >= 0; i--) g_string_append_c(b, '0' + ((guint64)c.v >> i & 1));
  add(g_strdup(b->str), b->str);
  g_string_free(b, FALSE);
}
static void fill_calc(const char *text) {
  while (*text == ' ' || *text == '=') text++;
  if (*text) {
    char *t = with_answer(text);
    fill_sum(t);
    g_free(t);
    return;
  }
  note = "A sum, <b>15% of 80</b>, <b>5 km in miles</b>, <b>today + 90 days</b> or <b>time in Tokyo</b>";
  char **old = old_sums();
  for (char **o = old; *o; o++) if (result_of(*o)) add(g_strdup(*o), g_strdup(result_of(*o)));
  g_strfreev(old);
}

// ---- emoji ----

static const char table[] =
#include "emoji.txt.h"
    ;
typedef struct { const char *sign, *name, *more, *end; int used; } emoji;
static emoji *all;
static int emojis;
typedef struct { int which, rank; } hit;

static char *history(void) { return g_build_filename(cache_dir, "vein", "emoji", NULL); }
static void load_emoji(void) {
  if (all) return;
  for (const char *c = table; *c; c++) emojis += *c == '\n';
  all = g_new0(emoji, emojis);
  const char *at = table;
  for (int i = 0; i < emojis; i++) {
    all[i].sign = at;
    all[i].name = strchr(at, '\t') + 1;
    all[i].more = strchr(all[i].name, '\t') + 1;
    all[i].end = strchr(all[i].more, '\n');
    at = all[i].end + 1;
  }
  unsigned int n = 0;
  char *file = history(), **old = history_get_list(file, &n);
  for (unsigned int k = 0; k < n; k++) for (int i = 0; i < emojis; i++) {
    gsize size = all[i].name - 1 - all[i].sign;
    if (strlen(old[k]) == size && !memcmp(old[k], all[i].sign, size)) all[i].used = n - k;
  }
  g_strfreev(old);
  g_free(file);
}
/** How well one typed word fits: 0 is a word of the name, 1 one of its other words, 2 and 3 the start of those, 4 not at all. */
static int fits(const emoji *e, const char *w, gsize n) {
  int best = 4;
  for (const char *c = e->name; c < e->end; c++) {
    if (c != e->name && g_ascii_isalnum(c[-1])) continue;
    if (c + n > e->end || memcmp(c, w, n)) continue;
    best = MIN(best, (c < e->more ? 0 : 1) + (c + n < e->end && g_ascii_isalnum(c[n]) ? 2 : 0));
  }
  return best;
}
static int by_rank(gconstpointer a, gconstpointer b) {
  const hit *x = a, *y = b;
  return x->rank != y->rank ? x->rank - y->rank : all[x->which].used != all[y->which].used ? all[y->which].used - all[x->which].used : x->which - y->which;
}
static void fill_emoji(const char *text) {
  load_emoji();
  static int coloured = -1;
  if (coloured < 0) {
    // A smiling face in colour. Plain fonts have some of these signs, but far from all.
    FcPattern *want = FcPatternCreate();
    FcCharSet *face = FcCharSetCreate();
    FcCharSetAddChar(face, 0x1F970);
    FcPatternAddCharSet(want, FC_CHARSET, face);
    FcFontSet *found = FcFontList(NULL, want, NULL);
    coloured = found && found->nfont > 0;
    if (found) FcFontSetDestroy(found);
    FcCharSetDestroy(face);
    FcPatternDestroy(want);
  }
  note = coloured ? "Enter copies it" : "Enter copies it. To see them all, install an emoji font such as Noto Color Emoji";
  char *low = g_utf8_strdown(text, -1);
  for (char *c = low; *c; c++) if (*c == ':' || *c == '_') *c = ' ';
  char **words = g_strsplit(low, " ", -1);
  GArray *hits = g_array_new(FALSE, FALSE, sizeof(hit));
  for (int i = 0; i < emojis; i++) {
    hit h = {i, 0};
    gboolean whole = TRUE, named = FALSE;
    for (char **w = words; whole && *w; w++) if (**w) { int f = fits(&all[i], *w, strlen(*w)); whole = f < 4; named |= f % 2 == 0; h.rank += f * 8; }
    // The fewer other words the better: "red heart" before "heart with arrow".
    int spaces = 0;
    for (const char *c = all[i].name; c < all[i].more; c++) spaces += *c == ' ';
    h.rank += named ? MIN(spaces, 7) : 0;
    if (whole) g_array_append_val(hits, h);
  }
  g_array_sort(hits, by_rank);
  for (guint i = 0; i < hits->len; i++) {
    emoji *e = &all[g_array_index(hits, hit, i).which];
    char *sign = g_strndup(e->sign, e->name - 1 - e->sign);
    add(g_strdup_printf("%s  %.*s", sign, (int)(e->more - 1 - e->name), e->name), sign);
  }
  g_array_free(hits, TRUE);
  g_strfreev(words);
  g_free(low);
}

// ---- web ----

/** Whether it's an address and not something to look for: "github.com/x", but neither "a.b c" nor "main.c". */
static gboolean address(const char *t) {
  if (strchr(t, ' ')) return FALSE;
  if (g_str_has_prefix(t, "http://") || g_str_has_prefix(t, "https://")) return TRUE;
  gsize host = strcspn(t, "/:?#");
  char *name = g_strndup(t, host), *dot = strrchr(name, '.');
  static const char *const ends[] = {"com", "org", "net", "io", "dev", "app", "gov", "edu", "info", "me", "tv", "gg", "ai", "eu", "uk", "br", "de", "fr", "es", "it", "pt", "nl", "ca", "au", "jp", "wiki", "xyz", "co", NULL};
  gboolean yes = dot && dot != name && g_strv_contains(ends, dot + 1);
  g_free(name);
  return yes;
}
/* Places to look something up, by the word before it: "?yt cats". More can be added, or these changed, in `configuration { vein { yt: "..."; } }`. */
static const struct { const char *word, *name, *url; } sites[] = {
  {"w", "Wikipedia", "https://en.wikipedia.org/w/index.php?search=%s"}, {"yt", "YouTube", "https://www.youtube.com/results?search_query=%s"},
  {"gh", "GitHub", "https://github.com/search?q=%s"}, {"maps", "the map", "https://www.openstreetmap.org/search?query=%s"},
  {"aw", "the ArchWiki", "https://wiki.archlinux.org/index.php?search=%s"}, {"r", "Reddit", "https://www.reddit.com/search/?q=%s"},
};
static char *with(const char *url, const char *what) {
  char **parts = g_strsplit(url, "%s", 2), *q = g_uri_escape_string(what, NULL, FALSE), *all = g_strconcat(parts[0], q, parts[0] ? parts[1] : NULL, NULL);
  g_strfreev(parts);
  g_free(q);
  return all;
}
static void fill_site(const char *t) {
  gsize n = strcspn(t, " ");
  const char *what = t + n + strspn(t + n, " ");
  if (!*what) return;
  char *word = g_strndup(t, n);
  Property *p = strcmp(word, "extras") && strcmp(word, "search") ? setting(P_STRING, word) : NULL;
  const char *name = word, *url = p && strstr(p->value.s, "%s") ? p->value.s : NULL;
  for (gsize i = 0; i < G_N_ELEMENTS(sites); i++) if (!url && !strcmp(sites[i].word, word)) { name = sites[i].name; url = sites[i].url; }
  if (url) add(g_strdup_printf("Search %s for %s", name, what), with(url, what));
  g_free(word);
}
/* What a sign on its own does, for who forgot. Choosing one types it. */
static const struct { char sign; const char *what, *icon; } signs[] = {
  {'=', "Calculate, convert, or count days", "accessories-calculator"}, {'/', "Find a file", "system-file-manager"}, {':', "Emoji", "face-smile"},
  {'!', "Sleep, shut down, or quit a program", "system-shutdown"}, {'?', "Type on to search the web", "web-browser"},
};
static const Mode *asked_in;
static gboolean sign_works(char sign) { return !(sign == '/' && asked_in == &run_mode) && !(sign == '!' && asked_in == &combi_mode); }
static void fill_web(const char *text) {
  if (!strcmp(text, "?")) for (gsize i = 0; i < G_N_ELEMENTS(signs); i++) if (sign_works(signs[i].sign)) vein_row(g_strdup_printf("%c  %s", signs[i].sign, signs[i].what), g_strdup_printf("%c", signs[i].sign), g_strdup(signs[i].icon));
  char *t = g_strstrip(g_strdup(*text == '?' ? text + 1 : text));
  note = "Type what to look for, or an address. <b>w</b>, <b>yt</b>, <b>gh</b>, <b>maps</b>, <b>aw</b> or <b>r</b> in front searches there";
  if (*t) note = "Enter opens it";
  if (*t && address(t)) add(g_strdup_printf("Open %s", t), strstr(t, "://") ? g_strdup(t) : g_strconcat("https://", t, NULL));
  else if (*t) {
    Property *p = setting(P_STRING, "search");
    fill_site(t);
    add(g_strdup_printf("Search for %s", t), with(p ? p->value.s : "https://duckduckgo.com/?q=%s", t));
  }
  g_free(t);
}

// ---- files ----

static void fill_files(const char *text) {
  note = "Enter opens it, Shift+Enter shows its folder";
  // A path from the top isn't something to look for.
  gsize n = strcspn(text, " ");
  char *first = g_strndup(text, n);
  if (*text == '/' && n > 1) {
    if (g_file_test(text, G_FILE_TEST_EXISTS) && !(g_file_test(text, G_FILE_TEST_IS_EXECUTABLE) && !g_file_test(text, G_FILE_TEST_IS_DIR))) vein_row(g_markup_printf_escaped("Open %s", text), g_strdup(text), g_strdup("document-open"));
    else if (g_file_test(first, G_FILE_TEST_IS_EXECUTABLE) && !g_file_test(first, G_FILE_TEST_IS_DIR)) vein_row(g_markup_printf_escaped("Run %s", text), g_strconcat("!", text, NULL), g_strdup("system-run"));
  }
  g_free(first);
  vein_files(*text == '/' ? text + 1 : text);
}

// ---- power ----

/* Each can be replaced in `configuration { vein { lock: "command"; } }`. */
static const struct { const char *key, *name, *words, *icon; gboolean ask; } acts[] = {
  {"lock", "Lock", "lock screen", "system-lock-screen", FALSE},
  {"sleep", "Sleep", "sleep suspend", "system-suspend", FALSE},
  {"logout", "Log out", "log out logout exit quit leave", "system-log-out", TRUE},
  {"restart", "Restart", "restart reboot", "system-reboot", TRUE},
  {"shutdown", "Shut down", "shut down shutdown power off poweroff turn off halt", "system-shutdown", TRUE},
};
/* What the question on screen is about: a number in `acts`, or KILL and the program in `victim`. */
enum { KILL = 100 };
static int asking = -1;
static char *asked_for, *victim;

static gboolean there(const char *program) { char *p = g_find_program_in_path(program); g_free(p); return p != NULL; }
/** The command for `acts[i]`, or NULL if there's nothing here that can do it. */
static char *command(int i) {
  Property *p = setting(P_STRING, acts[i].key);
  if (p) return *p->value.s ? g_strdup(p->value.s) : NULL;
  const char *ctl = there("systemctl") ? "systemctl" : there("loginctl") ? "loginctl" : NULL, *session = g_getenv("XDG_SESSION_ID");
  static const char *const lockers[] = {"swaylock", "hyprlock", "betterlockscreen", "i3lock", "xsecurelock", "slock", NULL};
  switch (i) {
  case 0:
    for (int k = config.backend == DISPLAY_XCB ? 2 : 0, end = config.backend == DISPLAY_XCB ? 6 : 2; k < end; k++) if (there(lockers[k])) return g_strconcat(lockers[k], k == 2 ? " -l" : NULL, NULL);
    return NULL;
  case 1: return ctl ? g_strconcat(ctl, " suspend", NULL) : NULL;
  case 2:
    if (g_getenv("SWAYSOCK")) return g_strdup("swaymsg exit");
    if (g_getenv("HYPRLAND_INSTANCE_SIGNATURE")) return g_strdup("hyprctl dispatch exit");
    if (g_getenv("I3SOCK")) return g_strdup("i3-msg exit");
    return session && there("loginctl") ? g_strconcat("loginctl terminate-session ", session, NULL) : NULL;
  case 3: return ctl ? g_strconcat(ctl, " reboot", NULL) : NULL;
  default: return ctl ? g_strconcat(ctl, " poweroff", NULL) : NULL;
  }
}
static void fill_power(const char *text) {
  if (asking >= 0 && !g_strcmp0(text, asked_for)) {
    note = asking == KILL ? "What isn't saved in it may be lost. Shift+Enter quits it even if it hangs" : "Everything that's open will be closed";
    vein_row(g_strdup("No, go back"), g_strdup("no"), g_strdup("go-previous"));
    if (asking == KILL) { vein_row(g_strdup_printf("Yes, quit %s", victim), g_strconcat("k", victim, NULL), g_strdup("window-close")); return; }
    vein_row(g_strdup_printf("Yes, %c%s", g_ascii_tolower(*acts[asking].name), acts[asking].name + 1), g_strdup_printf("%d", asking), g_strdup(acts[asking].icon));
    return;
  }
  asking = -1;
  if (g_ascii_strncasecmp(text + (*text == '!'), "kill", 4) == 0) {
    note = "Which program should quit?";
    vein_programs(text + (*text == '!') + 4);
    return;
  }
  note = "What should the computer do?";
  char *low = g_ascii_strdown(text + (*text == '!'), -1), **words = g_strsplit(low, " ", -1);
  for (int i = 0; i < (int)G_N_ELEMENTS(acts); i++) {
    gboolean fits = TRUE;
    for (char **w = words; *w; w++) {
      const char *c = strstr(acts[i].words, *w);
      while (c && c != acts[i].words && c[-1] != ' ') c = strstr(c + 1, *w);
      if (**w && !c) fits = FALSE;
    }
    char *it = fits ? command(i) : NULL;
    if (it) vein_row(g_strdup(acts[i].name), g_strdup_printf("%d", i), g_strdup(acts[i].icon));
    g_free(it);
  }
  // Not among those that "!s" and the like find.
  if (!*g_strstrip(low)) vein_row(g_strdup("Quit a program"), g_strdup("!kill "), g_strdup("window-close"));
  g_strfreev(words);
  g_free(low);
}
static ModeMode quit_program(const char *name, const char *text, gboolean force) {
  if (asking == KILL && !g_strcmp0(name, victim)) { vein_kill(name, force); return MODE_EXIT; }
  asking = KILL;
  g_free(victim);
  victim = g_strdup(name);
  g_free(asked_for);
  asked_for = g_strdup(text);
  return RELOAD_DIALOG;
}
static ModeMode do_power(int i, const char *text) {
  if (i < 0) { asking = -1; return RELOAD_DIALOG; }
  if (acts[i].ask && asking < 0) {
    asking = i;
    g_free(asked_for);
    asked_for = g_strdup(text);
    return RELOAD_DIALOG;
  }
  char *it = command(i);
  gboolean ok = it && helper_execute_command(NULL, it, FALSE, NULL);
  g_free(it);
  return ok ? MODE_EXIT : RELOAD_DIALOG;
}

// ---- what they share ----

extern Mode calc_mode, emoji_mode, web_mode, files_mode, power_mode;
Mode *const vein_modes[] = {&calc_mode, &emoji_mode, &web_mode, &files_mode, &power_mode, NULL};
gboolean vein_is_extra(const Mode *m) { for (int i = 0; vein_modes[i]; i++) if (m == vein_modes[i]) return TRUE; return FALSE; }
Mode *vein_asked_for(const Mode *base, const char *text) {
  asked_in = base;
  Mode *m = *text == '=' ? &calc_mode : *text == ':' ? &emoji_mode : *text == '?' ? &web_mode : NULL;
  // Among the commands a "/" starts one, and in combi a "!" picks a mode.
  if (*text == '/' && sign_works('/')) m = &files_mode;
  if (*text == '!' && sign_works('!')) m = &power_mode;
  return m && vein_wanted() ? m : NULL;
}
void vein_fill(Mode *m, const char *text) {
  if (!rows) { rows = g_array_new(FALSE, FALSE, sizeof(row)); g_array_set_clear_func(rows, clear_row); }
  g_array_set_size(rows, 0);
  if (m == &calc_mode) fill_calc(text); else if (m == &emoji_mode) fill_emoji(text); else if (m == &files_mode) fill_files(text); else if (m == &power_mode) fill_power(text); else fill_web(text);
}

static int start(G_GNUC_UNUSED Mode *m) { return TRUE; }
static void stop(G_GNUC_UNUSED Mode *m) {}
static unsigned int count(G_GNUC_UNUSED const Mode *m) { return rows ? rows->len : 0; }
static row *at(unsigned int i) { return &g_array_index(rows, row, i); }
static Mode *held_mode;
static char *held_text, *held;
void vein_hold(Mode *m, const char *text, unsigned int i) {
  // More files come in while someone may be on their way down the list. The first row is always the best one so far.
  gboolean same = m == held_mode && !g_strcmp0(text, held_text) && m == &files_mode && i && i < count(m);
  g_free(held);
  held = same ? g_strdup(at(i)->worth) : NULL;
  held_mode = m;
  g_free(held_text);
  held_text = g_strdup(text);
}
int vein_held(void) {
  if (held) for (guint i = 0; i < rows->len; i++) if (!strcmp(at(i)->worth, held)) return i;
  // A question starts at "No".
  return asking >= 0 && held_mode == &power_mode ? 0 : -1;
}
// They come here already picked and sorted.
static int match(G_GNUC_UNUSED const Mode *m, G_GNUC_UNUSED rofi_int_matcher **t, G_GNUC_UNUSED unsigned int i) { return TRUE; }
static char *shown(const Mode *m, unsigned int i, int *state, G_GNUC_UNUSED GList **l, int get) { if (m == &files_mode) *state |= MARKUP; return get && i < count(m) ? g_strdup(at(i)->shown) : NULL; }
static char *worth(G_GNUC_UNUSED const Mode *m, unsigned int i) { return i < count(m) ? g_strdup(at(i)->worth) : g_strdup(""); }
static cairo_surface_t *picture(const Mode *m, unsigned int i, unsigned int height) {
  if (i >= count(m)) return NULL;
  const char *name = at(i)->icon ? at(i)->icon : m == &calc_mode ? "accessories-calculator" : m == &web_mode ? "web-browser" : NULL;
  return name ? rofi_icon_fetcher_get(rofi_icon_fetcher_query(name, height)) : NULL;
}
static char *message(G_GNUC_UNUSED const Mode *m) { return g_strdup(note); }
static char *no_search(G_GNUC_UNUSED Mode *m, G_GNUC_UNUSED const char *t) { return g_strdup(""); }

static gboolean open_it(const char *what) {
  char **words = g_new0(char *, 3);
  words[0] = g_strdup(config.drun_url_launcher);
  words[1] = g_strdup(what);
  // This frees them.
  return helper_execute(NULL, words, "", config.drun_url_launcher, NULL);
}
static ModeMode result(Mode *m, int what, char **input, unsigned int i) {
  if (what & MENU_CANCEL) return MODE_EXIT;
  if (what & MENU_CUSTOM_COMMAND) return what & MENU_LOWER_MASK;
  if (!(what & MENU_OK) || i >= count(m)) return RELOAD_DIALOG;
  const char *it = at(i)->worth;
  // One of the signs, or a menu in this one: type it.
  if ((m == &web_mode && !it[1]) || (m == &power_mode && *it == '!')) {
    char *next = g_strdup(it);
    g_free(*input);
    *input = next;
    return RELOAD_DIALOG;
  }
  if (m == &power_mode && *it == 'k') return quit_program(it + 1, *input, what & MENU_CUSTOM_ACTION);
  if (m == &power_mode) return do_power(*it == 'n' ? -1 : atoi(it), *input);
  if (m == &files_mode && *it == '!') return helper_execute_command(NULL, it + 1, FALSE, NULL) ? MODE_EXIT : RELOAD_DIALOG;
  if (m == &files_mode) {
    char *in = what & MENU_CUSTOM_ACTION ? g_path_get_dirname(it) : g_strdup(it);
    gboolean ok = open_it(in);
    if (ok) vein_opened(it);
    g_free(in);
    return ok ? MODE_EXIT : RELOAD_DIALOG;
  }
  if (m == &web_mode) return open_it(it) ? MODE_EXIT : RELOAD_DIALOG;
  if (!vein_can_copy()) { note = "Copying on Wayland needs <b>wl-copy</b>, from wl-clipboard"; rofi_view_error_dialog(note, TRUE); return RELOAD_DIALOG; }
  vein_copied = g_strdup(it);
  if (m == &calc_mode && (*input)[strspn(*input, " =")]) keep_sum(*input, at(0)->worth);
  if (m == &emoji_mode) {
    char *file = history(), *dir = g_path_get_dirname(file);
    g_mkdir_with_parents(dir, 0755);
    history_set(file, it);
    g_free(dir);
    g_free(file);
  }
  return MODE_EXIT;
}

#define EXTRA(sym, n) Mode sym = {.name = n, .cfg_name_key = "display-" n, ._init = start, ._destroy = stop, ._get_num_entries = count, ._result = result, ._token_match = match, \
  ._get_display_value = shown, ._get_completion = worth, ._get_icon = picture, ._preprocess_input = no_search, ._get_message = message, .type = MODE_TYPE_SWITCHER}
EXTRA(calc_mode, "calc");
EXTRA(emoji_mode, "emoji");
EXTRA(web_mode, "web");
EXTRA(files_mode, "files");
EXTRA(power_mode, "power");
