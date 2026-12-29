#pragma once
/* See extra.c and copy.c. */
#include <glib.h>
#include "mode.h"
extern Mode *const vein_modes[];
/** Whether the user wants any of this. */
gboolean vein_wanted(void);
gboolean vein_is_extra(const Mode *m);
/** The mode that `text` starts with the sign of, or NULL. */
Mode *vein_asked_for(const char *text);
/** Finds what `m` shows for `text`. */
void vein_fill(Mode *m, const char *text);
/** Forget which list the sign was typed in: another one is shown now. */
void vein_settle(void);

/** What to leave on the clipboard. */
extern char *vein_copied;
gboolean vein_can_copy(void);
void vein_leave_copy(void);
