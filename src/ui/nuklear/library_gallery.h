#ifndef PMV_LIBRARY_GALLERY_H
#define PMV_LIBRARY_GALLERY_H

#include <stddef.h>\n#include "desktop_ui.h"

struct nk_context;

void pmv_library_gallery_draw(struct nk_context *context,
    const pmv_desktop_library_item *items, size_t count, int *selected_index);
void pmv_library_gallery_reset(void);

#endif
