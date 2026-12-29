/* Leaves text on the clipboard. On X11 that isn't a place: the program that copied something has to stay and hand it out. So a small second
   process does, until something else is copied. */
#include <fcntl.h>
#include <glib.h>
#include <signal.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <xcb/xcb.h>
#include "extra.h"
#include "settings.h"

gboolean vein_can_copy(void) {
  if (config.backend == DISPLAY_XCB) return TRUE;
  char *p = g_find_program_in_path("wl-copy");
  g_free(p);
  return p != NULL;
}

static xcb_atom_t atom(xcb_connection_t *c, const char *name) {
  xcb_intern_atom_reply_t *r = xcb_intern_atom_reply(c, xcb_intern_atom(c, 0, strlen(name), name), NULL);
  return r ? r->atom : 0;
}
static void hand_out(const char *text, int told) {
  xcb_connection_t *c = xcb_connect(NULL, NULL);
  if (xcb_connection_has_error(c)) return;
  xcb_window_t w = xcb_generate_id(c);
  xcb_create_window(c, 0, w, xcb_setup_roots_iterator(xcb_get_setup(c)).data->root, -1, -1, 1, 1, 0, XCB_WINDOW_CLASS_INPUT_ONLY, 0, 0, NULL);
  xcb_atom_t clipboard = atom(c, "CLIPBOARD"), targets = atom(c, "TARGETS"), kinds[5] = {targets, atom(c, "UTF8_STRING"), atom(c, "text/plain;charset=utf-8"), atom(c, "text/plain"), XCB_ATOM_STRING};
  xcb_set_selection_owner(c, w, clipboard, XCB_CURRENT_TIME);
  // Asking for anything waits until the server got that far.
  free(xcb_get_selection_owner_reply(c, xcb_get_selection_owner(c, clipboard), NULL));
  if (write(told, "", 1) < 0) {}
  close(told);
  xcb_generic_event_t *e;
  while ((e = xcb_wait_for_event(c))) {
    int kind = e->response_type & 127;
    if (kind == XCB_SELECTION_CLEAR) return;
    if (kind == XCB_SELECTION_REQUEST) {
      xcb_selection_request_event_t *r = (void *)e;
      // Old programs leave the place to put it to us.
      xcb_atom_t to = r->property ? r->property : r->target;
      union { xcb_selection_notify_event_t e; char all[32]; } a = {.e = {.response_type = XCB_SELECTION_NOTIFY, .time = r->time, .requestor = r->requestor, .selection = r->selection, .target = r->target, .property = to}};
      if (r->target == targets) xcb_change_property(c, XCB_PROP_MODE_REPLACE, r->requestor, to, XCB_ATOM_ATOM, 32, G_N_ELEMENTS(kinds), kinds);
      else if (r->target && (r->target == kinds[1] || r->target == kinds[2] || r->target == kinds[3] || r->target == kinds[4])) xcb_change_property(c, XCB_PROP_MODE_REPLACE, r->requestor, to, r->target, 8, strlen(text), text);
      else a.e.property = 0;
      xcb_send_event(c, 0, r->requestor, 0, a.all);
      xcb_flush(c);
    }
    free(e);
  }
}

void vein_leave_copy(void) {
  if (!vein_copied || !*vein_copied) return;
  int told[2];
  if (pipe(told)) return;
  pid_t p = fork();
  if (p < 0) return;
  if (!p) {
    setsid();
    // Whoever started vein may be waiting for these to close.
    int none = open("/dev/null", O_RDWR);
    for (int i = 0; i < 3; i++) dup2(none, i);
    if (config.backend != DISPLAY_XCB) {
      int in[2];
      if (pipe(in)) _exit(0);
      pid_t tool = fork();
      if (!tool) {
        dup2(in[0], 0);
        // It stays behind by itself. If `told` stayed open in it, vein would wait until something else is copied.
        for (int i = 3, n = sysconf(_SC_OPEN_MAX); i < MIN(n, 1024); i++) close(i);
        execlp("wl-copy", "wl-copy", NULL);
        _exit(1);
      }
      close(in[0]);
      signal(SIGPIPE, SIG_IGN);
      if (write(in[1], vein_copied, strlen(vein_copied)) < 0) {}
      close(in[1]);
      // Once it's done with this, the text is on the clipboard.
      if (tool > 0) waitpid(tool, NULL, 0);
      _exit(0);
    }
    if (told[1] != 3) dup2(told[1], 3);
    // Among the rest is the lock that lets only one launcher run.
    for (int i = 4, n = sysconf(_SC_OPEN_MAX); i < MIN(n, 1024); i++) close(i);
    if (chdir("/")) {}
    hand_out(vein_copied, 3);
    _exit(0);
  }
  close(told[1]);
  char c;
  while (read(told[0], &c, 1) < 0) {}
}
