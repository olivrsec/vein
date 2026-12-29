/* Sums with known answers for modes/calc.c. Run by calc_test.sh. "" means there's no answer to show. */
#include <locale.h>
#include <stdio.h>
#include <string.h>
#include "calc.h"
#include "extra.h"
static const struct { const char *text, *want; gboolean comma; } all[] = {
  {"2+3", "5"}, {" 2 + 3 * 4 ", "14"}, {"(2+3)*4", "20"}, {"2^10", "1024"}, {"2**3**2", "512"}, {"-2^2", "-4"}, {"2^-1", "0.5"}, {"10/4", "2.5"}, {"10/3", "3.33333333333"}, {"2/3", "0.666666666667"},
  {"0.1+0.2", "0.3"}, {".5*2", "1"}, {"1e3+1", "1001"}, {"2e", "5.43656365692"}, {"1,000,000/4", "250000"}, {"1,5+1", ""}, {"1,5+1", "2,5", TRUE}, {"1.5+1", "2,5", TRUE}, {"max(1,200)", "200"}, {"min(3, 1, 2)", "1"}, {"max(1,5;2)", "2", TRUE},
  {"17%5", "2"}, {"17 mod 5", "2"}, {"15% of 80", "12"}, {"200 + 10%", "220"}, {"200 - 10%", "180"}, {"10% + 5%", "0.15"}, {"50%", "0.5"}, {"200 * 10%", "20"}, {"5%", "0.05"},
  {"sqrt(16)", "4"}, {"sqrt 16 + 1", "5"}, {"sin(pi)", "0"}, {"cos 0", "1"}, {"2pi", "6.28318530718"}, {"2(3+4)", "14"}, {"ln e", "1"}, {"log 1000", "3"}, {"5!", "120"}, {"20!", "2432902008176640000"}, {"3x4", "12"}, {"3 x 4", "12"}, {"6÷2×3", "9"},
  {"0xff", "255"}, {"0xff + 0b11", "258"}, {"255 in hex", "255"}, {"1<<8", "256"}, {"6&3", "2"}, {"6|3", "7"}, {"999999999999", "999999999999"}, {"2^64", "18446744073709551616"}, {"1/3e10", "3.33333333333e-11"},
  {"5 km in miles", "3.10685596119"}, {"5km to m", "5000"}, {"100 f in c", "37.7777777778"}, {"0c in f", "32"}, {"-40 c in f", "-40"}, {"0 k in c", "-273.15"}, {"12 in in cm", "30.48"}, {"1 gib in mb", "1073.741824"}, {"90 km/h in m/s", "25"}, {"2+3 h in min", "300"}, {"5 min in s", "300"}, {"180 deg in rad", "3.14159265359"}, {"100 mbit in mb", "12.5"},
  {"2+", "2"}, {"2+3*", "5"}, {"(2+3", "5"}, {"((((1", "1"}, {"-", ""}, {"", ""}, {"  ", ""}, {"hello", ""}, {"5 km", ""}, {"5 km in kg", ""}, {"1/0", ""}, {"0/0", ""}, {"sqrt -1", ""}, {"2 3", ""}, {"2)", ""}, {"200!", ""}, {"1.2.3", ""}, {"0x", ""}, {"1<<99", ""}, {"5!!", "6.68950291345e+198"}, {"1,23", ""},
};
/* Dates, asked on Tuesday 29 December 2026 at 18:30 in UTC. `want` is what the first row shows, then " | " and what it copies. */
static char *rows;
void vein_row(char *shown, char *worth, char *icon) { if (!rows) rows = g_strdup_printf("%s | %s", shown, worth); g_free(shown); g_free(worth); g_free(icon); }
static const char *const dates[][2] = {
  {"today", "Tuesday 29 December 2026, today | 2026-12-29"}, {"tomorrow", "Wednesday 30 December 2026, tomorrow | 2026-12-30"},
  {"today + 90 days", "Monday 29 March 2027, in 90 days | 2027-03-29"}, {"today+90days", "Monday 29 March 2027, in 90 days | 2027-03-29"}, {"today-1 week", "Tuesday 22 December 2026, 7 days ago | 2026-12-22"},
  {"today + 1 month + 1 day", "Saturday 30 January 2027, in 32 days | 2027-01-30"}, {"today +", "Tuesday 29 December 2026, today | 2026-12-29"},
  {"2027-01-31 + 1 month", "Sunday 28 February 2027, in 61 days | 2027-02-28"}, {"2027-13-01", ""}, {"2027-3-1", ""},
  {"3 weeks ago", "Tuesday 8 December 2026, 21 days ago | 2026-12-08"}, {"in 3 days", "Friday 1 January 2027, in 3 days | 2027-01-01"},
  {"2 days from now", "Thursday 31 December 2026, in 2 days | 2026-12-31"}, {"now + 45 minutes", "19:15, Tuesday 29 December | 19:15"}, {"in 6 hours", "00:30, Wednesday 30 December | 00:30"},
  {"25 dec", "Saturday 25 December 2027, in 361 days | 2027-12-25"}, {"Dec 31", "Thursday 31 December 2026, in 2 days | 2026-12-31"}, {"29 december", "Tuesday 29 December 2026, today | 2026-12-29"},
  {"29 feb", "Tuesday 29 February 2028, in 427 days | 2028-02-29"}, {"march 5, 2030", "Tuesday 5 March 2030, in 1162 days | 2030-03-05"}, {"31 feb", ""},
  {"friday", "Friday 1 January 2027, in 3 days | 2027-01-01"}, {"tue", "Tuesday 5 January 2027, in 7 days | 2027-01-05"},
  {"days until 25 dec", "361 days | 361"}, {"days until tomorrow", "1 day | 1"}, {"days since 25 dec", "4 days | 4"}, {"days since friday", "4 days | 4"}, {"days since 2026-01-01", "362 days | 362"},
  {"days until", ""}, {"time", "18:30, Tuesday 29 December | 18:30"}, {"time in tokyo", "03:30, Wednesday in Tokyo | 03:30"}, {"time in japan", "03:30, Wednesday in Tokyo | 03:30"},
  {"time new york", "13:30, Tuesday in New York | 13:30"}, {"time in uk", "18:30, Tuesday in London | 18:30"}, {"time in utc", "18:30, Tuesday in UTC | 18:30"}, {"time in nowhere", ""},
  {"15% of 80", ""}, {"5 km in miles", ""}, {"3 - 2", ""}, {"", ""}, {"-", ""}, {"march", ""}, {"today + 999999 years", ""},
};
static int try_dates(void) {
  GTimeZone *utc = g_time_zone_new_utc();
  GDateTime *now = g_date_time_new(utc, 2026, 12, 29, 18, 30, 0);
  int bad = 0;
  for (gsize i = 0; i < G_N_ELEMENTS(dates); i++) {
    gboolean yes = vein_when(dates[i][0], now);
    if (strcmp(rows ? rows : "", dates[i][1]) || yes != !!rows) { printf("FAIL %s: %s instead of %s\n", dates[i][0], rows ? rows : "nothing", dates[i][1]); bad++; }
    g_clear_pointer(&rows, g_free);
  }
  static const char *const some[] = {"today", "now", "days", "until", "since", "time", "in", "ago", "from", "+", "-", "3", "999999", "0", "dec", "29", "2027-01-01", "9999-12-31", "week", "years", "hours", "fri", "x", "\xc3"};
  for (int i = 0; i < 300000; i++) {
    GString *t = g_string_new(NULL);
    for (int k = rand() % 7; k >= 0; k--) { g_string_append(t, some[rand() % G_N_ELEMENTS(some)]); if (rand() % 9) g_string_append_c(t, ' '); }
    if (!strstr(t->str, "time")) vein_when(t->str, now);
    g_clear_pointer(&rows, g_free);
    g_string_free(t, TRUE);
  }
  g_date_time_unref(now);
  g_time_zone_unref(utc);
  printf("%d of %d dates wrong\n", bad, (int)G_N_ELEMENTS(dates));
  return bad;
}

int main(int argc, char **argv) {
  struct calc c;
  if (argc > 1) { if (!calc(argv[1], FALSE, &c)) return 1; puts(calc_text(c.v, FALSE)); return 0; }
  int bad = 0;
  for (int turn = 0; turn < 2; turn++) {
    // The user's own decimal sign must not get in the way.
    if (turn && !setlocale(LC_ALL, "de_DE.UTF-8") && !setlocale(LC_ALL, "pt_BR.UTF-8")) { puts("(no locale with a decimal comma here)"); break; }
    for (gsize i = 0; i < G_N_ELEMENTS(all); i++) {
      char *got = calc(all[i].text, all[i].comma, &c) ? calc_text(c.v, all[i].comma) : g_strdup("");
      if (strcmp(got, all[i].want)) { printf("FAIL %s: %s instead of %s\n", all[i].text, got, all[i].want); bad++; }
      g_free(got);
    }
  }
  // Rubbish mustn't hurt it, however deep.
  static const char some[] = "0123456789+-*/^%().,! exsinpitohmkgcf&|<>~=\xc3\xb7";
  char t[600];
  srand(1);
  for (int i = 0; i < 300000; i++) { int n = rand() % (i % 100 ? 24 : 599); for (int k = 0; k < n; k++) t[k] = i % 100 == 0 ? "(-+"[rand() % 3] : some[rand() % (sizeof some - 1)]; t[n] = 0; if (calc(t, i & 1, &c)) g_free(calc_text(c.v, i & 1)); }
  printf("%d of %d wrong\n", bad, (int)G_N_ELEMENTS(all));
  setlocale(LC_ALL, "C");
  bad += try_dates();
  return bad != 0;
}
