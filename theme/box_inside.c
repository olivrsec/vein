#include "source/widgets/box.c"
#include "inside.h"

GList *vein_box_children(const box *b) { return b->children; }
RofiDistance vein_box_spacing(const box *b) { return b->spacing; }
