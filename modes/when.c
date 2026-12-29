/* Dates and times for the calculator: "today + 90 days", "3 weeks ago", "days until 25 dec", "25 dec", "friday", "2027-03-01", "time in tokyo". */
#include <glib.h>
#include <stdio.h>
#include <string.h>
#include "extra.h"

static const char *const months[] = {"january", "february", "march", "april", "may", "june", "july", "august", "september", "october", "november", "december"};
static const char *const days[] = {"monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday"};

/** Which of `n` names `w` is, whole or at least three letters of its start. */
static int one_of(const char *const *names, int n, const char *w) {
  gsize k = strlen(w);
  for (int i = 0; k > 2 && i < n; i++) if (g_str_has_prefix(names[i], w)) return i;
  return -1;
}
/** A whole number of at most `most` digits, or -1. */
static int number(const char *w, gsize most) {
  gsize n = strlen(w);
  return n && n <= most && strspn(w, "0123456789") == n ? (int)g_ascii_strtoll(w, NULL, 10) : -1;
}
static GDateTime *date(GDateTime *now, int y, int m, int d) { return y > 0 && m > 0 && d > 0 ? g_date_time_new(g_date_time_get_timezone(now), y, m, d, 0, 0, 0) : NULL; }
static GDateTime *midnight(GDateTime *t) { return date(t, g_date_time_get_year(t), g_date_time_get_month(t), g_date_time_get_day_of_month(t)); }

/** The date at the start of `w`; moves `w` past it. Without a year it's the next one there is. */
static GDateTime *read_date(char ***w, GDateTime *now) {
  char **at = *w;
  if (!*at) return NULL;
  GDateTime *today = midnight(now), *t = NULL;
  int used = 1, k, y, m, d;
  char rest;
  if (!strcmp(*at, "today") || !strcmp(*at, "now")) t = g_date_time_ref(today);
  else if (!strcmp(*at, "tomorrow")) t = g_date_time_add_days(today, 1);
  else if (!strcmp(*at, "yesterday")) t = g_date_time_add_days(today, -1);
  else if ((k = one_of(days, 7, *at)) >= 0) t = g_date_time_add_days(today, (k + 1 - g_date_time_get_day_of_week(today) + 6) % 7 + 1);
  else if (strlen(*at) == 10 && sscanf(*at, "%4d-%2d-%2d%c", &y, &m, &d, &rest) == 3) t = date(now, y, m, d);
  else if (at[1]) {
    m = one_of(months, 12, at[0]);
    const char *day = at[1];
    if (m < 0) { m = one_of(months, 12, at[1]); day = at[0]; }
    if (m >= 0 && (d = number(day, 2)) > 0) {
      used = 2;
      if (at[2] && (y = number(at[2], 4)) > 999) { used = 3; t = date(now, y, m + 1, d); }
      // For 29 February it can take some years.
      else for (y = g_date_time_get_year(now); y < g_date_time_get_year(now) + 9 && !t; y++) {
        t = date(now, y, m + 1, d);
        if (t && g_date_time_compare(t, today) < 0) { g_date_time_unref(t); t = NULL; }
      }
    }
  }
  g_date_time_unref(today);
  if (t) *w = at + used;
  return t;
}
/** "3 weeks" and the like, added to `t`. */
static GDateTime *shift(GDateTime *t, const char *count, const char *unit, int way, gboolean *clock) {
  int n = number(count, 6);
  if (n < 0 || !unit) return NULL;
  n *= way;
  char *u = g_strdup(unit);
  gsize k = strlen(u);
  if (k > 3 && u[k - 1] == 's') u[k - 1] = 0;
  GDateTime *r = !strcmp(u, "day") ? g_date_time_add_days(t, n) : !strcmp(u, "week") ? g_date_time_add_weeks(t, n) : !strcmp(u, "month") ? g_date_time_add_months(t, n) : !strcmp(u, "year") ? g_date_time_add_years(t, n) : NULL;
  if (!r && (!strcmp(u, "hour") || !strcmp(u, "minute"))) { r = *u == 'h' ? g_date_time_add_hours(t, n) : g_date_time_add_minutes(t, n); *clock = TRUE; }
  g_free(u);
  return r;
}
/** Whole days between two dates, also when the clocks change in between. */
static int between(GDateTime *a, GDateTime *b) {
  GDate x, y;
  g_date_clear(&x, 1);
  g_date_clear(&y, 1);
  g_date_set_dmy(&x, g_date_time_get_day_of_month(a), g_date_time_get_month(a), g_date_time_get_year(a));
  g_date_set_dmy(&y, g_date_time_get_day_of_month(b), g_date_time_get_month(b), g_date_time_get_year(b));
  return g_date_days_between(&x, &y);
}
static void show_day(GDateTime *t, GDateTime *now, gboolean clock) {
  int n = between(now, t);
  char *long_one = g_date_time_format(t, clock ? "%H:%M, %A %-d %B" : "%A %-d %B %Y");
  char *away = n == 0 ? g_strdup("today") : n == 1 ? g_strdup("tomorrow") : n == -1 ? g_strdup("yesterday") : n > 0 ? g_strdup_printf("in %d days", n) : g_strdup_printf("%d days ago", -n);
  vein_row(clock ? g_strdup(long_one) : g_strdup_printf("%s, %s", long_one, away), g_date_time_format(t, clock ? "%H:%M" : "%Y-%m-%d"), g_strdup("x-office-calendar"));
  g_free(away);
  g_free(long_one);
}

/** Small letters, with spaces for what's between words in the names of places. */
static char *simple(const char *t) { char *s = g_ascii_strdown(t, -1); g_strdelimit(s, "_-", ' '); return s; }
static gboolean show_place(const char *zone, GDateTime *now) {
  GTimeZone *z = g_time_zone_new_identifier(zone);
  if (!z) return FALSE;
  GDateTime *t = g_date_time_to_timezone(now, z);
  const char *slash = strrchr(zone, '/');
  char *name = g_strdelimit(g_strdup(slash ? slash + 1 : zone), "_", ' '), *long_one = g_date_time_format(t, "%H:%M, %A");
  vein_row(g_strdup_printf("%s in %s", long_one, name), g_date_time_format(t, "%H:%M"), g_strdup("preferences-system-time"));
  g_free(long_one);
  g_free(name);
  g_date_time_unref(t);
  g_time_zone_unref(z);
  return TRUE;
}
/** Cities and countries from the time zone files that every system has. */
static gboolean places(const char *asked, GDateTime *now) {
  char *zones = NULL, *lands = NULL, code[3] = "";
  if (strlen(asked) < 2 || !g_file_get_contents("/usr/share/zoneinfo/zone.tab", &zones, NULL, NULL)) return FALSE;
  static const char *const other[][2] = {{"uk", "GB"}, {"england", "GB"}, {"usa", "US"}, {"utc", ""}};
  if (!strcmp(asked, "utc") || !strcmp(asked, "gmt")) { g_free(zones); return show_place("UTC", now); }
  for (gsize i = 0; i < G_N_ELEMENTS(other); i++) if (!strcmp(asked, other[i][0])) g_strlcpy(code, other[i][1], 3);
  if (!*code && g_file_get_contents("/usr/share/zoneinfo/iso3166.tab", &lands, NULL, NULL)) {
    char **lines = g_strsplit(lands, "\n", -1);
    for (char **l = lines; *l; l++) if (**l != '#' && strlen(*l) > 3) { char *name = simple(*l + 3); if (!strcmp(name, asked)) memcpy(code, *l, 2); g_free(name); }
    g_strfreev(lines);
  }
  int shown = 0;
  char **lines = g_strsplit(zones, "\n", -1);
  // First whole names, and only if there are none the starts of names.
  for (int whole = 1; whole >= 0 && !shown; whole--) for (char **l = lines; *l && shown < 40; l++) {
    char **f = g_strsplit(*l, "\t", 4);
    if (**l != '#' && g_strv_length(f) > 2) {
      char *city = simple(strrchr(f[2], '/') ? strrchr(f[2], '/') + 1 : f[2]);
      if ((whole && *code && !strcmp(f[0], code)) || (whole ? !strcmp(city, asked) : g_str_has_prefix(city, asked))) shown += show_place(f[2], now);
      g_free(city);
    }
    g_strfreev(f);
  }
  g_strfreev(lines);
  g_free(lands);
  g_free(zones);
  return shown > 0;
}

gboolean vein_when(const char *text, GDateTime *now) {
  // Room around the signs, but not in 2027-03-01, and in "90days".
  GString *apart = g_string_new(NULL);
  for (const char *c = text; *c; c++) {
    if (c != text && g_ascii_isdigit(c[-1]) && g_ascii_isalpha(*c)) g_string_append_c(apart, ' ');
    if (*c == '+' || (*c == '-' && !(c != text && g_ascii_isdigit(c[-1]) && g_ascii_isdigit(c[1])))) g_string_append_printf(apart, " %c ", *c);
    else g_string_append_c(apart, *c == ',' || *c == '?' ? ' ' : g_ascii_tolower(*c));
  }
  char **all = g_strsplit_set(apart->str, " \t", -1), **words = g_new0(char *, g_strv_length(all) + 1), **w = words;
  for (char **a = all; *a; a++) if (**a) *w++ = *a;
  w = words;
  int n = g_strv_length(words);
  gboolean done = FALSE, clock = FALSE;
  GDateTime *t = NULL, *r = NULL;
  if (n > 1 && !strcmp(w[0], "time")) {
    char *place = g_strjoinv(" ", w + (n > 2 && !strcmp(w[1], "in") ? 2 : 1));
    done = places(place, now);
    g_free(place);
  } else if (n == 1 && (!strcmp(w[0], "now") || !strcmp(w[0], "time"))) { show_day(now, now, TRUE); done = TRUE; }
  else if (n > 2 && !strcmp(w[0], "days") && (!strcmp(w[1], "until") || !strcmp(w[1], "till") || !strcmp(w[1], "to") || !strcmp(w[1], "since"))) {
    gboolean since = !strcmp(w[1], "since");
    w += 2;
    gboolean year = n == 5 || (n == 3 && g_ascii_isdigit(**w));
    t = read_date(&w, now);
    // Since 25 December is since the last one, not the next.
    if (t && since && between(now, t) > 0 && !year) { r = n == 3 ? g_date_time_add_days(t, -7) : g_date_time_add_years(t, -1); g_date_time_unref(t); t = r; r = NULL; }
    if (t && !*w) {
      int days = between(now, t) * (since ? -1 : 1);
      vein_row(g_strdup_printf("%d day%s", days, days == 1 ? "" : "s"), g_strdup_printf("%d", days), g_strdup("x-office-calendar"));
      show_day(t, now, FALSE);
      done = TRUE;
    }
  } else if ((n == 3 && !strcmp(w[0], "in") && (r = shift(now, w[1], w[2], 1, &clock))) || (n == 3 && !strcmp(w[2], "ago") && (r = shift(now, w[0], w[1], -1, &clock)))
      || (n == 4 && !strcmp(w[2], "from") && !strcmp(w[3], "now") && (r = shift(now, w[0], w[1], 1, &clock)))) { show_day(r, now, clock); done = TRUE; }
  else if ((t = !g_strcmp0(w[0], "now") ? (w++, g_date_time_ref(now)) : read_date(&w, now))) {
    // Any number of "+ 3 days" after it. Halfway through one, what's there so far still counts.
    while (*w && (!strcmp(*w, "+") || !strcmp(*w, "-"))) {
      int way = **w == '+' ? 1 : -1;
      if (!w[1] || !w[2]) { w += g_strv_length(w); break; }
      r = shift(t, w[1], w[2], way, &clock);
      if (!r) break;
      g_date_time_unref(t);
      t = r;
      r = NULL;
      w += 3;
    }
    if (!*w) { show_day(t, now, clock); done = TRUE; }
  }
  if (t) g_date_time_unref(t);
  if (r) g_date_time_unref(r);
  g_free(words);
  g_strfreev(all);
  g_string_free(apart, TRUE);
  return done;
}
