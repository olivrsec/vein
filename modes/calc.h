#pragma once
#include <glib.h>
/* `bits`: it was about hexadecimal or binary numbers, and the result can be shown as one. `unit`: its name, up to a space. */
struct calc { long double v; const char *unit; gboolean bits; };
/** Works out `text`; false when it isn't something to work out. `comma`: decimals are written after a comma. */
gboolean calc(const char *text, gboolean comma, struct calc *out);
char *calc_text(long double v, gboolean comma);
