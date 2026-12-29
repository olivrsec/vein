// vein-theme: rofi's own theme code, painting into memory for vein.
//
// rofi keeps its displays behind an interface. This is one more of them: instead of a window it has a picture that vein puts on
// the screen, and instead of a keyboard it has requests from vein. Everything about how a theme looks is therefore done by
// rofi's unmodified source, in vendor/rofi.
//
// Usage: vein-theme WIDTH HEIGHT WIDTH_MM HEIGHT_MM X Y W H MODE — the screen, then the monitor to use, then drun or run.
//        vein-theme --settings — prints what vein-index needs to know of the configuration.
// Descriptor 3 is a SOCK_SEQPACKET socket and 4 a shared file for the picture, 4 bytes a pixel, premultiplied alpha, rows W wide.
#define _GNU_SOURCE
#include "config.h"
#include "inside.h"
#include "display-internal.h"
#include "view-internal.h"
#include "widgets/widget-internal.h"
#include "settings.h"
#include "theme.h"
#include "helper-theme.h"
#include <cairo.h>
#include <pango/pangocairo.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>

void vein_fonts(void);
gboolean vein_wanted(void);
int rofi_main(int argc, char **argv);
extern GList *parsed_config_files;

enum { TEXT = 1, ACTION, CLICK, CARET, FILES, SAY, LOOK, LETTERS, KEYS };
struct request { guint32 kind; gint32 a, x, y; char text[4096]; };
/* flags: 1 the user accepted the selection, 2 cancelled, 4 every pixel is opaque, 8 switch to another mode, which is then in `selected` */
struct answer { guint32 kind; gint32 x, y, w, h; guint32 flags, shown, selected; char id[4096]; };

static workarea mon;
static int screen_h, screen_mm;
static gboolean fullscreen;
static guint32 *pixels;
static cairo_surface_t *surface, *fake;
static cairo_t *draw;
static GMainLoop *loop;

// ---- the display ----

static gboolean yes(void) { return TRUE; }
static gboolean setup(GMainLoop *l, G_GNUC_UNUSED NkBindings *b) { loop = l; return TRUE; }
static void nothing(void) {}
static int monitor(workarea *m) { *m = mon; return TRUE; }
static void focus(G_GNUC_UNUSED guint w) {}
static void notify(G_GNUC_UNUSED RofiHelperExecuteContext *c, G_GNUC_UNUSED GSpawnChildSetupFunc *s, G_GNUC_UNUSED gpointer *d) {}
static void clipboard(G_GNUC_UNUSED int t, G_GNUC_UNUSED ClipboardCb c, G_GNUC_UNUSED void *d) {}
static guint scale(void) { return 1; }

static void place(RofiViewState *s) {
  // As rofi's X11 display does it.
  int location = rofi_theme_get_position(WIDGET(s->main_window), "location", (const int[]){WL_CENTER, WL_NORTH_WEST, WL_NORTH, WL_NORTH_EAST, WL_EAST, WL_SOUTH_EAST, WL_SOUTH, WL_SOUTH_WEST, WL_WEST}[config.location]);
  int anchor = rofi_theme_get_position(WIDGET(s->main_window), "anchor", location);
  if (fullscreen) { s->x = mon.x; s->y = mon.y; return; }
  s->x = location & WL_WEST ? mon.x : location & WL_EAST ? mon.x + mon.w : mon.x + mon.w / 2;
  s->y = location & WL_NORTH ? mon.y : location & WL_SOUTH ? mon.y + mon.h : mon.y + mon.h / 2;
  s->x -= anchor & WL_WEST ? 0 : anchor & WL_EAST ? s->width : s->width / 2;
  s->y -= anchor & WL_NORTH ? 0 : anchor & WL_SOUTH ? s->height : s->height / 2;
  s->x += distance_get_pixel(rofi_theme_get_distance(WIDGET(s->main_window), "x-offset", config.x_offset), ROFI_ORIENTATION_HORIZONTAL);
  s->y += distance_get_pixel(rofi_theme_get_distance(WIDGET(s->main_window), "y-offset", config.y_offset), ROFI_ORIENTATION_VERTICAL);
}

static void find_width(RofiViewState *s) {
  if (fullscreen) { s->width = mon.w; return; }
  s->width = (mon.w / 100.0f) * DEFAULT_MENU_WIDTH;
  s->width = distance_get_pixel(rofi_theme_get_distance(WIDGET(s->main_window), "width", s->width), ROFI_ORIENTATION_HORIZONTAL);
}

static int find_height(RofiViewState *s) {
  if (fullscreen) return mon.h;
  unsigned h = distance_get_pixel(rofi_theme_get_distance(WIDGET(s->main_window), "height", 0), ROFI_ORIENTATION_VERTICAL);
  return h > 0 ? h : (unsigned)widget_get_desired_height(WIDGET(s->main_window), s->width);
}

static void resized(RofiViewState *s) { widget_resize(WIDGET(s->main_window), s->width, s->height); }
static void update(G_GNUC_UNUSED RofiViewState *s, G_GNUC_UNUSED gboolean queue) {}
static void title(G_GNUC_UNUSED const char *t) {}
static void cursor(G_GNUC_UNUSED RofiCursorType t) {}
static void mouse(G_GNUC_UNUSED RofiViewState *s) {}
static void reload(void) {}
static xcb_window_t window(void) { return 0; }
static void monitor_size(int *w, int *h) { if (w) *w = mon.w; if (h) *h = mon.h; }
static void set_size(RofiViewState *s, gint w, gint h) { if (w > -1) s->width = w; if (h > -1) s->height = h; resized(s); }
static void get_size(RofiViewState *s, gint *w, gint *h) { *w = s->width; *h = s->height; }
static void moved(G_GNUC_UNUSED RofiViewState *s, G_GNUC_UNUSED xcb_configure_notify_event_t *e) {}
static void outside(G_GNUC_UNUSED RofiViewState *s, G_GNUC_UNUSED xcb_window_t t) {}

static void create(MenuFlags flags) {
  CacheState.flags = flags;
  CacheState.entry_history_enable = FALSE;
  surface = cairo_image_surface_create_for_data((unsigned char *)pixels, CAIRO_FORMAT_ARGB32, mon.w, mon.h, mon.w * 4);
  draw = cairo_create(surface);
  // The options rofi gets from an X11 surface when nothing sets others.
  cairo_font_options_t *fo = cairo_font_options_create();
  cairo_font_options_set_antialias(fo, CAIRO_ANTIALIAS_GRAY);
  cairo_font_options_set_hint_style(fo, CAIRO_HINT_STYLE_DEFAULT);
  cairo_font_options_set_hint_metrics(fo, CAIRO_HINT_METRICS_ON);
  PangoContext *p = pango_cairo_create_context(draw);
  pango_cairo_context_set_font_options(p, fo);
  PangoCairoFontMap *map = (PangoCairoFontMap *)pango_cairo_font_map_get_default();
  if (config.dpi > 1) {
    pango_cairo_font_map_set_resolution(map, config.dpi);
  } else if (config.dpi == 0 || config.dpi == 1) {
    double dpi = config.dpi == 1 && mon.mh > 0 ? mon.h * 25.4 / mon.mh : screen_h * 25.4 / screen_mm;
    pango_cairo_font_map_set_resolution(map, dpi);
    config.dpi = dpi;
  } else config.dpi = pango_cairo_font_map_get_resolution(map);
  box *win = box_create(NULL, "window", ROFI_ORIENTATION_HORIZONTAL);
  const char *font = rofi_theme_get_string(WIDGET(win), "font", config.menu_font);
  if (font) {
    PangoFontDescription *d = pango_font_description_from_string(font);
    if (helper_validate_font(d, font)) pango_context_set_font_description(p, d);
    pango_font_description_free(d);
  }
  pango_context_set_language(p, pango_language_get_default());
  textbox_set_pango_context(font, p);
  g_object_unref(p);
  cairo_font_options_destroy(fo);
  fullscreen = rofi_theme_get_boolean(WIDGET(win), "fullscreen", FALSE);
  // "real" needs nothing. A picture to put behind the window works; the ones that copy the screen don't.
  const char *t = rofi_theme_get_string(WIDGET(win), "transparency", NULL);
  if (t && strcmp(t, "real") && strcmp(t, "screenshot") && strcmp(t, "background")) {
    char *path = rofi_expand_path(t);
    fake = cairo_image_surface_create_from_png(path);
    if (cairo_surface_status(fake) != CAIRO_STATUS_SUCCESS) { cairo_surface_destroy(fake); fake = NULL; }
    g_free(path);
  }
  widget_free(WIDGET(win));
}

static const view_proxy view = {
    .update = update, .temp_configure_notify = moved, .temp_click_to_exit = outside, .frame_callback = nothing,
    .queue_redraw = nothing, .set_window_title = title, .calculate_window_position = place, .calculate_window_width = find_width,
    .calculate_window_height = find_height, .window_update_size = resized, .set_cursor = cursor, .ping_mouse = mouse,
    .cleanup = nothing, .hide = nothing, .reload = reload, .__create_window = create, .get_window = window,
    .get_current_monitor = monitor_size, .set_size = set_size, .get_size = get_size, .pool_refresh = nothing,
};
static const view_proxy *view_of(void) { return &view; }
static struct _display_proxy display = {
    .setup = setup, .late_setup = yes, .early_cleanup = nothing, .cleanup = nothing, .dump_monitor_layout = nothing,
    .startup_notification = notify, .monitor_active = monitor, .set_input_focus = focus, .revert_input_focus = nothing,
    .get_clipboard_data = clipboard, .set_fullscreen_mode = nothing, .scale = scale, .view = view_of,
};
struct _display_proxy *const wayland_proxy = &display;
const struct _view_proxy *wayland_view_proxy = &view;

// ---- modes that only lend their name to the mode switcher ----

static int stub_init(G_GNUC_UNUSED Mode *m) { return TRUE; }
static unsigned int stub_count(G_GNUC_UNUSED const Mode *m) { return 0; }
static ModeMode stub_result(G_GNUC_UNUSED Mode *m, G_GNUC_UNUSED int r, G_GNUC_UNUSED char **i, G_GNUC_UNUSED unsigned int l) { return MODE_EXIT; }
static void stub_destroy(G_GNUC_UNUSED Mode *m) {}
static int stub_match(G_GNUC_UNUSED const Mode *m, G_GNUC_UNUSED rofi_int_matcher **t, G_GNUC_UNUSED unsigned int i) { return FALSE; }
static char *stub_text(G_GNUC_UNUSED const Mode *m, G_GNUC_UNUSED unsigned int l, G_GNUC_UNUSED int *s, G_GNUC_UNUSED GList **a, gboolean g) { return g ? g_strdup("") : NULL; }
#define STUB(sym, n) Mode sym = {.name = n, .cfg_name_key = "display-" n, ._init = stub_init, ._get_num_entries = stub_count, ._result = stub_result, ._destroy = stub_destroy, ._token_match = stub_match, ._get_display_value = stub_text, .type = MODE_TYPE_SWITCHER}
STUB(ssh_mode, "ssh");
STUB(wayland_window_mode, "window");

// Icons are loaded when asked for, not in the background: the picture vein gets is then always complete.
void vein_run_now(G_GNUC_UNUSED GThreadPool *p, gpointer job, G_GNUC_UNUSED GError **e) { thread_state *t = job; t->callback(t, NULL); }

// ---- vein's side ----

static void paint(RofiViewState *s) {
  widget *w = WIDGET(s->main_window);
  cairo_save(draw);
  cairo_rectangle(draw, 0, 0, s->width, s->height);
  cairo_clip(draw);
  cairo_set_operator(draw, CAIRO_OPERATOR_SOURCE);
  if (fake) cairo_set_source_surface(draw, fake, mon.x - s->x, mon.y - s->y); else cairo_set_source_rgba(draw, 0, 0, 0, 0);
  cairo_paint(draw);
  cairo_set_operator(draw, CAIRO_OPERATOR_OVER);
  widget_draw(w, draw);
  cairo_restore(draw);
  cairo_surface_flush(surface);
}

static const char *entry_id(RofiViewState *s, unsigned at) {
  if (!s->list_view || at >= s->filtered_lines) return "";
  if (s->sw == &run_mode) return vein_run_id(mode_get_private_data(s->sw), s->line_map[at]);
  if (s->sw != &drun_mode) return "";
  return vein_drun_id(mode_get_private_data(s->sw), s->line_map[at]);
}

static size_t answer(RofiViewState *s, struct answer *a) {
  paint(s);
  a->kind = 1;
  a->x = s->x; a->y = s->y;
  a->w = MIN(s->width, mon.w); a->h = MIN(s->height, mon.h);
  a->shown = s->filtered_lines;
  a->selected = s->list_view ? listview_get_selected(s->list_view) : 0;
  a->flags = 4;
  for (int y = 0; y < a->h && a->flags; y++) {
    // A whole row at a time, so that the compiler can take many pixels at once.
    const guint32 *row = pixels + (gsize)y * mon.w;
    guint32 all = ~0u;
    for (int x = 0; x < a->w; x++) all &= row[x];
    if (all >> 24 != 255) a->flags = 0;
  }
  if (s->quit) {
    if (s->retv & (MENU_QUICK_SWITCH | MENU_CUSTOM_COMMAND)) { a->flags |= 8; a->selected = s->retv & MENU_LOWER_MASK; }
    else a->flags |= s->retv & MENU_OK || s->retv & MENU_CUSTOM_INPUT ? 1 : 2;
    s->quit = FALSE;
  }
  g_strlcpy(a->id, entry_id(s, a->selected), sizeof a->id);
  return offsetof(struct answer, id) + strlen(a->id) + 1;
}

/** The files the look depends on, each with a NUL: the configuration, the themes, and their pictures. */
static void add_images(ThemeWidget *w, GString *out) {
  GHashTableIter it; gpointer v;
  if (w->properties) {
    g_hash_table_iter_init(&it, w->properties);
    while (g_hash_table_iter_next(&it, NULL, &v)) {
      Property *p = v;
      if (p->type == P_IMAGE && p->value.image.type == ROFI_IMAGE_URL && p->value.image.url) {
        char *path = rofi_expand_path(p->value.image.url);
        if (g_path_is_absolute(path)) g_string_append_len(out, path, strlen(path) + 1);
        g_free(path);
      }
    }
  }
  for (unsigned i = 0; i < w->num_widgets; i++) add_images(w->widgets[i], out);
}

static size_t files(struct answer *a) {
  GString *out = g_string_new(NULL);
  // The user's own file even if there isn't one, so that making it is noticed.
  char *own = g_build_filename(g_get_user_config_dir(), "rofi", "config.rasi", NULL);
  g_string_append_len(out, own, strlen(own) + 1);
  for (GList *i = parsed_config_files; i; i = i->next) if (strcmp(i->data, own) && g_path_is_absolute(i->data)) g_string_append_len(out, i->data, strlen(i->data) + 1);
  if (rofi_theme) add_images(rofi_theme, out);
  gsize n = MIN(out->len, sizeof a->id - 1);
  a->kind = 2;
  memcpy(a->id, out->str, n);
  g_string_free(out, TRUE);
  g_free(own);
  return offsetof(struct answer, id) + n;
}

static void click(RofiViewState *s, const struct request *r) {
  s->mouse.x = r->x;
  s->mouse.y = r->y;
  // The same places rofi looks, in the same order.
  static const struct { BindingsScope where; guint once, twice; } at[] = {
      {SCOPE_MOUSE_LISTVIEW_ELEMENT, SELECT_HOVERED_ENTRY, ACCEPT_HOVERED_ENTRY},
      {SCOPE_MOUSE_EDITBOX, MOUSE_CLICK_DOWN, MOUSE_DCLICK_DOWN},
      {SCOPE_MOUSE_MODE_SWITCHER, MOUSE_CLICK_DOWN, MOUSE_CLICK_DOWN},
      {SCOPE_MOUSE_SCROLLBAR, MOUSE_CLICK_UP, MOUSE_CLICK_UP}};
  for (unsigned i = 0; i < G_N_ELEMENTS(at); i++) {
    guint what = r->a ? at[i].twice : at[i].once;
    if (rofi_view_check_action(s, at[i].where, what)) { rofi_view_trigger_action(s, at[i].where, what); return; }
  }
}

#include "look.h"

/** Shows vein's own message where the theme shows messages, or else in the search box. */
static void say(RofiViewState *s, const char *text) {
  if (s->mesg_box) {
    char *m = g_markup_escape_text(text, -1);
    textbox_text(s->mesg_tb, m);
    g_free(m);
    if (*text) widget_enable(WIDGET(s->mesg_box)); else widget_disable(WIDGET(s->mesg_box));
    widget_update(WIDGET(s->main_window));
    int h = find_height(s);
    if (h != s->height) { s->height = h; place(s); }
    resized(s);
  } else if (s->text && *text) textbox_text(s->text, text);
}

/** Matches are usually shown in bold, and the first key would have to wait for that font. Get it while there's nothing else to do. */
static void get_ready(RofiViewState *s) {
  if (!s->list_view || !s->sw || !vein_list_look(s->list_view).text) return;
  PangoLayout *p = lay(s, 1, "abcdefghijklmnopqrstuvwxyz", TRUE);
  cairo_surface_t *on = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1, 1);
  cairo_t *c = cairo_create(on);
  pango_cairo_show_layout(c, p);
  cairo_destroy(c);
  cairo_surface_destroy(on);
  g_object_unref(p);
}

/** Stands in for rofi's main loop. */
void vein_loop(G_GNUC_UNUSED GMainLoop *l) {
  static struct request r;
  static struct answer a;
  while (!rofi_view_get_active() && g_main_context_iteration(NULL, FALSE)) {}
  RofiViewState *s = rofi_view_get_active();
  if (!s) _exit(1);
  // vein decides when the caret blinks.
  if (s->text && s->text->blink_timeout) { g_source_remove(s->text->blink_timeout); s->text->blink_timeout = 0; }
  if (send(3, &a, answer(s, &a), 0) < 0) _exit(1);
  get_ready(s);
  for (;;) {
    ssize_t n = recv(3, &r, sizeof r - 1, 0);
    if (n < (ssize_t)offsetof(struct request, text)) { vein_keep_icons(); _exit(0); }
    ((char *)&r)[n] = 0;
    size_t size = 0;
    // Without a list this is rofi's own error message, and its text stays.
    if (r.kind == TEXT && s->text && s->sw) {
      if (strcmp(s->text->text, r.text)) { textbox_text(s->text, r.text); s->refilter = TRUE; }
      textbox_cursor(s->text, r.a);
      if (s->refilter) rofi_view_refilter(s);
    } else if (r.kind == ACTION) rofi_view_trigger_action(s, SCOPE_GLOBAL, r.a);
    else if (r.kind == CLICK) click(s, &r);
    else if (r.kind == CARET && s->text) s->text->blink = r.a;
    else if (r.kind == FILES) size = files(&a);
    else if (r.kind == SAY) say(s, r.text);
    else if (r.kind == LOOK) size = look(s, &a);
    else if (r.kind == KEYS) { a.kind = 5; size = offsetof(struct answer, id) + 8 * vein_bindings((guint8 *)a.id, 200); }
    else if (r.kind == LETTERS) size = letters(s, r.text, &a);
    // "blink" counts up while typing in rofi, to keep the caret still; here it's only on or off.
    if (s->text && r.kind != CARET) s->text->blink = 1;
    if (!size) size = answer(s, &a);
    if (send(3, &a, size, 0) < 0) _exit(0);
  }
}

/** rofi allows one copy of itself at a time by locking a file. That's vein's business, not ours. */
int vein_no_lock(G_GNUC_UNUSED const char *file, G_GNUC_UNUSED gboolean replace) { return 0; }

static gboolean same(const char *a, const char *b) { return !g_strcmp0(a ? a : "", b); }
/** Whether the configuration asks for something about apps and commands that only vein-modes does. */
static gboolean beyond_vein(void) {
  ThemeWidget *t = rofi_config_find_widget("timeout", NULL, TRUE);
  Property *p = t ? rofi_theme_find_property(t, P_INTEGER, "delay", TRUE) : NULL;
  return (p && p->type == P_INTEGER && p->value.i > 0) || vein_mouse_changed() || config.hover_select || !config.click_to_exit || config.auto_select || !same(config.monitor, "-5") ||
         !same(config.filter, "") || config.cache_dir || config.disable_history || config.max_history_size != 25 || !same(config.ignored_prefixes, "") || !same(config.run_command, "{cmd}") ||
         config.on_selection_changed || config.on_mode_changed || config.on_entry_accepted || config.on_menu_canceled || config.on_menu_error;
}
/** Themes can put a copy of the screen, or of its wallpaper, behind the window. We have neither. */
static gboolean copies_screen(void) {
  ThemeWidget *w = rofi_theme_find_widget("window", NULL, FALSE);
  Property *p = w ? rofi_theme_find_property(w, P_STRING, "transparency", FALSE) : NULL;
  return p && p->type == P_STRING && (!g_strcmp0(p->value.s, "screenshot") || !g_strcmp0(p->value.s, "background"));
}
/** The app mode's own settings say which folders to read. vein-index always reads the usual ones. */
static gboolean own_folders(void) {
  ThemeWidget *w = rofi_config_find_widget("drun", NULL, TRUE);
  static const char *const names[] = {"scan-desktop", "parse-user", "parse-system"};
  for (gsize i = 0; i < G_N_ELEMENTS(names); i++) if (w && rofi_theme_find_property(w, P_BOOLEAN, names[i], TRUE)) return TRUE;
  return FALSE;
}
/** Takes the place of -dump-config. A line each. */
void vein_settings(G_GNUC_UNUSED FILE *out, G_GNUC_UNUSED gboolean changes) {
  gboolean beyond = beyond_vein() || copies_screen();
  printf("drun %s\n", beyond || own_folders() || config.drun_show_actions || !same(config.drun_url_launcher, "xdg-open") || !same(config.run_shell_command, "{terminal} -e {cmd}") ? "no" : "yes");
  printf("run %s\n", beyond || !same(config.run_list_command, "") ? "no" : "yes");
  printf("extras %s\n", vein_wanted() ? "yes" : "no");
  printf("terminal %s\n", config.terminal_emulator ? config.terminal_emulator : "");
  char *own = g_build_filename(g_get_user_config_dir(), "rofi", "config.rasi", NULL);
  printf("file %s\n", own);
  for (GList *i = parsed_config_files; i; i = i->next) if (strcmp(i->data, own) && g_path_is_absolute(i->data)) printf("file %s\n", (char *)i->data);
  fflush(stdout);
  _exit(0);
}

int main(int argc, char **argv) {
  if (argc == 2 && !strcmp(argv[1], "--settings")) {
    char *args[] = {"rofi", "-dump-config", "-no-plugins", NULL};
    return rofi_main(3, args);
  }
  if (argc < 10) { fputs("vein-theme is started by vein.\n", stderr); return 2; }
  int v[9];
  for (int i = 1; i < 9; i++) v[i] = atoi(argv[i]);
  screen_h = v[2];
  screen_mm = v[4] > 0 ? v[4] : 1;
  mon = (workarea){.x = v[5], .y = v[6], .w = v[7], .h = v[8], .mw = v[3], .mh = v[4]};
  pixels = mmap(NULL, (size_t)mon.w * mon.h * 4, PROT_READ | PROT_WRITE, MAP_SHARED, 4, 0);
  if (pixels == MAP_FAILED) return 1;
  vein_fonts();
  char *args[] = {"rofi", "-show", argv[9], "-no-plugins", NULL};
  return rofi_main(4, args);
}
