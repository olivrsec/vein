/* What's behind "=": works out what was typed. Plain sums, functions, percentages, whole numbers in other bases, and units.
   tools/calc_test.c has examples of everything. */
#include <glib.h>
#include <locale.h>
#include <math.h>
#include <string.h>
#include "calc.h"

typedef long double num;
/* `percent`: "10%" is worth 0.1, except in "200 + 10%". */
typedef struct { num v; gboolean percent; } value;
typedef struct { const char *at; int depth, arguments; gboolean wrong, bits, comma; } sum;

static const struct { const char *names, *kind; num size; } units[] = {
  {"m meter meters metre metres", "length", 1}, {"km kilometer kilometers kilometre kilometres", "length", 1000}, {"cm centimeter centimeters", "length", 0.01L}, {"mm millimeter millimeters", "length", 0.001L}, {"um µm", "length", 1e-6L}, {"nm", "length", 1e-9L},
  {"mi mile miles", "length", 1609.344L}, {"yd yard yards", "length", 0.9144L}, {"ft foot feet", "length", 0.3048L}, {"in inch inches", "length", 0.0254L}, {"nmi", "length", 1852},
  {"g gram grams", "mass", 1}, {"kg kilo kilos kilogram kilograms", "mass", 1000}, {"mg", "mass", 0.001L}, {"t ton tons tonne tonnes", "mass", 1e6L}, {"lb lbs pound pounds", "mass", 453.59237L}, {"oz ounce ounces", "mass", 28.349523125L}, {"st stone", "mass", 6350.29318L},
  {"s sec second seconds", "time", 1}, {"ms", "time", 0.001L}, {"min minute minutes", "time", 60}, {"h hr hour hours", "time", 3600}, {"d day days", "time", 86400}, {"wk week weeks", "time", 604800}, {"yr year years", "time", 31557600},
  {"b byte bytes", "data", 1}, {"kb", "data", 1e3L}, {"mb", "data", 1e6L}, {"gb", "data", 1e9L}, {"tb", "data", 1e12L}, {"pb", "data", 1e15L}, {"kib", "data", 1024}, {"mib", "data", 1048576}, {"gib", "data", 1073741824}, {"tib", "data", 1099511627776}, {"pib", "data", 1125899906842624},
  {"bit bits", "data", 0.125L}, {"kbit", "data", 125}, {"mbit", "data", 125e3L}, {"gbit", "data", 125e6L},
  {"l liter liters litre litres", "volume", 1}, {"ml", "volume", 0.001L}, {"m3 m³", "volume", 1000}, {"gal gallon gallons", "volume", 3.785411784L}, {"qt", "volume", 0.946352946L}, {"pt pint pints", "volume", 0.473176473L}, {"cup cups", "volume", 0.2365882365L}, {"floz", "volume", 0.0295735295625L}, {"tbsp", "volume", 0.01478676478125L}, {"tsp", "volume", 0.00492892159375L},
  {"m2 m²", "area", 1}, {"km2 km²", "area", 1e6L}, {"cm2 cm²", "area", 1e-4L}, {"ha hectare hectares", "area", 1e4L}, {"acre acres", "area", 4046.8564224L}, {"ft2 ft² sqft", "area", 0.09290304L},
  {"m/s mps", "speed", 1}, {"km/h kmh kph", "speed", 1 / 3.6L}, {"mph mi/h", "speed", 0.44704L}, {"kn knot knots", "speed", 1852 / 3600.0L},
  {"j joule joules", "energy", 1}, {"kj", "energy", 1000}, {"cal", "energy", 4.184L}, {"kcal", "energy", 4184}, {"wh", "energy", 3600}, {"kwh", "energy", 3.6e6L},
  {"w watt watts", "power", 1}, {"kw", "power", 1000}, {"hp", "power", 745.69987158227022L},
  {"pa", "pressure", 1}, {"kpa", "pressure", 1000}, {"bar", "pressure", 1e5L}, {"psi", "pressure", 6894.757293168361L}, {"atm", "pressure", 101325},
  {"deg degree degrees °", "angle", G_PI / 180}, {"rad radian radians", "angle", 1},
  {"c °c celsius", "warmth", 0}, {"f °f fahrenheit", "warmth", 0}, {"k kelvin", "warmth", 0},
};

static void blanks(sum *s) { while (g_ascii_isspace(*s->at)) s->at++; }
/** Takes the sign `t` if it's next. */
static gboolean sign(sum *s, const char *t) {
  blanks(s);
  gsize n = strlen(t);
  if (strncmp(s->at, t, n)) return FALSE;
  s->at += n;
  return TRUE;
}
/** The length of the word that's next. */
static gsize letters(const char *t) {
  gsize n = 0;
  if (!g_ascii_isalpha(*t) && (guint8)*t < 128) return 0;
  while (g_ascii_isalnum(t[n]) || (guint8)t[n] >= 128) n++;
  return n;
}
static gboolean word(sum *s, const char *w) {
  blanks(s);
  gsize n = letters(s->at);
  if (n != strlen(w) || g_ascii_strncasecmp(s->at, w, n)) return FALSE;
  s->at += n;
  return TRUE;
}

static num number(sum *s) {
  const char *t = s->at;
  if (*t == '0' && (t[1] == 'x' || t[1] == 'X' || t[1] == 'b' || t[1] == 'B')) {
    char *end;
    int base = t[1] == 'x' || t[1] == 'X' ? 16 : 2;
    if (g_ascii_isxdigit(t[2]) && g_ascii_xdigit_value(t[2]) < base) {
      guint64 v = g_ascii_strtoull(t + 2, &end, base);
      s->at = end;
      s->bits = TRUE;
      return v;
    }
  }
  char d[64];
  gsize n = 0;
  gboolean point = FALSE;
  for (;; t++) {
    if (n >= sizeof d - 8) { s->wrong = TRUE; return 0; }
    if (g_ascii_isdigit(*t)) d[n++] = *t;
    else if (!point && (*t == '.' || (*t == ',' && s->comma)) && (g_ascii_isdigit(t[1]) || *t == '.')) { d[n++] = '.'; point = TRUE; }
    // 1,000,000, but not in max(1,200).
    else if (*t == ',' && !s->comma && !point && !s->arguments && g_ascii_isdigit(t[1]) && g_ascii_isdigit(t[2]) && g_ascii_isdigit(t[3]) && !g_ascii_isdigit(t[4])) continue;
    else break;
  }
  if ((*t == 'e' || *t == 'E') && n && (g_ascii_isdigit(t[1]) || ((t[1] == '-' || t[1] == '+') && g_ascii_isdigit(t[2])))) {
    d[n++] = 'e';
    t++;
    do d[n++] = *t++; while (g_ascii_isdigit(*t) && n < sizeof d - 1);
  }
  d[n] = 0;
  s->at = t;
  // strtold would want the user's own decimal sign.
  static locale_t c;
  if (!c) c = newlocale(LC_ALL_MASK, "C", (locale_t)0);
  char *end;
  num v = strtold_l(d, &end, c);
  if (end == d || *end) s->wrong = TRUE;
  return v;
}

static gboolean whole(num a) { return a == floorl(a) && fabsl(a) < 9.2e18L; }
static value lowest(sum *s);
static value unary(sum *s);
static num worth(value v) { return v.percent ? v.v / 100 : v.v; }
static value plain(num v) { return (value){v, FALSE}; }

static num named(sum *s) {
  static const struct { const char *name; num (*f)(num); } one[] = {{"sqrt", sqrtl}, {"cbrt", cbrtl}, {"sin", sinl}, {"cos", cosl}, {"tan", tanl}, {"asin", asinl}, {"acos", acosl}, {"atan", atanl},
    {"ln", logl}, {"log", log10l}, {"log2", log2l}, {"exp", expl}, {"abs", fabsl}, {"round", roundl}, {"floor", floorl}, {"ceil", ceill}};
  if (word(s, "pi") || word(s, "π")) return 3.14159265358979323846264338327950288L;
  if (word(s, "e")) return 2.71828182845904523536028747135266250L;
  for (gsize i = 0; i < G_N_ELEMENTS(one); i++) if (word(s, one[i].name)) return one[i].f(worth(unary(s)));
  int which = word(s, "min") ? 1 : word(s, "max") ? 2 : 0;
  if (!which || !sign(s, "(")) { s->wrong = TRUE; return 0; }
  s->arguments++;
  num v = worth(lowest(s));
  while (!s->wrong && (sign(s, ",") || sign(s, ";"))) { num w = worth(lowest(s)); v = which == 1 ? fminl(v, w) : fmaxl(v, w); }
  s->arguments--;
  if (!sign(s, ")")) { blanks(s); if (*s->at) s->wrong = TRUE; }
  return v;
}
static gboolean is_named(const char *t) {
  static const char *const all[] = {"pi", "π", "e", "sqrt", "cbrt", "sin", "cos", "tan", "asin", "acos", "atan", "ln", "log", "log2", "exp", "abs", "round", "floor", "ceil", "min", "max"};
  gsize n = letters(t);
  for (gsize i = 0; i < G_N_ELEMENTS(all); i++) if (n == strlen(all[i]) && !g_ascii_strncasecmp(t, all[i], n)) {
    // "min" is minutes as well.
    if (strcmp(all[i], "min")) return TRUE;
    while (g_ascii_isspace(t[n])) n++;
    return t[n] == '(';
  }
  return FALSE;
}
/** Whether something with a value of its own comes next. */
static gboolean starts(sum *s) { blanks(s); return g_ascii_isdigit(*s->at) || *s->at == '.' || *s->at == '(' || is_named(s->at); }

static value single(sum *s) {
  value v = {0, FALSE};
  if (sign(s, "(")) {
    int outer = s->arguments;
    s->arguments = 0;
    v = plain(worth(lowest(s)));
    s->arguments = outer;
    // The last ones may be left out.
    if (!sign(s, ")") && *s->at) s->wrong = TRUE;
  } else if (blanks(s), g_ascii_isdigit(*s->at) || *s->at == '.') v.v = number(s);
  else v.v = named(s);
  for (;;) {
    blanks(s);
    if (*s->at == '!') {
      s->at++;
      if (v.v < 0 || v.v > 170 || v.v != floorl(v.v)) { s->wrong = TRUE; return v; }
      v.v = roundl(tgammal(v.v + 1));
    } else if (*s->at == '%') {
      const char *from = s->at++;
      // Between two numbers it's what's left after dividing.
      if (starts(s)) { s->at = from; return v; }
      v.percent = TRUE;
      return v;
    } else return v;
  }
}
static value power(sum *s) {
  value v = single(s);
  if (!s->wrong && (sign(s, "**") || sign(s, "^"))) return plain(powl(worth(v), worth(unary(s))));
  return v;
}
static value unary(sum *s) {
  value v = {0, FALSE};
  if (s->wrong || ++s->depth > 200) { s->wrong = TRUE; return v; }
  if (sign(s, "-") || sign(s, "−")) { v = unary(s); v.v = -v.v; } else if (sign(s, "+")) v = unary(s);
  else if (sign(s, "~")) { num w = worth(unary(s)); if (!whole(w)) s->wrong = TRUE; else v = plain(~(gint64)w); s->bits = TRUE; } else v = power(s);
  s->depth--;
  return v;
}
/** The x in 3x4. */
static gboolean times(sum *s) { blanks(s); if (g_ascii_tolower(*s->at) != 'x' || g_ascii_isalpha(s->at[1])) return FALSE; s->at++; return TRUE; }
static value product(sum *s) {
  value v = unary(s);
  while (!s->wrong) {
    blanks(s);
    if (!strncmp(s->at, "**", 2)) break;
    if (sign(s, "*") || sign(s, "×") || sign(s, "·") || word(s, "of") || times(s)) v = plain(worth(v) * worth(unary(s)));
    else if (sign(s, "/") || sign(s, "÷")) v = plain(worth(v) / worth(unary(s)));
    else if (sign(s, "%") || word(s, "mod")) v = plain(fmodl(worth(v), worth(unary(s))));
    else if (*s->at == '(' || is_named(s->at)) v = plain(worth(v) * worth(power(s)));
    else break;
  }
  return v;
}
static value total(sum *s) {
  value v = product(s);
  while (!s->wrong) {
    int way = sign(s, "+") ? 1 : sign(s, "-") || sign(s, "−") ? -1 : 0;
    if (!way) break;
    value w = product(s);
    // 200 + 10% is 220, and 10% + 5% is 15%.
    if (v.percent && w.percent) v.v += way * w.v;
    else v = plain(w.percent ? v.v * (1 + way * w.v / 100) : worth(v) + way * w.v);
  }
  return v;
}
static value lowest(sum *s) {
  value v = total(s);
  while (!s->wrong) {
    int what = sign(s, "<<") ? 1 : sign(s, ">>") ? 2 : sign(s, "&") ? 3 : sign(s, "|") ? 4 : 0;
    if (!what) break;
    num a = worth(v), b = worth(total(s));
    if (!whole(a) || !whole(b) || (what < 3 && (b < 0 || b > 62))) { s->wrong = TRUE; break; }
    gint64 x = a, y = b;
    v = plain(what == 1 ? a * powl(2, b) : what == 2 ? x >> y : what == 3 ? x & y : x | y);
    s->bits = TRUE;
  }
  return v;
}

/** The unit that's next, or -1. */
static int unit(sum *s) {
  blanks(s);
  gsize n = letters(s->at);
  // km/h and m/s.
  if (n && s->at[n] == '/' && g_ascii_isalpha(s->at[n + 1])) n += 1 + letters(s->at + n + 1);
  if (!n) return -1;
  for (gsize i = 0; i < G_N_ELEMENTS(units); i++) for (const char *w = units[i].names; *w; w += strcspn(w, " "), w += *w == ' ')
    if (strcspn(w, " ") == n && !g_ascii_strncasecmp(w, s->at, n)) { s->at += n; return i; }
  return -1;
}
static num convert(num v, int from, int to) {
  if (strcmp(units[from].kind, "warmth")) return v * units[from].size / units[to].size;
  char a = *units[from].names, b = *units[to].names;
  num k = a == 'c' ? v + 273.15L : a == 'f' ? (v + 459.67L) * 5 / 9 : v;
  return b == 'c' ? k - 273.15L : b == 'f' ? k * 9 / 5 - 459.67L : k;
}

char *calc_text(long double v, gboolean comma) {
  if (fabsl(v) < 1e-15L) v = 0;
  char t[80];
  if (v == floorl(v) && fabsl(v) < 1.85e19L) return g_strdup_printf("%.0Lf", v);
  if (fabsl(v) >= 1e15L || fabsl(v) < 1e-6L) g_snprintf(t, sizeof t, "%.12Lg", v);
  else {
    // Twelve digits that count. What long division leaves behind isn't worth showing.
    g_snprintf(t, sizeof t, "%.*Lf", CLAMP(11 - (int)floorl(log10l(fabsl(v))), 0, 18), v);
    char *end = t + strlen(t);
    if (strpbrk(t, ".,")) { while (end[-1] == '0') *--end = 0; if (end[-1] == '.' || end[-1] == ',') end[-1] = 0; }
  }
  for (char *c = t; *c; c++) if (*c == '.' || *c == ',') *c = comma ? ',' : '.';
  return g_strdup(t);
}

static gboolean turned(sum *s) { return word(s, "in") || word(s, "to") || word(s, "as") || sign(s, "->"); }

static gboolean work_out(const char *text, gboolean comma, struct calc *out) {
  sum s = {.at = text, .comma = comma};
  value v = lowest(&s);
  *out = (struct calc){.v = worth(v), .unit = ""};
  if (s.wrong) return FALSE;
  blanks(&s);
  if (*s.at) {
    const char *from = s.at;
    int a = unit(&s), b;
    if (a >= 0 && turned(&s)) {
      if ((b = unit(&s)) < 0 || strcmp(units[a].kind, units[b].kind)) return FALSE;
      out->v = convert(out->v, a, b);
      out->unit = units[b].names;
    } else {
      // In "255 in hex", the "in" isn't inches.
      s.at = from;
      if (!turned(&s) || !(word(&s, "hex") || word(&s, "hexadecimal") || word(&s, "bin") || word(&s, "binary"))) return FALSE;
      s.bits = TRUE;
    }
    blanks(&s);
    if (*s.at) return FALSE;
  }
  out->bits = s.bits && whole(out->v) && out->v >= 0;
  return isfinite(out->v);
}

gboolean calc(const char *text, gboolean comma, struct calc *out) {
  if (!text[strspn(text, " ")]) return FALSE;
  if (work_out(text, comma, out)) return TRUE;
  // Halfway through "2+3*", 5 is still good to see.
  char *t = g_strdup(text);
  gsize n = strlen(t);
  while (n && strchr("+-*/^%(.,&|<> ", t[n - 1])) n--;
  gboolean ok = n && t[n] && (t[n] = 0, work_out(t, comma, out));
  g_free(t);
  return ok;
}
