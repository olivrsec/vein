/* rofi's X11 display, taking over from vein without a gap.

   When vein turns into vein-modes it leaves its connection to the server open, in the file `-vein-from`. Its window stays on screen and it still has
   the keyboard, so what's typed meanwhile doesn't end up in the program behind. Once we're ready for the keyboard we collect those keys, and do as if they
   were pressed now. The same goes for keys that come before there's a list to type in, which rofi drops. `-vein-keys` has the ones vein had received, six hexadecimal digits each: key and modifiers. */
#include <glib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <xcb/xcb.h>

static void vein_take_over(void);
static gboolean vein_event(xcb_generic_event_t *e, gpointer d);
// rofi asks for the keyboard in one place.
#define xcb_grab_keyboard(...) (vein_take_over(), xcb_grab_keyboard(__VA_ARGS__))
#include <libgwater-xcb.h>
// And it hears what happens in one place.
#define g_water_xcb_source_new(c, name, screen, f, d, free) g_water_xcb_source_new(c, name, screen, vein_event, d, free)
#include "view.h"
// Pressing Shift before there was a list crashed it.
static void vein_update(RofiViewState *s) { if (s) rofi_view_maybe_update(s); }
#define rofi_view_maybe_update vein_update
#include "source/xcb/display.c"
#undef rofi_view_maybe_update
#undef xcb_grab_keyboard
#undef g_water_xcb_source_new

static int before = -1;
static GByteArray *early;

/** `modifiers` as the server gives them: 8 bits of modifiers, 5 of mouse buttons and 2 for the keyboard layout. */
static void remember(guint8 key, guint16 modifiers) {
  if (!early) early = g_byte_array_new();
  g_byte_array_append(early, (guint8[]){key, modifiers, modifiers >> 8}, 3);
}
/* rofi asks which modifiers and layout are on when it starts, and goes by that until it hears of a change. But the keys that are waiting by then were
   pressed before, perhaps with others. So until it hears of one, each key says itself. */
static gboolean told;
static void hold(guint8 modifiers, guint8 layout) { nk_bindings_seat_update_mask(xcb->bindings_seat, NULL, modifiers, 0, 0, layout, 0, 0); }
static gboolean vein_event(xcb_generic_event_t *e, gpointer d) {
  if (e && e->response_type == xcb->xkb.first_event && e->pad0 == XCB_XKB_STATE_NOTIFY) told = TRUE;
  if (e && (e->response_type & 127) == XCB_KEY_PRESS && !told && rofi_view_get_active()) {
    guint16 with = ((xcb_key_press_event_t *)e)->state;
    hold(with, with >> 13 & 3);
  }
  if (e && (e->response_type & 127) == XCB_KEY_PRESS && !rofi_view_get_active()) remember(((xcb_key_press_event_t *)e)->detail, ((xcb_key_press_event_t *)e)->state);
  return main_loop_x11_event_handler(e, d);
}

/** Reads exactly `n` bytes, but doesn't wait long. */
static gboolean read_all(void *to, gsize n) {
  for (gsize have = 0; have < n;) {
    struct pollfd p = {before, POLLIN, 0};
    if (poll(&p, 1, 200) <= 0) return FALSE;
    ssize_t k = read(before, (char *)to + have, n - have);
    if (k <= 0) return FALSE;
    have += k;
  }
  return TRUE;
}
static void vein_take_over(void) {
  unsigned int fd = 0;
  static gboolean done;
  if (done) return;
  done = TRUE;
  if (!early) early = g_byte_array_new();
  char *given = NULL;
  if (find_arg_str("-vein-keys", &given)) for (; g_ascii_isxdigit(given[0]) && g_ascii_isxdigit(given[1]); given += 2) {
    guint8 b = g_ascii_xdigit_value(given[0]) << 4 | g_ascii_xdigit_value(given[1]);
    g_byte_array_append(early, &b, 1);
  }
  if (!find_arg_uint("-vein-from", &fd) || fd < 3) return;
  int kind;
  socklen_t size = sizeof kind;
  if (getsockopt(fd, SOL_SOCKET, SO_TYPE, &kind, &size)) return;
  before = fd;
  // Not for the programs we start.
  fcntl(before, F_SETFD, FD_CLOEXEC);
  // Let go of the mouse and the keyboard, then ask where the focus is: everything up to that answer was typed before.
  static const guint8 ask[] = {27, 0, 2, 0, 0, 0, 0, 0, 32, 0, 2, 0, 0, 0, 0, 0, 43, 0, 1, 0};
  if (send(before, ask, sizeof ask, MSG_NOSIGNAL) != sizeof ask) return;
  // Take the keyboard right behind that. rofi does it again, but if we read the answer first, a key could slip through to the program behind.
  xcb_discard_reply(xcb->connection, xcb_grab_keyboard(xcb->connection, 1, xcb->screen->root, XCB_CURRENT_TIME, XCB_GRAB_MODE_ASYNC, XCB_GRAB_MODE_ASYNC).sequence);
  xcb_flush(xcb->connection);
  guint8 e[32];
  while (read_all(e, 32)) {
    if (e[0] == 1) {
      guint32 more;
      memcpy(&more, e + 4, 4);
      if (!more) break;
      for (guint8 skip[4]; more && read_all(skip, 4); more--) {}
    } else if ((e[0] & 127) == XCB_KEY_PRESS) remember(e[1], e[28] | e[29] << 8);
  }
}

static gboolean leave(G_GNUC_UNUSED gpointer d) { if (before >= 0) close(before); before = -1; return G_SOURCE_REMOVE; }
static gboolean press(G_GNUC_UNUSED gpointer d) {
  xcb_connection_t *c = xcb->connection;
  xcb_xkb_get_controls_reply_t *k = xcb_xkb_get_controls_reply(c, xcb_xkb_get_controls(c, xcb->xkb.device_id), NULL);
  int layouts = k ? k->numGroups : 1;
  free(k);
  for (guint i = 0; early && i + 2 < early->len; i += 3) {
    RofiViewState *s = rofi_view_get_active();
    if (!s) break;
    guint8 mods = early->data[i + 1], layout = early->data[i + 2] >> 5 & 3;
    // On vein's connection the server may have called a second layout AltGr: see `unsure` in vein/keys.blood.
    if (!layout && layouts > 1 && mods & XCB_MOD_MASK_5) { layout = 1; mods &= ~XCB_MOD_MASK_5; }
    hold(mods, layout);
    char *t = nk_bindings_seat_handle_key(xcb->bindings_seat, NULL, early->data[i], NK_BINDINGS_KEY_STATE_PRESS);
    if (t) { rofi_view_handle_text(s, t); g_free(t); }
    rofi_view_maybe_update(s);
  }
  told = FALSE;
  return G_SOURCE_REMOVE;
}
/** With our window in place, does what was typed before it was there, and takes vein's away. */
void vein_catch_up(void) {
  if (config.backend != DISPLAY_XCB) return;
  if (early && early->len) g_idle_add_full(G_PRIORITY_HIGH, press, NULL, NULL);
  if (before >= 0) g_idle_add_full(G_PRIORITY_LOW, leave, NULL, NULL);
}
