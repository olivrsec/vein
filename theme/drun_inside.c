#include "source/modes/drun.c"
#include "inside.h"

const char *vein_drun_id(const void *data, unsigned int line) {
  const DRunModePrivateData *d = data;
  return d && line < d->cmd_list_length && d->entry_list[line].desktop_id ? d->entry_list[line].desktop_id : "";
}
