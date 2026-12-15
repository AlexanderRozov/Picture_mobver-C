#define WIN32_LEAN_AND_MEAN
#define NK_INCLUDE_FIXED_TYPES
#define NK_INCLUDE_STANDARD_IO
#define NK_INCLUDE_STANDARD_VARARGS
#define NK_INCLUDE_DEFAULT_ALLOCATOR
#define NK_IMPLEMENTATION
#define NK_GDI_IMPLEMENTATION

#include <windows.h>
#include <stdio.h>
#include <string.h>

#include "nuklear.h"
#include "nuklear_gdi.h"
#include "desktop_ui.h"

typedef enum pmv_desktop_page {
    PMV_PAGE_OVERVIEW = 0,
    PMV_PAGE_LIBRARY,
    PMV_PAGE_GALLERY,
    PMV_PAGE_DOWNLOADS,
    PMV_PAGE_TAGS,
    PMV_PAGE_SETTINGS
} pmv_desktop_page;

static struct nk_context *g_context;
static GdiFont *g_font;
static HDC g_window_dc;
static HWND g_window;
static pmv_desktop_page g_page = PMV_PAGE_OVERVIEW;

static struct nk_color g_theme[NK_COLOR_COUNT] = {
    [NK_COLOR_TEXT] = { 224, 229, 238, 255 },
    [NK_COLOR_WINDOW] = { 18, 21, 28, 255 },
    [NK_COLOR_HEADER] = { 27, 32, 42, 255 },
    [NK_COLOR_BORDER] = { 43, 50, 64, 255 },
    [NK_COLOR_BUTTON] = { 39, 47, 62, 255 },
    [NK_COLOR_BUTTON_HOVER] = { 57, 76, 103, 255 },
    [NK_COLOR_BUTTON_ACTIVE] = { 67, 105, 153, 255 },
    [NK_COLOR_TOGGLE] = { 35, 42, 55, 255 },
    [NK_COLOR_TOGGLE_HOVER] = { 51, 65, 85, 255 },
    [NK_COLOR_TOGGLE_CURSOR] = { 91, 157, 235, 255 },
    [NK_COLOR_SELECT] = { 39, 47, 62, 255 },
    [NK_COLOR_SELECT_ACTIVE] = { 67, 105, 153, 255 },
    [NK_COLOR_SLIDER] = { 35, 42, 55, 255 },
    [NK_COLOR_SLIDER_CURSOR] = { 91, 157, 235, 255 },
    [NK_COLOR_SLIDER_CURSOR_HOVER] = { 112, 177, 250, 255 },
    [NK_COLOR_SLIDER_CURSOR_ACTIVE] = { 67, 105, 153, 255 },
    [NK_COLOR_PROPERTY] = { 27, 32, 42, 255 },
    [NK_COLOR_EDIT] = { 27, 32, 42, 255 },
    [NK_COLOR_EDIT_CURSOR] = { 224, 229, 238, 255 },
    [NK_COLOR_COMBO] = { 27, 32, 42, 255 },
    [NK_COLOR_CHART] = { 27, 32, 42, 255 },
    [NK_COLOR_CHART_COLOR] = { 91, 157, 235, 255 },
    [NK_COLOR_CHART_COLOR_HIGHLIGHT] = { 112, 177, 250, 255 },
    [NK_COLOR_SCROLLBAR] = { 27, 32, 42, 255 },
    [NK_COLOR_SCROLLBAR_CURSOR] = { 57, 68, 88, 255 },
    [NK_COLOR_SCROLLBAR_CURSOR_HOVER] = { 73, 91, 119, 255 },
    [NK_COLOR_SCROLLBAR_CURSOR_ACTIVE] = { 91, 157, 235, 255 },
    [NK_COLOR_TAB_HEADER] = { 27, 32, 42, 255 },
    [NK_COLOR_KNOB] = { 35, 42, 55, 255 },
    [NK_COLOR_KNOB_CURSOR] = { 91, 157, 235, 255 },
    [NK_COLOR_KNOB_CURSOR_HOVER] = { 112, 177, 250, 255 },
    [NK_COLOR_KNOB_CURSOR_ACTIVE] = { 67, 105, 153, 255 }
};

static void draw_navigation_item(const char *label, pmv_desktop_page page)
{
    if (nk_button_label(g_context, label))
        g_page = page;
}

static void draw_sidebar(float height)
{
    if (nk_begin(g_context, "Sidebar", nk_rect(0, 0, 224, height),
        NK_WINDOW_NO_SCROLLBAR | NK_WINDOW_BACKGROUND)) {
        nk_layout_row_dynamic(g_context, 38, 1);
        nk_label(g_context, "PICTUREMOBVER", NK_TEXT_LEFT);
        nk_layout_row_dynamic(g_context, 22, 1);
        nk_label_colored(g_context, "C17 DESKTOP", nk_rgb(120, 169, 230), NK_TEXT_LEFT);
        nk_spacing(g_context, 1);
        nk_layout_row_dynamic(g_context, 32, 1);
        draw_navigation_item("Overview", PMV_PAGE_OVERVIEW);
        draw_navigation_item("Local Library", PMV_PAGE_LIBRARY);
        draw_navigation_item("Gallery", PMV_PAGE_GALLERY);
        draw_navigation_item("Downloads", PMV_PAGE_DOWNLOADS);
        draw_navigation_item("Tags", PMV_PAGE_TAGS);
        nk_spacing(g_context, 2);
        nk_layout_row_dynamic(g_context, 32, 1);
        draw_navigation_item("Settings", PMV_PAGE_SETTINGS);
        nk_layout_row_dynamic(g_context, 24, 1);
        nk_label_colored(g_context, "Native UI  |  Nuklear", nk_rgb(130, 143, 164), NK_TEXT_LEFT);
    }
    nk_end(g_context);
}

static void draw_header(float width)
{
    if (nk_begin(g_context, "TopBar", nk_rect(224, 0, width - 224, 68),
        NK_WINDOW_NO_SCROLLBAR | NK_WINDOW_BACKGROUND)) {
        nk_layout_row_dynamic(g_context, 28, 1);
        nk_label(g_context, "PictureMobver", NK_TEXT_LEFT);
        nk_layout_row_dynamic(g_context, 20, 1);
        nk_label_colored(g_context, "Native Windows desktop application", nk_rgb(139, 151, 171), NK_TEXT_LEFT);
    }
    nk_end(g_context);
}

static void draw_metric(const char *title, const char *value, const char *description)
{
    if (nk_group_begin(g_context, title, NK_WINDOW_BORDER)) {
        nk_layout_row_dynamic(g_context, 22, 1);
        nk_label_colored(g_context, title, nk_rgb(145, 160, 184), NK_TEXT_LEFT);
        nk_layout_row_dynamic(g_context, 34, 1);
        nk_label(g_context, value, NK_TEXT_LEFT);
        nk_layout_row_dynamic(g_context, 20, 1);
        nk_label_colored(g_context, description, nk_rgb(125, 139, 159), NK_TEXT_LEFT);
        nk_group_end(g_context);
    }
}

static void draw_overview(const pmv_desktop_ui_status *status, pmv_desktop_scan_fn on_scan, void *user_data)
{
    char count_text[48];
    const char *path = status && status->library_path ? status->library_path : "No folder selected";

    (void)snprintf(count_text, sizeof(count_text), "%llu",
        (unsigned long long)(status ? status->files_found : 0));

    nk_layout_row_dynamic(g_context, 34, 1);
    nk_label(g_context, "Overview", NK_TEXT_LEFT);
    nk_layout_row_dynamic(g_context, 22, 1);
    nk_label_colored(g_context, "Your local image workspace", nk_rgb(139, 151, 171), NK_TEXT_LEFT);

    nk_layout_row_dynamic(g_context, 104, 3);
    draw_metric("LIBRARY ITEMS", count_text, "Indexed in this session");
    draw_metric("ENGINE", "Ready", "C17 shared library");
    draw_metric("INTERFACE", "Nuklear", "Native Win32 + GDI");

    nk_layout_row_dynamic(g_context, 26, 1);
    nk_label(g_context, "Quick actions", NK_TEXT_LEFT);
    nk_layout_row_dynamic(g_context, 38, 2);
    if (nk_button_label(g_context, "Scan local folder") && on_scan)
        on_scan(user_data);
    if (nk_button_label(g_context, "Open Local Library"))
        g_page = PMV_PAGE_LIBRARY;

    nk_layout_row_dynamic(g_context, 26, 1);
    nk_label(g_context, "Recent activity", NK_TEXT_LEFT);
    nk_layout_row_dynamic(g_context, 54, 1);
    nk_group_begin(g_context, "Activity", NK_WINDOW_BORDER);
    nk_layout_row_dynamic(g_context, 22, 1);
    nk_label_colored(g_context, status && status->status_text ? status->status_text : "Application initialized.",
        status && status->scan_succeeded ? nk_rgb(111, 190, 145) : nk_rgb(166, 178, 197), NK_TEXT_LEFT);
    nk_layout_row_dynamic(g_context, 22, 1);
    nk_label(g_context, path, NK_TEXT_LEFT);
    nk_group_end(g_context);
}

static void draw_library(const pmv_desktop_ui_status *status, pmv_desktop_scan_fn on_scan, void *user_data)
{
    char count_text[80];
    (void)snprintf(count_text, sizeof(count_text), "%llu files found",
        (unsigned long long)(status ? status->files_found : 0));

    nk_layout_row_dynamic(g_context, 34, 1);
    nk_label(g_context, "Local Library", NK_TEXT_LEFT);
    nk_layout_row_dynamic(g_context, 22, 1);
    nk_label_colored(g_context, "Browse and index images stored on your computer.", nk_rgb(139, 151, 171), NK_TEXT_LEFT);
    nk_layout_row_dynamic(g_context, 38, 2);
    if (nk_button_label(g_context, "Choose folder and scan") && on_scan)
        on_scan(user_data);
    nk_label(g_context, count_text, NK_TEXT_RIGHT);

    nk_layout_row_dynamic(g_context, 64, 1);
    nk_group_begin(g_context, "Selected folder", NK_WINDOW_BORDER);
    nk_layout_row_dynamic(g_context, 22, 1);
    nk_label(g_context, status && status->library_path ? status->library_path : "Choose a folder to start scanning.",
        NK_TEXT_LEFT);
    nk_layout_row_dynamic(g_context, 22, 1);
    nk_label_colored(g_context, status && status->status_text ? status->status_text : "No scan has been started.",
        status && status->scan_succeeded ? nk_rgb(111, 190, 145) : nk_rgb(166, 178, 197), NK_TEXT_LEFT);
    nk_group_end(g_context);

    nk_layout_row_dynamic(g_context, 26, 1);
    nk_label(g_context, "Image grid", NK_TEXT_LEFT);
    nk_layout_row_dynamic(g_context, 120, 1);
    nk_group_begin(g_context, "LibraryGrid", NK_WINDOW_BORDER);
    nk_layout_row_dynamic(g_context, 26, 1);
    nk_label_colored(g_context, "The thumbnail grid will be connected to the library index in the next UI milestone.",
        nk_rgb(139, 151, 171), NK_TEXT_LEFT);
    nk_group_end(g_context);
}

static void draw_placeholder(const char *title, const char *description)
{
    nk_layout_row_dynamic(g_context, 34, 1);
    nk_label(g_context, title, NK_TEXT_LEFT);
    nk_layout_row_dynamic(g_context, 22, 1);
    nk_label_colored(g_context, description, nk_rgb(139, 151, 171), NK_TEXT_LEFT);
    nk_layout_row_dynamic(g_context, 120, 1);
    nk_group_begin(g_context, "ComingSoon", NK_WINDOW_BORDER);
    nk_layout_row_dynamic(g_context, 28, 1);
    nk_label_colored(g_context, "This workspace is reserved for the native C implementation.",
        nk_rgb(166, 178, 197), NK_TEXT_LEFT);
    nk_group_end(g_context);
}

int pmv_desktop_ui_initialize(HWND window)
{
    RECT client;
    g_window = window;
    g_window_dc = GetDC(window);
    if (!g_window_dc)
        return 0;

    GetClientRect(window, &client);
    g_font = nk_gdifont_create("Segoe UI", 15);
    if (!g_font)
        return 0;

    g_context = nk_gdi_init(g_font, g_window_dc,
        (unsigned int)(client.right - client.left),
        (unsigned int)(client.bottom - client.top));
    if (!g_context)
        return 0;

    nk_style_from_table(g_context, g_theme);
    return 1;
}

void pmv_desktop_ui_begin_input(void)
{
    if (g_context)
        nk_input_begin(g_context);
}

void pmv_desktop_ui_end_input(void)
{
    if (g_context)
        nk_input_end(g_context);
}

void pmv_desktop_ui_handle_event(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (g_context && nk_gdi_handle_event(window, message, wparam, lparam))
        return;
}

void pmv_desktop_ui_render(const pmv_desktop_ui_status *status,
    pmv_desktop_scan_fn on_scan, void *user_data)
{
    RECT client;
    float width;
    float height;

    if (!g_context || !g_window)
        return;

    GetClientRect(g_window, &client);
    width = (float)(client.right - client.left);
    height = (float)(client.bottom - client.top);

    draw_sidebar(height);
    draw_header(width);

    if (nk_begin(g_context, "Workspace", nk_rect(224, 68, width - 224, height - 68),
        NK_WINDOW_NO_SCROLLBAR | NK_WINDOW_BACKGROUND)) {
        nk_layout_row_dynamic(g_context, height - 92, 1);
        if (nk_group_begin(g_context, "WorkspaceContent", NK_WINDOW_NO_SCROLLBAR)) {
            nk_layout_row_dynamic(g_context, 1, 1);
            switch (g_page) {
            case PMV_PAGE_OVERVIEW:
                draw_overview(status, on_scan, user_data);
                break;
            case PMV_PAGE_LIBRARY:
                draw_library(status, on_scan, user_data);
                break;
            case PMV_PAGE_GALLERY:
                draw_placeholder("Gallery", "Provider search and result browsing will be added here.");
                break;
            case PMV_PAGE_DOWNLOADS:
                draw_placeholder("Downloads", "Persistent queue, progress and retry controls will be added here.");
                break;
            case PMV_PAGE_TAGS:
                draw_placeholder("Tags", "Tag management and positive/negative filters will be added here.");
                break;
            case PMV_PAGE_SETTINGS:
                draw_placeholder("Settings", "Application, storage and network settings will be added here.");
                break;
            }
            nk_group_end(g_context);
        }
    }
    nk_end(g_context);

    nk_gdi_render(nk_rgb(18, 21, 28));
}

void pmv_desktop_ui_shutdown(void)
{
    if (g_font) {
        nk_gdifont_del(g_font);
        g_font = NULL;
    }
    if (g_context)
        nk_gdi_shutdown();
    g_context = NULL;
    if (g_window && g_window_dc) {
        ReleaseDC(g_window, g_window_dc);
        g_window_dc = NULL;
    }
    g_window = NULL;
}
