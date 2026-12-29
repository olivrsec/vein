/* rofi's X11 display, taking over from vein without a gap.

   When vein turns into vein-modes it leaves its connection to the server open, in the file `-vein-from`. Its window stays on screen and it still has
   the keyboard, so what's typed meanwhile doesn't end up in the program behind. Once we're ready for the keyboard we collect those keys, and do as if they
   were pressed now. `-vein-keys` has the ones vein had received, four hexadecimal digits each: key and modifiers. */
#include <glib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <xcb/xcb.h>

static void vein_take_over(void);
// rofi asks for the keyboard in one place.
#define xcb_grab_keyboard(...) (vein_take_over(), xcb_grab_keyboard(__VA_ARGS__))
#include "source/xcb/display.c"
#undef xcb_grab_keyboard

static int before = -1;
static GByteArray *early;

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
  early = g_byte_array_new();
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
  guint8 e[32];
  while (read_all(e, 32)) {
    if (e[0] == 1) {
      guint32 more;
      memcpy(&more, e + 4, 4);
      if (!more) break;
      for (guint8 skip[4]; more && read_all(skip, 4); more--) {}
    } else if ((e[0] & 127) == XCB_KEY_PRESS) g_byte_array_append(early, (guint8[]){e[1], e[28]}, 2);
  }
}

static gboolean leave(G_GNUC_UNUSED gpointer d) { if (before >= 0) close(before); before = -1; return G_SOURCE_REMOVE; }
static gboolean press(G_GNUC_UNUSED gpointer d) {
  for (guint i = 0; early && i + 1 < early->len; i += 2) {
    RofiViewState *s = rofi_view_get_active();
    if (!s) break;
    char *t = nk_bindings_seat_handle_key_with_modmask(xcb->bindings_seat, NULL, early->data[i + 1], early->data[i], NK_BINDINGS_KEY_STATE_PRESS);
    if (t) { rofi_view_handle_text(s, t); g_free(t); }
    rofi_view_maybe_update(s);
  }
  return G_SOURCE_REMOVE;
}
/** With our window in place, does what was typed before it was there, and takes vein's away. */
void vein_catch_up(void) {
  if (config.backend != DISPLAY_XCB) return;
  if (early && early->len) g_idle_add_full(G_PRIORITY_HIGH, press, NULL, NULL);
  if (before >= 0) g_idle_add_full(G_PRIORITY_LOW, leave, NULL, NULL);
}
