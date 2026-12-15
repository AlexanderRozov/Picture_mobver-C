#ifndef PMV_DESKTOP_UI_H
#define PMV_DESKTOP_UI_H

#include <windows.h>
#include <stdint.h>
#include <stddef.h>

typedef void (*pmv_desktop_scan_fn)(void *user_data);

typedef struct pmv_desktop_library_item {
    const char *file_path;
    const char *thumbnail_path;
} pmv_desktop_library_item;

typedef struct pmv_desktop_ui_status {
    const char *library_path;
    const char *status_text;
    uint64_t files_found;
    int scan_succeeded;
    const pmv_desktop_library_item *library_items;
    size_t library_item_count;
} pmv_desktop_ui_status;

int pmv_desktop_ui_initialize(HWND window);
void pmv_desktop_ui_begin_input(void);
void pmv_desktop_ui_end_input(void);
int pmv_desktop_ui_handle_event(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void pmv_desktop_ui_render(const pmv_desktop_ui_status *status,
    pmv_desktop_scan_fn on_scan, void *user_data);
void pmv_desktop_ui_reset_gallery(void);
void pmv_desktop_ui_shutdown(void);

#endif
