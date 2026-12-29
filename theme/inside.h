#ifndef VEIN_INSIDE_H
#define VEIN_INSIDE_H
/* Looks inside four of rofi's source files, for what they keep to themselves. Each *_inside.c is one of those files plus the
   functions declared here. */
#include "mode.h"
#include "mode-private.h"
#include "widgets/icon.h"
#include "widgets/box.h"
#include "widgets/listview.h"
#include "widgets/textbox.h"
#include "theme.h"
extern Mode drun_mode;
/** The id of an app in drun's list, or "". */
const char *vein_drun_id(const void *data, unsigned int line);
GList *vein_box_children(const box *b);
RofiDistance vein_box_spacing(const box *b);
struct vein_list {
  /** Nothing about how it's laid out is unusual. */
  gboolean plain;
  /** The window keeps its height however few results there are. */
  gboolean fixed;
  unsigned int lines, shown;
  box *first, *second;
  textbox *text;
};
struct vein_list vein_list_look(listview *l);
/** The same for the command list: its name, 0x1f, and what runs it, as in the history. */
const char *vein_run_id(const void *data, unsigned int line);
extern Mode run_mode;
/** Whether the configuration changes what the mouse does. */
gboolean vein_mouse_changed(void);
/** Lists the keys the configuration binds, or none when they are rofi's own. Answers how many. */
unsigned vein_bindings(guint8 *out, unsigned most);
/** Writes down what was learned about icons, if anything. */
void vein_keep_icons(void);
#endif
