/* rofi's main program, with two things put off and one left out. Nothing it does changes, only when.

   - A mode is prepared when it's first shown. rofi prepares every enabled one, so `-show run` also reads all apps and windows.
   - Icon themes are read when an icon isn't known yet: see theme/icons.c.
   - Once the window is gone and the results are written, the program ends. rofi first frees its memory piece by piece. */
#include <glib.h>
#include "mode.h"
#include "mode-private.h"
#include "view.h"
#include "helper.h"

static gboolean vein_mode_init(Mode *m);
static RofiViewState *vein_view_create(Mode *m, const char *input, MenuFlags flags, void (*done)(RofiViewState *));
static void vein_switch(RofiViewState *s, Mode *m);
static void vein_end(int pid_file);
static void vein_more(void);
#include "modes/script.h"
#include "extra.h"
// The last thing rofi does to find its modes.
#define script_mode_gather_user_scripts() (script_mode_gather_user_scripts(), vein_more())
#define mode_init vein_mode_init
#define rofi_view_create vein_view_create
#define rofi_view_switch_mode vein_switch
#define remove_pid_file vein_end
#include "source/rofi.c"
#undef script_mode_gather_user_scripts
#undef mode_init
#undef rofi_view_create
#undef rofi_view_switch_mode
#undef remove_pid_file

void vein_keep_icons(void);
void vein_first_action(void);
void vein_catch_up(void);

static void vein_more(void) { for (int i = 0; vein_modes[i]; i++) rofi_collectmodes_add(vein_modes[i]); }

/* A mode in a window of its own could no longer see what had the focus before, and other people's modes may count on rofi's order. */
static gboolean can_wait(const Mode *m) {
  static const Mode *own[] = {&drun_mode, &run_mode, &ssh_mode, &combi_mode, &help_keys_mode, &file_browser_mode, &recursive_browser_mode, &window_mode, &window_mode_cd};
  if (find_arg("-normal-window") >= 0) return FALSE;
  for (gsize i = 0; i < G_N_ELEMENTS(own); i++) if (m == own[i]) return TRUE;
  return FALSE;
}
static gboolean vein_mode_init(Mode *m) { return can_wait(m) || mode_init(m); }

static gboolean ready(Mode *m) {
  if (mode_init(m)) return TRUE;
  char *why = g_strdup_printf("Failed to initialize the mode: %s\n", mode_get_name(m));
  rofi_view_error_dialog(why, ERROR_MSG_MARKUP);
  g_free(why);
  return FALSE;
}
static RofiViewState *vein_view_create(Mode *m, const char *input, MenuFlags flags, void (*done)(RofiViewState *)) {
  if (!ready(m)) return NULL;
  RofiViewState *s = rofi_view_create(m, input, flags, done);
  vein_first_action();
  vein_catch_up();
  return s;
}
static void vein_switch(RofiViewState *s, Mode *m) { vein_settle(); if (ready(m)) rofi_view_switch_mode(s, m); }

static void vein_end(int pid_file) {
  remove_pid_file(pid_file);
  for (unsigned int i = 0; i < num_modes; i++) if (!can_wait(modes[i])) mode_destroy(modes[i]);
  vein_keep_icons();
  display_cleanup();
  vein_leave_copy();
  fflush(NULL);
  _exit(return_code);
}

/* rofi starts terminal programs with a script of its own, which isn't there without rofi. Then use what there is, as vein-index does. */
__attribute__((constructor)) static void find_terminal(void) {
  char *found = g_find_program_in_path(config.terminal_emulator);
  static const char *const others[] = {"i3-sensible-terminal", "x-terminal-emulator", "alacritty", "kitty", "foot", "xterm"};
  const char *own = g_getenv("TERMINAL");
  if (!found && own && (found = g_find_program_in_path(own))) config.terminal_emulator = g_strdup(own);
  for (gsize i = 0; !found && i < G_N_ELEMENTS(others); i++) if ((found = g_find_program_in_path(others[i]))) config.terminal_emulator = g_strdup(others[i]);
  g_free(found);
}
