/* rofi's view with two things added before and after each search; everything else is as in rofi. Used in vein-theme and vein-modes.

   - Before: in vein-modes, "=", ":", "?", "/" and "!" bring up the modes in modes/extra.c.
   - After: if no app matches, those whose names are closest to what was typed are listed. */
#include <glib.h>
#include "rofi.h"
#include "view.h"
#include "view-internal.h"
#include "mode.h"
#include "modes/modes.h"
#include "settings.h"

static void vein_look(RofiViewState *s);
static void vein_guess(RofiViewState *s);
static void vein_hold_on(RofiViewState *s);
// These are the first and the last thing a search does, and view.c does neither anywhere else.
#define g_timer_new() (vein_look(state), g_timer_new())
#define listview_set_num_elements(l, n) (vein_guess(state), listview_set_num_elements(l, state->filtered_lines), vein_hold_on(state))
#ifdef VEIN_MODES
#include "xcb.h"
#include "extra.h"
// rofi's Ctrl+C copies, but only for as long as the window is open, and not on Wayland. There, this is all
// it does with `data`; pasting asks for the same thing, but has none.
static char *const data = NULL;
#define xcb_stuff_set_clipboard(t) (g_free(vein_copied), vein_copied = g_strdup(t), xcb_stuff_set_clipboard(t))
#define DISPLAY_WAYLAND (data ? (void)(g_free(vein_copied), vein_copied = g_strdup(data)) : (void)0, DISPLAY_WAYLAND)
#endif
#include "source/view.c"
#undef g_timer_new
#undef listview_set_num_elements
#undef DISPLAY_WAYLAND

#ifdef VEIN_MODES
/* The list the sign was typed in, while one of ours is shown in its place. */
static Mode *home;
void vein_settle(void) { home = NULL; }

static void vein_look(RofiViewState *s) {
  static gboolean ours, sorted;
  if (!s->sw || !s->text) return;
  const char *text = s->text->text;
  Mode *base = home && vein_is_extra(s->sw) ? home : s->sw, *want = base;
  if (base == &drun_mode || base == &run_mode || base == &combi_mode) { Mode *m = vein_asked_for(base, text); if (m) want = m; }
  if (want != s->sw) {
    home = want == base ? NULL : base;
    s->sw = want;
    s->reload = TRUE;
    rofi_view_update_prompt(s);
    listview_set_selected(s->list_view, 0);
  }
  gboolean now = vein_is_extra(want);
  // Ours come in the right order already.
  if (now && !ours) { sorted = config.sort; config.sort = FALSE; } else if (!now && ours) config.sort = sorted;
  ours = now;
  if (now) {
    unsigned int row = listview_get_selected(s->list_view);
    vein_hold(want, text, row < s->filtered_lines ? s->line_map[row] : 0);
    vein_fill(want, text); s->reload = TRUE;
  }
}
static void vein_hold_on(RofiViewState *s) {
  int row = s->sw && vein_is_extra(s->sw) ? vein_held() : -1;
  if (row >= 0) listview_set_selected(s->list_view, row);
}
#else
static void vein_look(G_GNUC_UNUSED RofiViewState *s) {}
static void vein_hold_on(G_GNUC_UNUSED RofiViewState *s) {}
#endif

/** Whether the user wants more than rofi has: `configuration { vein { extras: false; } }` turns it off. */
gboolean vein_wanted(void) {
  ThemeWidget *w = rofi_config_find_widget("vein", NULL, TRUE);
  Property *p = w ? rofi_theme_find_property(w, P_BOOLEAN, "extras", TRUE) : NULL;
  return !p || p->type != P_BOOLEAN || p->value.b;
}

enum { LONGEST_WORD = 32, FAR = 99 };
/** How many slips are between `t` and the start of `w`: a letter wrong, missing, too many, or two swapped. */
static int slips(const char *t, int m, const char *w, int n) {
  int d[LONGEST_WORD + 1][LONGEST_WORD + 1], best = FAR;
  n = MIN(n, m + 2);
  for (int i = 0; i <= m; i++) for (int j = 0; j <= n; j++) {
    if (!i || !j) { d[i][j] = i + j; continue; }
    int c = MIN(MIN(d[i - 1][j], d[i][j - 1]) + 1, d[i - 1][j - 1] + (t[i - 1] != w[j - 1]));
    if (i > 1 && j > 1 && t[i - 1] == w[j - 2] && t[i - 2] == w[j - 1]) c = MIN(c, d[i - 2][j - 2] + 1);
    d[i][j] = c;
  }
  for (int j = 0; j <= n; j++) best = MIN(best, d[m][j]);
  return best;
}
/** The same for the closest word of `name`, or all of it without spaces. vein/near.blood has this too. */
int vein_near(const char *t, int m, const char *name) {
  int best = FAR, most = m < 7 ? 1 : 2, n = 0;
  char joined[LONGEST_WORD];
  for (const char *c = name;;) {
    char w[LONGEST_WORD];
    int k = 0;
    for (; g_ascii_isalnum(*c) || (guint8)*c >= 128; c++) {
      if (k < LONGEST_WORD) w[k++] = g_ascii_tolower(*c);
      if (n < LONGEST_WORD) joined[n++] = g_ascii_tolower(*c);
    }
    int s = slips(t, m, w, k);
    // Two slips and another first letter is too much of a guess.
    if (s < best && (s < 2 || *w == *t)) best = s;
    if (!*c) break;
    c++;
  }
  int s = slips(t, m, joined, n);
  if (s < best && (s < 2 || *joined == *t)) best = s;
  return best <= most ? best : FAR;
}

static void vein_guess(RofiViewState *s) {
  if (s->filtered_lines || s->sw != &drun_mode || !s->text) return;
  const char *text = s->text->text;
  int m = strlen(text);
  if (m < 4 || m > LONGEST_WORD - 2) return;
  char t[LONGEST_WORD];
  for (int i = 0; i < m; i++) { if (!g_ascii_isalnum(text[i])) return; t[i] = g_ascii_tolower(text[i]); }
  if (!vein_wanted()) return;
  // Then Enter should run that.
  char *program = g_find_program_in_path(text);
  g_free(program);
  if (program) return;
  guint8 *far = g_malloc(s->num_lines + 1);
  int best = FAR;
  for (unsigned int i = 0; i < s->num_lines; i++) {
    char *name = mode_get_completion(s->sw, i);
    far[i] = name ? vein_near(t, m, name) : FAR;
    best = MIN(best, far[i]);
    g_free(name);
  }
  if (best < FAR) for (unsigned int i = 0; i < s->num_lines; i++) if (far[i] == best) s->line_map[s->filtered_lines++] = i;
  g_free(far);
}
