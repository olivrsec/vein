// Compares vein's searching (theme/search.c) with rofi's own (vendor/rofi/source/helper.c) on random texts, and times both. See search_test.sh.
#include <glib.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "helper.h"
#include "settings.h"
int rofi_scorer_fuzzy_evaluate(const char *, glong, const char *, glong, int);
int vein_score(const char *, glong, const char *, glong, int);
unsigned vein_distance(const char *, glong, const char *, glong, int);
rofi_int_matcher **vein_tokenize(const char *, int);
void vein_forget(rofi_int_matcher **);
int vein_match(rofi_int_matcher *const *, const char *);
void vein_order(gconstpointer, gint, gsize, GCompareDataFunc, gpointer);
static int by(gconstpointer a, gconstpointer b, gpointer d) { const int *far = d; return far[*(const unsigned *)a] - far[*(const unsigned *)b]; }
static const char *const bits[] = {"a", "b", "B", "A", "e", "s", "S", "k", "K", "1", "9", " ", " ", "-", ".", "/", "_", "*", "(", "\\", "é", "É", "ß", "ſ", "K", "İ", "日", "٣", "\t", "\n", "\v", "\xc2\xa0", "z", "Z"};
static char *some(GRand *r, int most, int from) { GString *s = g_string_new(NULL); for (int n = g_rand_int_range(r, 0, most); n > 0; n--) g_string_append(s, bits[g_rand_int_range(r, 0, from)]); return g_string_free(s, FALSE); }
int main(int argc, char **argv) {
  long rounds = argc > 1 ? atol(argv[1]) : 300000, bad = 0, quick = 0;
  GRand *r = g_rand_new_with_seed(argc > 2 ? atoi(argv[2]) : 1);
  config.tokenize = TRUE; config.matching_negate_char = '-';
  for (long i = 0; i < rounds; i++) {
    int from = g_rand_boolean(r) ? 20 : G_N_ELEMENTS(bits), exact = g_rand_boolean(r);
    config.matching_method = g_rand_int_range(r, 0, MM_NUM_MATCHERS);
    char *p = some(r, 7, from), *t = some(r, i % 50 ? 40 : 300, from);
    glong n = g_utf8_strlen(p, -1), m = g_utf8_strlen(t, -1);
    if (rofi_scorer_fuzzy_evaluate(p, n, t, m, exact) != vein_score(p, n, t, m, exact)) { if (bad++ < 9) printf("score differs: '%s' in '%s'\n", p, t); }
    if (levenshtein(p, n, t, m, exact) != vein_distance(p, n, t, m, exact)) { if (bad++ < 9) printf("distance differs: '%s' in '%s'\n", p, t); }
    rofi_int_matcher **k = vein_tokenize(p, exact);
    if (!!helper_token_match(k, t) != !!vein_match(k, t)) { if (bad++ < 9) printf("match %d differs: '%s' in '%s'\n", config.matching_method, p, t); }
    quick += !!vein_match(k, t);
    vein_forget(k); g_free(p); g_free(t);
  }
  for (int i = 0; i < 300; i++) {
    int n = g_rand_int_range(r, 0, 20000), wide = i % 3 == 0 ? 40 : i % 3 == 1 ? 3000 : 1 << 29, low = i % 2 ? -wide / 2 : 0;
    unsigned *a = g_new(unsigned, n + 1), *b = g_new(unsigned, n + 1); int *far = g_new(int, 2 * n + 1);
    for (int k = 0; k < 2 * n; k++) far[k] = g_rand_int_range(r, 0, wide) + low;
    for (int k = 0; k < n; k++) a[k] = b[k] = 2 * k + g_rand_int_range(r, 0, 2);
    g_qsort_with_data(a, n, sizeof *a, by, far); vein_order(b, n, sizeof *b, by, far);
    if (memcmp(a, b, n * sizeof *a)) { if (bad++ < 9) printf("order differs for %d\n", n); }
    g_free(a); g_free(b); g_free(far);
  }
  printf("%ld rounds, %ld matched, %ld differ\n", rounds, quick, bad);
  const char *line = "/usr/share/icons/Adwaita/symbolic/actions/view-list-bullet-symbolic.svg", *q = "svg list";
  glong n = strlen(q), m = strlen(line);
  for (int method = MM_NORMAL; method <= MM_FUZZY; method += MM_FUZZY - MM_NORMAL) {
    config.matching_method = method;
    rofi_int_matcher **k = vein_tokenize(q, 0);
    gint64 a = g_get_monotonic_time(); volatile int x = 0;
    for (int i = 0; i < 200000; i++) x += helper_token_match(k, line);
    gint64 b = g_get_monotonic_time();
    for (int i = 0; i < 200000; i++) x += vein_match(k, line);
    printf("%s match: rofi %.0f ns, vein %.0f ns\n", method ? "fuzzy" : "plain", (b - a) / 200., (g_get_monotonic_time() - b) / 200.);
    vein_forget(k);
  }
  volatile int x = 0; gint64 a = g_get_monotonic_time();
  for (int i = 0; i < 200000; i++) x += rofi_scorer_fuzzy_evaluate(q, n, line, m, 0);
  gint64 b = g_get_monotonic_time(); for (int i = 0; i < 200000; i++) x += vein_score(q, n, line, m, 0);
  gint64 c = g_get_monotonic_time(); for (int i = 0; i < 200000; i++) x += levenshtein(q, n, line, m, 0);
  gint64 d = g_get_monotonic_time(); for (int i = 0; i < 200000; i++) x += vein_distance(q, n, line, m, 0);
  gint64 e = g_get_monotonic_time();
  printf("fzf score: rofi %.0f ns, vein %.0f ns\ndistance: rofi %.0f ns, vein %.0f ns\n", (b - a) / 200., (c - b) / 200., (d - c) / 200., (e - d) / 200.);
  return bad != 0;
}
