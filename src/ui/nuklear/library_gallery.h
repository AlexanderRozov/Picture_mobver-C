#ifndef PMV_LIBRARY_GALLERY_H
#define PMV_LIBRARY_GALLERY_H

#include <stddef.h>

struct nk_context;

typedef struct pmv_desktop_library_item {
    const char *file_path;
    const char *thumbnail_path;
} pmv_desktop_library_item;

void pmv_library_gallery_draw(struct nk_context *context,
    const pmv_desktop_library_item *items, size_t count, int *selected_index);
void pmv_library_gallery_reset(void);

#endif
