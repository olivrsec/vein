/* The rest of what makes vein-modes quicker to start than rofi. */
#include <glib.h>
#include <pango/pangocairo.h>
#include "rofi-types.h"
#include "view.h"
#include "view-internal.h"
#include "rofi-icon-fetcher.h"
#include "helper.h"
#include "keyb.h"

/* rofi loads every icon in the background, so the list first appears without them. With vein's small copies that takes no time, so
   load them right away and draw once, but only until this much time went into it; icons seen for the first time are slow. */
enum { ENOUGH_US = 8000 };
gboolean vein_fetch(GThreadPool *pool, gpointer job, GError **error) {
  static gint64 spent;
  if (spent >= ENOUGH_US) return g_thread_pool_push(pool, job, error);
  gint64 from = g_get_monotonic_time();
  thread_state *t = job;
  t->callback(t, NULL);
  spent += g_get_monotonic_time() - from;
  return TRUE;
}

/* See theme/fonts.c. */
void vein_fonts(void);
PangoFontMap *vein_font_map(void) {
  static gboolean ready;
  if (!ready) vein_fonts();
  ready = TRUE;
  return pango_cairo_font_map_get_default();
}

/* rofi gathers changes to the list for 10 ms before it draws them. That's right for a stream of changes, but the first one needn't wait. */
guint vein_refresh(guint pause, GSourceFunc draw, gpointer data) {
  static gint64 last;
  gint64 now = g_get_monotonic_time(), due = last ? MAX(now, last + pause * 1000) : now;
  last = due;
  return due == now ? g_idle_add_full(G_PRIORITY_DEFAULT, draw, data, NULL) : g_timeout_add((due - now + 999) / 1000, draw, data);
}

/* vein hands over here when a key asks for something it doesn't do. Do that first, as if the key was pressed now. */
static gboolean act(gpointer what) {
  RofiViewState *s = rofi_view_get_active();
  if (s) { rofi_view_trigger_action(s, SCOPE_GLOBAL, GPOINTER_TO_UINT(what)); rofi_view_maybe_update(s); }
  return G_SOURCE_REMOVE;
}
void vein_first_action(void) {
  unsigned int what = 0;
  static gboolean done;
  if (!done && find_arg_uint("-vein-action", &what) && what) g_idle_add(act, GUINT_TO_POINTER(what));
  done = TRUE;
}
