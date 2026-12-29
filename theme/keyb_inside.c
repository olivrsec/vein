#include "source/keyb.c"
#include "inside.h"
#include <xkbcommon/xkbcommon.h>

static char *shipped[G_N_ELEMENTS(rofi_bindings)];
/** Before anything reads the configuration, which replaces these. */
__attribute__((constructor)) static void remember(void) { for (gsize i = 0; i < G_N_ELEMENTS(rofi_bindings); i++) shipped[i] = rofi_bindings[i].binding; }

/* Eight bytes a key: u32 symbol, u8 modifiers as X11 has them, u8 rofi's number for the action, u16 0. */
unsigned vein_bindings(guint8 *out, unsigned most) {
  gboolean changed = FALSE;
  unsigned n = 0;
  for (gsize i = 0; i < G_N_ELEMENTS(rofi_bindings); i++) {
    ActionBindingEntry *b = &rofi_bindings[i];
    if (b->scope != SCOPE_GLOBAL) continue;
    if (g_strcmp0(b->binding, shipped[i])) changed = TRUE;
    char **keys = g_strsplit(b->binding, ",", -1);
    for (int k = 0; keys[k] && n < most; k++) {
      static const struct { const char *name; guint8 mask; } mods[] = {{"Shift", 1}, {"Control", 4}, {"Alt", 8}, {"Super", 64}};
      char **parts = g_strsplit(g_strstrip(keys[k]), "+", -1);
      guint32 sym = 0;
      guint8 mask = 0;
      gboolean fine = parts[0] && parts[0][0] != '!';
      for (int p = 0; parts[p]; p++) {
        gboolean mod = FALSE;
        for (gsize m = 0; m < G_N_ELEMENTS(mods); m++) if (parts[p + 1] && !g_ascii_strcasecmp(parts[p], mods[m].name)) { mask |= mods[m].mask; mod = TRUE; }
        if (mod) continue;
        // One key per binding, and only modifiers vein knows.
        if (sym) fine = FALSE;
        sym = xkb_keysym_from_name(parts[p], XKB_KEYSYM_NO_FLAGS);
        if (!sym) fine = FALSE;
      }
      if (fine && sym) {
        memcpy(out + n * 8, &sym, 4);
        out[n * 8 + 4] = mask; out[n * 8 + 5] = b->id; out[n * 8 + 6] = out[n * 8 + 7] = 0;
        n++;
      }
      g_strfreev(parts);
    }
    g_strfreev(keys);
  }
  return changed ? n : 0;
}

gboolean vein_mouse_changed(void) {
  for (gsize i = 0; i < G_N_ELEMENTS(rofi_bindings); i++) if (rofi_bindings[i].scope != SCOPE_GLOBAL && g_strcmp0(rofi_bindings[i].binding, shipped[i])) return TRUE;
  return FALSE;
}
