/* What vein has and rofi doesn't: a calculator, emoji and web search. They're modes like any other, so `-show calc` and -modes work, and
   from the lists of apps and commands they're one sign away: "=2+3", ":heart", "?cats". Which one is showing is decided by theme/view_inside.c's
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
#include "settings.h"
#include "theme.h"

typedef struct { char *shown, *worth; } row;
static GArray *rows;
static const char *note;
char *vein_copied;

static void clear_row(gpointer r) { g_free(((row *)r)->shown); g_free(((row *)r)->worth); }
static void add(char *shown, char *worth) { row r = {shown, worth}; g_array_append_val(rows, r); }

/** A setting from `configuration { vein { ... } }`. */
static Property *setting(PropertyType type, const char *name) {
  ThemeWidget *w = rofi_config_find_widget("vein", NULL, TRUE);
  Property *p = w ? rofi_theme_find_property(w, type, name, TRUE) : NULL;
  return p && p->type == type ? p : NULL;
}

// ---- calc ----

static void fill_calc(const char *text) {
  while (*text == ' ' || *text == '=') text++;
  gboolean comma = *localeconv()->decimal_point == ',';
  struct calc c;
  note = "A sum, <b>15% of 80</b>, <b>5 km in miles</b> or <b>255 in hex</b>";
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
static void fill_web(const char *text) {
  char *t = g_strstrip(g_strdup(*text == '?' ? text + 1 : text));
  note = "Type what to look for, or an address";
  if (*t && address(t)) {
    note = "Enter opens it";
    add(g_strdup_printf("Open %s", t), strstr(t, "://") ? g_strdup(t) : g_strconcat("https://", t, NULL));
  } else if (*t) {
    note = "Enter opens it";
    Property *p = setting(P_STRING, "search");
    char **parts = g_strsplit(p ? p->value.s : "https://duckduckgo.com/?q=%s", "%s", 2), *q = g_uri_escape_string(t, NULL, FALSE);
    add(g_strdup_printf("Search for %s", t), g_strconcat(parts[0], q, parts[0] ? parts[1] : NULL, NULL));
    g_strfreev(parts);
    g_free(q);
  }
  g_free(t);
}

// ---- what they share ----

extern Mode calc_mode, emoji_mode, web_mode;
Mode *const vein_modes[] = {&calc_mode, &emoji_mode, &web_mode, NULL};
gboolean vein_is_extra(const Mode *m) { for (int i = 0; vein_modes[i]; i++) if (m == vein_modes[i]) return TRUE; return FALSE; }
Mode *vein_asked_for(const char *text) {
  Mode *m = *text == '=' ? &calc_mode : *text == ':' ? &emoji_mode : *text == '?' ? &web_mode : NULL;
  return m && vein_wanted() ? m : NULL;
}
void vein_fill(Mode *m, const char *text) {
  if (!rows) { rows = g_array_new(FALSE, FALSE, sizeof(row)); g_array_set_clear_func(rows, clear_row); }
  g_array_set_size(rows, 0);
  if (m == &calc_mode) fill_calc(text); else if (m == &emoji_mode) fill_emoji(text); else fill_web(text);
}

static int start(G_GNUC_UNUSED Mode *m) { return TRUE; }
static void stop(G_GNUC_UNUSED Mode *m) {}
static unsigned int count(G_GNUC_UNUSED const Mode *m) { return rows ? rows->len : 0; }
static row *at(unsigned int i) { return &g_array_index(rows, row, i); }
// They come here already picked and sorted.
static int match(G_GNUC_UNUSED const Mode *m, G_GNUC_UNUSED rofi_int_matcher **t, G_GNUC_UNUSED unsigned int i) { return TRUE; }
static char *shown(G_GNUC_UNUSED const Mode *m, unsigned int i, G_GNUC_UNUSED int *state, G_GNUC_UNUSED GList **l, int get) { return get && i < count(m) ? g_strdup(at(i)->shown) : NULL; }
static char *worth(G_GNUC_UNUSED const Mode *m, unsigned int i) { return i < count(m) ? g_strdup(at(i)->worth) : g_strdup(""); }
static char *message(G_GNUC_UNUSED const Mode *m) { return g_strdup(note); }
static char *no_search(G_GNUC_UNUSED Mode *m, G_GNUC_UNUSED const char *t) { return g_strdup(""); }

static ModeMode result(Mode *m, int what, G_GNUC_UNUSED char **input, unsigned int i) {
  if (what & MENU_CANCEL) return MODE_EXIT;
  if (what & MENU_CUSTOM_COMMAND) return what & MENU_LOWER_MASK;
  if (!(what & MENU_OK) || i >= count(m)) return RELOAD_DIALOG;
  const char *it = at(i)->worth;
  if (m == &web_mode) {
    char **words = g_new0(char *, 3);
    words[0] = g_strdup(config.drun_url_launcher);
    words[1] = g_strdup(it);
    // This frees them.
    return helper_execute(NULL, words, "", config.drun_url_launcher, NULL) ? MODE_EXIT : RELOAD_DIALOG;
  }
  if (!vein_can_copy()) { note = "Copying on Wayland needs <b>wl-copy</b>, from wl-clipboard"; rofi_view_error_dialog(note, TRUE); return RELOAD_DIALOG; }
  vein_copied = g_strdup(it);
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
  ._get_display_value = shown, ._get_completion = worth, ._preprocess_input = no_search, ._get_message = message, .type = MODE_TYPE_SWITCHER}
EXTRA(calc_mode, "calc");
EXTRA(emoji_mode, "emoji");
EXTRA(web_mode, "web");
