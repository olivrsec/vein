/* Sums with known answers for modes/calc.c. Run by calc_test.sh. "" means there's no answer to show. */
#include <locale.h>
#include <stdio.h>
#include <string.h>
#include "calc.h"
static const struct { const char *text, *want; gboolean comma; } all[] = {
  {"2+3", "5"}, {" 2 + 3 * 4 ", "14"}, {"(2+3)*4", "20"}, {"2^10", "1024"}, {"2**3**2", "512"}, {"-2^2", "-4"}, {"2^-1", "0.5"}, {"10/4", "2.5"}, {"10/3", "3.33333333333"}, {"2/3", "0.666666666667"},
  {"0.1+0.2", "0.3"}, {".5*2", "1"}, {"1e3+1", "1001"}, {"2e", "5.43656365692"}, {"1,000,000/4", "250000"}, {"1,5+1", ""}, {"1,5+1", "2,5", TRUE}, {"1.5+1", "2,5", TRUE}, {"max(1,200)", "200"}, {"min(3, 1, 2)", "1"}, {"max(1,5;2)", "2", TRUE},
  {"17%5", "2"}, {"17 mod 5", "2"}, {"15% of 80", "12"}, {"200 + 10%", "220"}, {"200 - 10%", "180"}, {"10% + 5%", "0.15"}, {"50%", "0.5"}, {"200 * 10%", "20"}, {"5%", "0.05"},
  {"sqrt(16)", "4"}, {"sqrt 16 + 1", "5"}, {"sin(pi)", "0"}, {"cos 0", "1"}, {"2pi", "6.28318530718"}, {"2(3+4)", "14"}, {"ln e", "1"}, {"log 1000", "3"}, {"5!", "120"}, {"20!", "2432902008176640000"}, {"3x4", "12"}, {"3 x 4", "12"}, {"6÷2×3", "9"},
  {"0xff", "255"}, {"0xff + 0b11", "258"}, {"255 in hex", "255"}, {"1<<8", "256"}, {"6&3", "2"}, {"6|3", "7"}, {"999999999999", "999999999999"}, {"2^64", "18446744073709551616"}, {"1/3e10", "3.33333333333e-11"},
  {"5 km in miles", "3.10685596119"}, {"5km to m", "5000"}, {"100 f in c", "37.7777777778"}, {"0c in f", "32"}, {"-40 c in f", "-40"}, {"0 k in c", "-273.15"}, {"12 in in cm", "30.48"}, {"1 gib in mb", "1073.741824"}, {"90 km/h in m/s", "25"}, {"2+3 h in min", "300"}, {"5 min in s", "300"}, {"180 deg in rad", "3.14159265359"}, {"100 mbit in mb", "12.5"},
  {"2+", "2"}, {"2+3*", "5"}, {"(2+3", "5"}, {"((((1", "1"}, {"-", ""}, {"", ""}, {"  ", ""}, {"hello", ""}, {"5 km", ""}, {"5 km in kg", ""}, {"1/0", ""}, {"0/0", ""}, {"sqrt -1", ""}, {"2 3", ""}, {"2)", ""}, {"200!", ""}, {"1.2.3", ""}, {"0x", ""}, {"1<<99", ""}, {"5!!", "6.68950291345e+198"}, {"1,23", ""},
};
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
  return bad != 0;
}
