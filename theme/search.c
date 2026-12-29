/* rofi's searching and sorting with the same results and less work, which shows in long lists. rofi's versions, in vendor/rofi/source/helper.c, look up
   the lower case of every letter for every letter typed, and run a regular expression on every line. Anything unusual is still left to them.
   tools/search_test.c compares the two. */
#include <glib.h>
#include <limits.h>
#include <string.h>
#include "helper.h"
#include "settings.h"

enum { LONGEST = 256 };
enum { LOWEST = INT_MIN / 2 };
enum { LOW, UP, NUMBER, OTHER };

static guint8 class_of[128], lower_of[128];
__attribute__((constructor)) static void prepare(void) {
  for (int c = 0; c < 128; c++) {
    class_of[c] = c >= 'a' && c <= 'z' ? LOW : c >= 'A' && c <= 'Z' ? UP : c >= '0' && c <= '9' ? NUMBER : OTHER;
    lower_of[c] = c >= 'A' && c <= 'Z' ? c + 32 : c;
  }
}

static inline gunichar next(const char **at) {
  guint8 c = **at;
  if (c < 128) { ++*at; return c; }
  gunichar u = g_utf8_get_char(*at);
  *at = g_utf8_next_char(*at);
  return u;
}
static inline gunichar lowered(gunichar c) { return c < 128 ? lower_of[c] : g_unichar_tolower(c); }
static inline int kind(gunichar c) { return c < 128 ? class_of[c] : g_unichar_islower(c) ? LOW : g_unichar_isupper(c) ? UP : g_unichar_isdigit(c) ? NUMBER : OTHER; }

/** As rofi_scorer_fuzzy_evaluate. */
int vein_score(const char *pattern, glong plen, const char *text, glong n, int exact) {
  if (n > LONGEST) return -LOWEST;
  gunichar c[LONGEST];
  int worth[LONGEST], best[LONGEST];
  int before = OTHER;
  for (glong i = 0; i < n; i++) {
    gunichar u = next(&text);
    int now = kind(u);
    worth[i] = before == OTHER && now != OTHER ? 50 : (before == LOW && now == UP) || (before != NUMBER && now == NUMBER) ? 44 : now == OTHER ? 40 : 0;
    before = now;
    c[i] = exact ? u : lowered(u);
    best[i] = LOWEST;
  }
  gboolean first = TRUE, start = TRUE;
  // What aligning up to the letter before gave: just before this one, and the most of anything further left. rofi doesn't clear them
  // in between letters, which counts when the pattern isn't there at all.
  int corner = 0, most = 0;
  for (glong k = 0; k < plen; k++) {
    gunichar p = next(&pattern);
    if (p < 128 ? p == ' ' || (p >= '\t' && p <= '\r' && p != '\v') : g_unichar_isspace(p)) { start = TRUE; continue; }
    if (!exact) p = lowered(p);
    int left = LOWEST;
    for (glong i = 0; i < n; i++) {
      int was = best[i];
      left = MAX(left - 5, was);
      if (c[i] == p) {
        int t = worth[i] * (start ? 2 : 1);
        best[i] = first ? -4 * (int)i + t : MAX(corner + 45, most + t);
      } else best[i] = LOWEST;
      corner = was;
      most = left;
    }
    first = start = FALSE;
  }
  int left = LOWEST;
  for (glong i = 0; i < n; i++) left = MAX(left - 5, best[i]);
  return -left;
}

/** As levenshtein. */
unsigned int vein_distance(const char *needle, glong m, const char *text, glong n, int exact) {
  if (m == G_MAXLONG) return UINT_MAX;
  if (m > LONGEST) return levenshtein(needle, m, text, n, exact);
  gunichar want[LONGEST];
  unsigned int column[LONGEST + 1];
  for (glong y = 0; y < m; y++) { gunichar u = next(&needle); want[y] = exact ? u : lowered(u); }
  for (glong y = 0; y <= m; y++) column[y] = y;
  for (glong x = 1; x <= n; x++) {
    gunichar c = next(&text);
    if (!exact) c = lowered(c);
    unsigned int corner = x - 1, up = x;
    column[0] = x;
    for (glong y = 1; y <= m; y++) {
      unsigned int was = column[y], a = MIN(was, up) + 1, b = corner + (want[y - 1] != c);
      up = column[y] = MIN(a, b);
      corner = was;
    }
  }
  return column[m];
}

/* What's being searched for, when it's simple: plain letters, looked for in one piece or in order. Set before the threads that match begin. */
static struct { const rofi_int_matcher *of; gboolean loose, exact; int n; guint8 text[64]; } simple[16];
static int simples;

void vein_forget(rofi_int_matcher **tokens) { simples = 0; helper_tokenize_free(tokens); }

rofi_int_matcher **vein_tokenize(const char *input, int exact) {
  rofi_int_matcher **tokens = helper_tokenize(input, exact);
  simples = 0;
  if (!tokens || !config.tokenize || config.normalize_match || (config.matching_method != MM_FUZZY && config.matching_method != MM_NORMAL)) return tokens;
  char **words = g_strsplit(input, " ", -1);
  int k = 0;
  for (int i = 0; words[i]; i++) {
    const char *w = words[i];
    if (!*w) continue;
    const rofi_int_matcher *of = tokens[k++];
    if (!of) break;
    if (*w == config.matching_negate_char) w++;
    gsize n = strlen(w);
    gboolean plain = n > 0 && n <= sizeof simple->text;
    for (gsize j = 0; plain && j < n; j++) plain = w[j] > ' ' && w[j] < 127;
    if (!plain || simples == G_N_ELEMENTS(simple)) continue;
    simple[simples].of = of;
    simple[simples].loose = config.matching_method == MM_FUZZY;
    simple[simples].exact = exact;
    simple[simples].n = n;
    for (gsize j = 0; j < n; j++) simple[simples].text[j] = exact ? w[j] : lower_of[(guint8)w[j]];
    simples++;
  }
  g_strfreev(words);
  return tokens;
}

/** Whether it's all plain characters. Beyond ASCII some letters equal each other, and regular expressions stop at line ends. */
static gboolean plain(const guint8 *s, gsize n) {
  guint8 odd = 0;
  for (gsize i = 0; i < n; i++) odd |= (guint8)(s[i] - ' ') >= 128 - ' ';
  return !odd;
}

static gboolean has(int t, const guint8 *s, gsize size) {
  const guint8 *want = simple[t].text, *end = s + size;
  const gsize n = simple[t].n;
  const gboolean exact = simple[t].exact;
  if (n > size) return FALSE;
  if (simple[t].loose) {
    gsize k = 0;
    if (exact) { for (; s < end && k < n; s++) k += *s == want[k]; }
    else for (; s < end && k < n; s++) k += lower_of[*s] == want[k];
    return k == n;
  }
  const guint8 low = want[0], up = !exact && low >= 'a' && low <= 'z' ? low - 32 : low;
  for (end -= n - 1; s < end; s++) {
    if (*s != low && *s != up) continue;
    gsize k = 1;
    while (k < n && (exact ? s[k] : lower_of[s[k]]) == want[k]) k++;
    if (k == n) return TRUE;
  }
  return FALSE;
}

/** As helper_token_match. */
int vein_match(rofi_int_matcher *const *tokens, const char *text) {
  int match = TRUE, usable = -1;
  gsize size = 0;
  for (int j = 0; tokens && match && tokens[j]; j++) {
    int t = 0;
    while (t < simples && simple[t].of != tokens[j]) t++;
    if (t < simples && usable < 0) { size = text ? strlen(text) : 0; usable = text && plain((const guint8 *)text, size); }
    if (t < simples && usable) { match = has(t, (const guint8 *)text, size) ^ tokens[j]->invert; continue; }
    rofi_int_matcher *one[] = {tokens[j], NULL};
    match = helper_token_match(one, text);
  }
  return match;
}

/** As g_qsort_with_data for the list of what was found: numbers of lines, ordered by their distance, and otherwise left in order. */
void vein_order(gconstpointer list, gint n, G_GNUC_UNUSED gsize size, G_GNUC_UNUSED GCompareDataFunc by, gpointer distances) {
  unsigned int *at = (unsigned int *)list;
  const int *far = distances;
  if (n < 2) return;
  int least = INT_MAX, most = INT_MIN;
  for (gint i = 0; i < n; i++) { int d = far[at[i]]; least = MIN(least, d); most = MAX(most, d); }
  // Sixteen bits at a time, from the lowest; ties stay in order by themselves. A short list isn't worth clearing the counts for.
  const guint32 range = (guint32)most - (guint32)least;
  if (n < 2000) { g_qsort_with_data(list, n, size, by, distances); return; }
  guint64 *a = g_new(guint64, (gsize)n * 2), *b = a + n;
  for (gint i = 0; i < n; i++) a[i] = (guint64)((guint32)far[at[i]] - (guint32)least) << 32 | at[i];
  guint32 *count = g_new(guint32, 65536);
  for (int shift = 32; shift < 64 && (shift == 32 || range >> (shift - 32)); shift += 16) {
    memset(count, 0, 65536 * sizeof *count);
    for (gint i = 0; i < n; i++) count[a[i] >> shift & 65535]++;
    guint32 sum = 0;
    for (int k = 0; k < 65536; k++) { guint32 c = count[k]; count[k] = sum; sum += c; }
    for (gint i = 0; i < n; i++) b[count[a[i] >> shift & 65535]++] = a[i];
    guint64 *t = a; a = b; b = t;
  }
  for (gint i = 0; i < n; i++) at[i] = (guint32)a[i];
  g_free(count);
  g_free(MIN(a, b));
}
