#pragma once
/* See extra.c, files.c, when.c, procs.c and copy.c. */
#include <glib.h>
#include "mode.h"
extern Mode *const vein_modes[];
/** Whether the user wants any of this. */
gboolean vein_wanted(void);
gboolean vein_is_extra(const Mode *m);
/** The mode that `text`, typed in the list `base`, starts with the sign of. Or NULL. */
Mode *vein_asked_for(const Mode *base, const char *text);
/** Finds what `m` shows for `text`. */
void vein_fill(Mode *m, const char *text);
/** Which row should be selected now, or -1 to leave that alone. `row` is the selected one, before vein_fill. */
void vein_hold(Mode *m, const char *text, unsigned int row);
int vein_held(void);
/** Forget which list the sign was typed in: another one is shown now. */
void vein_settle(void);

/** Adds a row. `worth` is what choosing it gives, and `icon` a name or picture, or NULL. All three are freed later. */
void vein_row(char *shown, char *worth, char *icon);
/** The rows for files called `text`, or the ones last used if it's empty. Calls rofi_view_reload when there are more. */
void vein_files(const char *text);
void vein_opened(const char *path);
/** Answers questions about dates and times, if `text` is one. */
gboolean vein_when(const char *text, GDateTime *now);

/** The running programs with `text` in their name, each worth "k" and that name. */
void vein_programs(const char *text);
void vein_kill(const char *name, gboolean force);

/** What to leave on the clipboard. */
extern char *vein_copied;
gboolean vein_can_copy(void);
void vein_leave_copy(void);
