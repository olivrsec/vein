#include "source/widgets/listview.c"
#include "inside.h"

struct vein_list vein_list_look(listview *v) {
  struct vein_list l = {.fixed = v->fixed_num_lines, .lines = v->menu_lines, .shown = v->cur_elements};
  l.plain = v->type == LISTVIEW && !widget_enabled(WIDGET(v->scrollbar)) && v->menu_columns == 1 && (v->fixed_num_lines || v->dynamic) &&
            !v->reverse && !v->require_input && v->pack_direction == ROFI_ORIENTATION_VERTICAL && v->cycle && v->emode == PANGO_ELLIPSIZE_END;
  if (v->cur_elements > 0) { l.first = v->boxes[0].box; l.text = v->boxes[0].textbox; }
  if (v->cur_elements > 1) l.second = v->boxes[1].box;
  return l;
}
