// Part of backend.c. Describes themes simple enough for vein to draw by itself, and draws the letters for that.
//
// vein's own drawing knows one arrangement: a plain window with an even border, a bar holding the prompt and the search, and one column
// of one-line rows in up to three plain looks. look() says no to anything it can tell is different. It needn't be certain: vein
// compares its own drawing with ours before relying on it.

/* Everything in vein's words; vein/look.blood reads the same fields in the same order. */
struct look {
  gint32 width, border, border_rgb, back_rgb, bar_height, bar_rgb;
  gint32 prompt_x, prompt_y, prompt_rgb, prompt_room, entry_x, entry_y, entry_room, entry_rgb, hint_rgb, caret_rgb, caret_width, caret_hides;
  gint32 row_x, row_y, row_width, row_height, row_step, rows, text_x, text_y, text_room, foot, empty_height;
  gint32 row_rgb[3], text_rgb[3], paper_rgb[3]; // normal, alternate, selected
  gint32 generic, text_height, blinks, fixed, unused;
};

static gint32 colour(widget *w, const char *name, gint32 fallback) {
  cairo_t *c = cairo_create(surface);
  cairo_set_source_rgba(c, 9, 9, 9, 0.5);
  cairo_pattern_t *before = cairo_get_source(c);
  cairo_pattern_reference(before);
  rofi_theme_get_color(w, name, c);
  double r, g, b, a;
  gint32 v = fallback;
  if (cairo_get_source(c) != before && cairo_pattern_get_rgba(cairo_get_source(c), &r, &g, &b, &a) == CAIRO_STATUS_SUCCESS)
    v = a == 0 ? -1 : a < 1 ? -2 : (gint32)(r * 255 + .5) << 16 | (gint32)(g * 255 + .5) << 8 | (gint32)(b * 255 + .5);
  cairo_pattern_destroy(before);
  cairo_destroy(c);
  return v;
}
#define PX(d, o) distance_get_pixel(d, ROFI_ORIENTATION_##o)
static gboolean edges(widget *w, RofiPadding p, int n) { (void)w; return PX(p.left, HORIZONTAL) == n && PX(p.right, HORIZONTAL) == n && PX(p.top, VERTICAL) == n && PX(p.bottom, VERTICAL) == n; }
static gboolean plain(widget *w) {
  cairo_t *c = cairo_create(surface);
  gboolean image = rofi_theme_get_image(w, "background-image", c);
  cairo_destroy(c);
  return !image && edges(w, w->border_radius, 0) && edges(w, w->border, 0);
}
/** A widget's own colour, or what's behind it when it has none; -2 when it's see-through in part. */
static gint32 backing(widget *w, gint32 behind) { gint32 c = colour(w, "background-color", 0xffffff); return c == -1 ? behind : c; }

static gboolean describe(RofiViewState *s, struct look *l) {
#define NEED(x) if (!(x)) { if (g_getenv("VEIN_WHY")) fprintf(stderr, "vein-theme: not simple: %s\n", #x); return FALSE; }
  widget *w = WIDGET(s->main_window);
  NEED((s->sw == &drun_mode || s->sw == &run_mode) && s->text && s->list_view && !fake && !fullscreen);
  // How vein searches and what it lists.
  NEED(config.sort && config.sorting_method_enum == SORT_FZF && config.matching_method == MM_FUZZY && !config.case_sensitive && !config.case_smart && config.tokenize);
  NEED(!config.show_icons && !config.normalize_match && config.cycle && !config.auto_select && config.scroll_method == 0);
  if (s->sw == &drun_mode) {
    NEED(!g_strcmp0(config.drun_match_fields, "name,generic,exec,categories,keywords") && !config.drun_categories && !config.drun_exclude_categories);
    const char *f = config.drun_display_format;
    l->generic = !strcmp(f, "{name} [<span weight='light' size='small'><i>({generic})</i></span>]") ? 1 : !strcmp(f, "{name}") ? 0 : -1;
    NEED(l->generic >= 0);
  }
  // The window, in the middle of the monitor.
  int spot = rofi_theme_get_position(w, "location", config.location == 0 ? WL_CENTER : -1);
  NEED(spot == WL_CENTER && rofi_theme_get_position(w, "anchor", spot) == WL_CENTER);
  NEED(PX(rofi_theme_get_distance(w, "x-offset", config.x_offset), HORIZONTAL) == 0 && PX(rofi_theme_get_distance(w, "y-offset", config.y_offset), VERTICAL) == 0);
  l->width = s->width;
  l->border = PX(w->border.left, HORIZONTAL);
  NEED(edges(w, w->border, l->border) && edges(w, w->margin, 0) && edges(w, w->padding, 0) && edges(w, w->border_radius, 0));
  l->back_rgb = colour(w, "background-color", 0xffffff);
  l->border_rgb = l->border ? colour(w, "border-color", 0) : 0;
  NEED(l->back_rgb >= 0 && l->border_rgb >= 0);
  NEED(g_list_length(vein_box_children(s->main_window)) == 1);
  box *m = vein_box_children(s->main_window)->data;
  NEED(!strcmp(WIDGET(m)->name, "mainbox") && plain(WIDGET(m)));
  gint32 back = backing(WIDGET(m), l->back_rgb);
  NEED(back >= 0);
  // The bar, then the list, and nothing else.
  box *bar = NULL;
  int seen = 0;
  for (GList *i = vein_box_children(m); i; i = i->next) {
    widget *c = i->data;
    if (!c->enabled || !strcmp(c->name, "message")) continue;
    seen++;
    if (!strcmp(c->name, "inputbar")) bar = (box *)c; else NEED(c == WIDGET(s->list_view) && seen == 2);
  }
  NEED(bar && seen == 2 && plain(WIDGET(bar)));
  // One colour from edge to edge: anything around the bar has to look like the list's background.
  NEED(WIDGET(m)->x == l->border && WIDGET(m)->y == l->border && WIDGET(bar)->x == 0 && WIDGET(bar)->y == 0 && WIDGET(bar)->w == WIDGET(m)->w && edges(WIDGET(bar), WIDGET(bar)->margin, 0));
  l->bar_rgb = backing(WIDGET(bar), back);
  l->bar_height = WIDGET(bar)->h;
  NEED(l->bar_rgb >= 0);
  int x0 = l->border, y0 = l->border;
  int before = 0;
  for (GList *i = vein_box_children(bar); i; i = i->next) {
    widget *c = i->data;
    if (!c->enabled) continue;
    NEED(plain(c) && (c == WIDGET(s->prompt) || c == WIDGET(s->text)));
    before++;
  }
  l->prompt_room = 0;
  if (s->prompt && WIDGET(s->prompt)->enabled) {
    widget *c = WIDGET(s->prompt);
    l->prompt_x = x0 + c->x + widget_padding_get_left(c);
    l->prompt_y = y0 + c->y + widget_padding_get_top(c);
    l->prompt_room = c->w - widget_padding_get_padding_width(c);
    l->prompt_rgb = colour(c, "text-color", 0);
    NEED(l->prompt_rgb >= 0 && backing(c, l->bar_rgb) == l->bar_rgb && s->prompt->xalign == 0 && s->prompt->yalign == 0 && s->prompt->tbfc == s->text->tbfc && before == 2 && vein_box_children(bar)->data == (void *)c);
  }
  widget *e = WIDGET(s->text);
  l->entry_x = x0 + e->x + widget_padding_get_left(e);
  l->entry_y = y0 + e->y + widget_padding_get_top(e);
  l->entry_room = e->w - widget_padding_get_padding_width(e);
  l->entry_rgb = colour(e, "text-color", 0);
  l->hint_rgb = colour(e, "placeholder-color", l->entry_rgb);
  l->caret_rgb = colour(e, "cursor-color", l->entry_rgb);
  l->caret_width = PX(rofi_theme_get_distance(e, "cursor-width", 2), HORIZONTAL);
  l->caret_hides = rofi_theme_get_boolean(e, "hide-cursor-on-empty", FALSE);
  l->blinks = rofi_theme_get_boolean(e, "blink", TRUE);
  NEED(l->entry_rgb >= 0 && l->hint_rgb >= 0 && l->caret_rgb >= 0 && backing(e, l->bar_rgb) == l->bar_rgb && s->text->xalign == 0 && s->text->yalign == 0);
  NEED(!rofi_theme_get_boolean(e, "text-outline", FALSE) && !rofi_theme_get_boolean(e, "cursor-outline", FALSE) && !rofi_theme_get_boolean(e, "placeholder-markup", FALSE));
  // The list.
  struct vein_list v = vein_list_look(s->list_view);
  widget *lw = WIDGET(s->list_view);
  // With fewer apps than rows there's nothing to measure by.
  NEED(v.plain && plain(lw) && lw->x == 0 && lw->y >= WIDGET(bar)->h && v.shown >= 2 && v.shown == v.lines);
  NEED(backing(lw, back) == back);
  // Rows start where every colour above is the list's: so the space between bar and list has to be the same colour.
  l->back_rgb = back;
  NEED(PX(rofi_theme_get_distance(w, "height", 0), VERTICAL) == 0);
  widget *one = WIDGET(v.first), *two = WIDGET(v.second);
  l->rows = v.lines;
  l->fixed = v.fixed;
  l->row_x = x0 + one->x;
  l->row_y = y0 + lw->y + one->y;
  l->row_width = one->w;
  l->row_height = one->h;
  l->row_step = two->y - one->y;
  l->foot = widget_padding_get_bottom(lw) + l->border;
  l->empty_height = 2 * l->border + WIDGET(bar)->h + PX(vein_box_spacing(m), VERTICAL) + widget_padding_get_padding_height(WIDGET(m));
  NEED(edges(WIDGET(m), WIDGET(m)->padding, 0) && edges(WIDGET(m), WIDGET(m)->margin, 0));
  NEED(edges(one, one->margin, 0) && plain(one) && v.text && g_list_length(vein_box_children(v.first)) == 1 && vein_box_children(v.first)->data == (void *)v.text);
  textbox *t = v.text;
  widget *tw = WIDGET(t);
  NEED(plain(tw) && t->xalign == 0 && t->tbfc == s->text->tbfc && edges(tw, tw->padding, 0) && edges(tw, tw->margin, 0) && !rofi_theme_get_boolean(tw, "text-outline", FALSE));
  l->text_x = tw->x;
  l->text_y = tw->y;
  l->text_room = tw->w;
  l->text_height = tw->h;
  RofiHighlightColorStyle h = {ROFI_HL_BOLD | ROFI_HL_UNDERLINE, {0, 0, 0, 0}};
  h = rofi_theme_get_highlight(tw, "highlight", h);
  NEED(!(h.style & ~(ROFI_HL_BOLD | ROFI_HL_UNDERLINE)));
  const char *was = one->state, *twas = tw->state;
  static const char *const names[] = {"normal.normal", "alternate.normal", "selected.normal"};
  gboolean fine = TRUE;
  for (int i = 0; i < 3; i++) {
    one->state = tw->state = names[i];
    l->row_rgb[i] = backing(one, back);
    l->paper_rgb[i] = backing(tw, l->row_rgb[i]);
    l->text_rgb[i] = colour(tw, "text-color", 0);
    fine = fine && l->row_rgb[i] >= 0 && l->paper_rgb[i] >= 0 && l->text_rgb[i] >= 0 && plain(one);
  }
  one->state = was; tw->state = twas;
  NEED(fine);
  return TRUE;
}

/** Answers with the look, then the prompt and the placeholder, each ending in NUL; or kind 0 if the theme isn't simple. */
static size_t look(RofiViewState *s, struct answer *a) {
  struct look l = {0};
  a->kind = describe(s, &l) ? 3 : 0;
  memcpy(a->id, &l, sizeof l);
  size_t at = sizeof l;
  const char *texts[] = {s->prompt && s->prompt->text ? s->prompt->text : "", s->text && s->text->placeholder ? rofi_theme_get_string(WIDGET(s->text), "placeholder", "") : ""};
  for (int i = 0; i < 2; i++) { g_strlcpy(a->id + at, texts[i], 160); at += strlen(a->id + at) + 1; }
  return offsetof(struct answer, id) + at;
}

// ---- letters ----

static void put32(GString *o, guint32 v) { g_string_append_len(o, (char *)&v, 4); }

/** The layout rofi would make for `text` in one of vein's four styles: plain, matched, and the same for generic names. */
static PangoLayout *lay(RofiViewState *s, int style, const char *text, gboolean line) {
  textbox *t = vein_list_look(s->list_view).text;
  PangoLayout *p = pango_layout_copy(t->layout);
  pango_layout_set_width(p, -1);
  pango_layout_set_ellipsize(p, PANGO_ELLIPSIZE_NONE);
  pango_layout_set_attributes(p, NULL);
  char *e = g_markup_escape_text(text, -1);
  char *m = style & 2 ? g_strdup_printf("<span weight='light' size='small'><i>%s</i></span>", e) : g_strdup(e);
  pango_layout_set_markup(p, m, -1);
  g_free(m); g_free(e);
  if (style & 1) {
    PangoAttrList *l = pango_layout_get_attributes(p);
    l = l ? pango_attr_list_ref(l) : pango_attr_list_new();
    RofiHighlightColorStyle h = {ROFI_HL_BOLD | ROFI_HL_UNDERLINE, {0, 0, 0, 0}};
    h = rofi_theme_get_highlight(WIDGET(t), "highlight", h);
    if (!line) h.style &= ~ROFI_HL_UNDERLINE;
    helper_token_match_set_pango_attr_on_style(l, 0, G_MAXUINT, h);
    pango_layout_set_attributes(p, l);
    pango_attr_list_unref(l);
  }
  return p;
}

#define PAD 64
/** Draws a layout by itself and finds the part with something in it. */
static void cover(PangoLayout *p, int ascent, cairo_surface_t *on, int box[4]) {
  cairo_t *c = cairo_create(on);
  cairo_set_operator(c, CAIRO_OPERATOR_CLEAR);
  cairo_paint(c);
  cairo_set_operator(c, CAIRO_OPERATOR_OVER);
  cairo_set_source_rgba(c, 0, 0, 0, 1);
  cairo_move_to(c, PAD, PAD + ascent - pango_layout_get_baseline(p) / PANGO_SCALE);
  pango_cairo_show_layout(c, p);
  cairo_destroy(c);
  cairo_surface_flush(on);
  unsigned char *d = cairo_image_surface_get_data(on);
  int st = cairo_image_surface_get_stride(on), w = cairo_image_surface_get_width(on), h = cairo_image_surface_get_height(on);
  box[0] = w; box[1] = h; box[2] = box[3] = 0;
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (d[y * st + x]) {
    box[0] = MIN(box[0], x); box[1] = MIN(box[1], y); box[2] = MAX(box[2], x + 1); box[3] = MAX(box[3], y + 1);
  }
}

static int by_code(const void *a, const void *b) { guint32 x = *(const guint32 *)a, y = *(const guint32 *)b; return x < y ? -1 : x > y; }

/** Writes the file of letters vein draws with; `what` is its path, then more characters to include, as numbers. */
static size_t letters(RofiViewState *s, char *what, struct answer *a) {
  char **words = g_strsplit(what, "\n", -1);
  GArray *want = g_array_new(FALSE, FALSE, 4);
  for (guint32 c = 32; c < 127; c++) g_array_append_val(want, c);
  for (guint32 c = 160; c < 256; c++) g_array_append_val(want, c);
  guint32 dots = 0x2026; g_array_append_val(want, dots);
  for (int i = 1; words[i]; i++) { guint32 c = strtoul(words[i], NULL, 10); if (c >= 256 && c != dots && g_unichar_validate(c)) g_array_append_val(want, c); }
  g_array_sort(want, by_code);
  cairo_surface_t *on = cairo_image_surface_create(CAIRO_FORMAT_A8, 384, 384);
  int st = cairo_image_surface_get_stride(on);
  PangoLayout *base = lay(s, 0, "x", FALSE);
  int ascent = pango_layout_get_baseline(base) / PANGO_SCALE;
  g_object_unref(base);
  GString *table = g_string_new(NULL), *cov = g_string_new(NULL);
  guint16 quick[4][128];
  memset(quick, 255, sizeof quick);
  guint32 n = 0;
  guint8 under[4] = {0};
  for (int style = 0; style < 4; style++) {
    if (style & 1) {
      // Where the line under a match goes, from the letter's baseline, and how thick it is.
      PangoLayout *p = lay(s, style, " ", TRUE);
      int b[4];
      cover(p, ascent, on, b);
      if (b[3] > b[1]) { under[style - 1] = b[1] - PAD - ascent; under[style] = b[3] - b[1]; }
      g_object_unref(p);
    }
    for (guint i = 0; i < want->len; i++) {
      guint32 c = g_array_index(want, guint32, i), last = i ? g_array_index(want, guint32, i - 1) : 0;
      if (c == last) continue;
      char u[8] = {0};
      g_unichar_to_utf8(c, u);
      PangoLayout *p = lay(s, style, u, FALSE);
      int b[4], adv, height;
      cover(p, ascent, on, b);
      pango_layout_get_pixel_size(p, &adv, &height);
      g_object_unref(p);
      int gw = b[2] - b[0], gh = b[3] - b[1], left = b[0] - PAD, top = PAD + ascent - b[1];
      if (gw <= 0 || gw > 127 || gh > 127 || left < -128 || left > 127 || top < -128 || top > 127) gw = gh = left = top = 0;
      if (c < 128) quick[style][c] = n;
      put32(table, (guint32)style << 24 | c);
      put32(table, cov->len);
      gint8 head[4] = {gw, gh, left, top};
      g_string_append_len(table, (char *)head, 4);
      put32(table, adv & 0xffff);
      n++;
      int stride = gw <= 8 ? 8 : gw <= 16 ? 16 : gw;
      unsigned char *d = cairo_image_surface_get_data(on);
      for (int y = 0; y < gh; y++) {
        g_string_append_len(cov, (char *)d + (b[1] + y) * st + b[0], gw);
        for (int x = gw; x < stride; x++) g_string_append_c(cov, 0);
      }
    }
  }
  cairo_surface_destroy(on);
  GString *o = g_string_new("VGL4");
  guint32 at = 32 + sizeof quick;
  put32(o, at + table->len + cov->len);
  put32(o, at); put32(o, n); put32(o, at + table->len);
  put32(o, ascent);
  g_string_append_len(o, (char *)under, 4);
  put32(o, 0);
  g_string_append_len(o, (char *)quick, sizeof quick);
  g_string_append_len(o, table->str, table->len);
  g_string_append_len(o, cov->str, cov->len);
  a->kind = g_file_set_contents(words[0], o->str, o->len, NULL) ? 4 : 0;
  g_string_free(o, TRUE); g_string_free(table, TRUE); g_string_free(cov, TRUE);
  g_array_free(want, TRUE);
  g_strfreev(words);
  return offsetof(struct answer, id);
}
