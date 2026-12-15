#define WIN32_LEAN_AND_MEAN
#define NK_INCLUDE_FIXED_TYPES
#define NK_INCLUDE_STANDARD_IO
#define NK_INCLUDE_STANDARD_VARARGS
#define NK_INCLUDE_DEFAULT_ALLOCATOR
#define NK_INCLUDE_VERTEX_BUFFER_OUTPUT
#define NK_INCLUDE_FONT_BAKING
#define NK_INCLUDE_DEFAULT_FONT
#define NK_IMPLEMENTATION

#include <windows.h>
#include <GL/gl.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable: 5054)
#endif
#include "nuklear.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif
#include "desktop_ui.h"
#include "library_gallery.h"

typedef enum pmv_desktop_page {
    PMV_PAGE_OVERVIEW = 0,
    PMV_PAGE_LIBRARY,
    PMV_PAGE_GALLERY,
    PMV_PAGE_DOWNLOADS,
    PMV_PAGE_TAGS,
    PMV_PAGE_SETTINGS
} pmv_desktop_page;

typedef struct pmv_vertex {
    float position[2];
    float uv[2];
    nk_byte color[4];
} pmv_vertex;

static struct nk_context g_context_storage;
static struct nk_context *g_context;
static struct nk_font_atlas g_font_atlas;
static struct nk_buffer g_commands;
static struct nk_buffer g_vertices;
static struct nk_buffer g_elements;
static struct nk_draw_null_texture g_null_texture;
static HGLRC g_gl_context;
static HDC g_window_dc;
static HWND g_window;
static GLuint g_font_texture;
static int g_atlas_initialized;
static pmv_desktop_page g_page = PMV_PAGE_OVERVIEW;
static int g_selected_library_item = -1;

static const struct nk_draw_vertex_layout_element g_vertex_layout[] = {
    { NK_VERTEX_POSITION, NK_FORMAT_FLOAT, NK_OFFSETOF(pmv_vertex, position) },
    { NK_VERTEX_TEXCOORD, NK_FORMAT_FLOAT, NK_OFFSETOF(pmv_vertex, uv) },
    { NK_VERTEX_COLOR, NK_FORMAT_R8G8B8A8, NK_OFFSETOF(pmv_vertex, color) },
    { NK_VERTEX_LAYOUT_END }
};

static const struct nk_color g_theme[NK_COLOR_COUNT] = {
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
        ((nk_flags)NK_WINDOW_NO_SCROLLBAR | (nk_flags)NK_WINDOW_BACKGROUND))) {
        nk_layout_row_dynamic(g_context, 38, 1);
        nk_label(g_context, "PICTUREMOBVER", NK_TEXT_LEFT);
        nk_layout_row_dynamic(g_context, 22, 1);
        nk_label_colored(g_context, "C17 DESKTOP", NK_TEXT_LEFT, nk_rgb(120, 169, 230));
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
        nk_label_colored(g_context, "Native UI  |  Nuklear", NK_TEXT_LEFT, nk_rgb(130, 143, 164));
    }
    nk_end(g_context);
}

static void draw_header(float width)
{
    if (nk_begin(g_context, "TopBar", nk_rect(224, 0, width - 224, 68),
        ((nk_flags)NK_WINDOW_NO_SCROLLBAR | (nk_flags)NK_WINDOW_BACKGROUND))) {
        nk_layout_row_dynamic(g_context, 28, 1);
        nk_label(g_context, "PictureMobver", NK_TEXT_LEFT);
        nk_layout_row_dynamic(g_context, 20, 1);
        nk_label_colored(g_context, "Native Windows desktop application", NK_TEXT_LEFT, nk_rgb(139, 151, 171));
    }
    nk_end(g_context);
}

static void draw_metric(const char *title, const char *value, const char *description)
{
    if (nk_group_begin(g_context, title, (nk_flags)NK_WINDOW_BORDER)) {
        nk_layout_row_dynamic(g_context, 22, 1);
        nk_label_colored(g_context, title, NK_TEXT_LEFT, nk_rgb(145, 160, 184));
        nk_layout_row_dynamic(g_context, 34, 1);
        nk_label(g_context, value, NK_TEXT_LEFT);
        nk_layout_row_dynamic(g_context, 20, 1);
        nk_label_colored(g_context, description, NK_TEXT_LEFT, nk_rgb(125, 139, 159));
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
    nk_label_colored(g_context, "Your local image workspace", NK_TEXT_LEFT, nk_rgb(139, 151, 171));

    nk_layout_row_dynamic(g_context, 104, 3);
    draw_metric("LIBRARY ITEMS", count_text, "Indexed in this session");
    draw_metric("ENGINE", "Ready", "C17 shared library");
    draw_metric("INTERFACE", "Nuklear", "Native Win32 + OpenGL");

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
    nk_group_begin(g_context, "Activity", (nk_flags)NK_WINDOW_BORDER);
    nk_layout_row_dynamic(g_context, 22, 1);
    nk_label_colored(g_context, status && status->status_text ? status->status_text : "Application initialized.", NK_TEXT_LEFT, status && status->scan_succeeded ? nk_rgb(111, 190, 145) : nk_rgb(166, 178, 197));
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
    nk_label_colored(g_context, "Browse and view images stored on your computer.",
        NK_TEXT_LEFT, nk_rgb(139, 151, 171));
    nk_layout_row_dynamic(g_context, 38, 2);
    if (nk_button_label(g_context, "Choose folder and scan") && on_scan) {
        on_scan(user_data);
        return;
    }
    nk_label(g_context, count_text, NK_TEXT_RIGHT);

    nk_layout_row_dynamic(g_context, 46, 1);
    nk_group_begin(g_context, "SelectedFolder", (nk_flags)NK_WINDOW_BORDER);
    nk_layout_row_dynamic(g_context, 22, 1);
    nk_label(g_context, status && status->library_path ? status->library_path :
        "Choose a folder to start scanning.", NK_TEXT_LEFT);
    nk_layout_row_dynamic(g_context, 22, 1);
    nk_label_colored(g_context,
        status && status->status_text ? status->status_text : "No scan has been started.",
        NK_TEXT_LEFT, status && status->scan_succeeded ?
        nk_rgb(111, 190, 145) : nk_rgb(166, 178, 197));
    nk_group_end(g_context);

    pmv_library_gallery_draw(g_context,
        status ? (const pmv_desktop_library_item *)status->library_items : NULL,
        status ? status->library_item_count : 0,
        &g_selected_library_item);
}

static void draw_placeholder(const char *title, const char *description)
{
    nk_layout_row_dynamic(g_context, 34, 1);
    nk_label(g_context, title, NK_TEXT_LEFT);
    nk_layout_row_dynamic(g_context, 22, 1);
    nk_label_colored(g_context, description, NK_TEXT_LEFT, nk_rgb(139, 151, 171));
    nk_layout_row_dynamic(g_context, 120, 1);
    nk_group_begin(g_context, "ComingSoon", (nk_flags)NK_WINDOW_BORDER);
    nk_layout_row_dynamic(g_context, 28, 1);
    nk_label_colored(g_context, "This workspace is reserved for the native C implementation.", NK_TEXT_LEFT, nk_rgb(166, 178, 197));
    nk_group_end(g_context);
}

static int initialize_opengl(HWND window)
{
    PIXELFORMATDESCRIPTOR format;
    int pixel_format;

    g_window_dc = GetDC(window);
    if (!g_window_dc)
        return 0;

    ZeroMemory(&format, sizeof(format));
    format.nSize = sizeof(format);
    format.nVersion = 1;
    format.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    format.iPixelType = PFD_TYPE_RGBA;
    format.cColorBits = 32;
    format.cAlphaBits = 8;
    format.cDepthBits = 0;
    format.iLayerType = PFD_MAIN_PLANE;

    pixel_format = ChoosePixelFormat(g_window_dc, &format);
    if (!pixel_format || !SetPixelFormat(g_window_dc, pixel_format, &format)) {
        ReleaseDC(window, g_window_dc);
        g_window_dc = NULL;
        return 0;
    }

    g_gl_context = wglCreateContext(g_window_dc);
    if (!g_gl_context || !wglMakeCurrent(g_window_dc, g_gl_context)) {
        if (g_gl_context) {
            wglDeleteContext(g_gl_context);
            g_gl_context = NULL;
        }
        ReleaseDC(window, g_window_dc);
        g_window_dc = NULL;
        return 0;
    }

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    return 1;
}

int pmv_desktop_ui_initialize(HWND window)
{
    const void *image;
    int width;
    int height;
    struct nk_font *font;
    g_window = window;
    if (!initialize_opengl(window))
        return 0;

    g_context = &g_context_storage;
    nk_init_default(g_context, NULL);

    nk_font_atlas_init_default(&g_font_atlas);
    g_atlas_initialized = 1;
    nk_font_atlas_begin(&g_font_atlas);
    font = nk_font_atlas_add_from_file(&g_font_atlas, "C:\\Windows\\Fonts\\segoeui.ttf", 15.0f, NULL);
    if (!font)
        font = nk_font_atlas_add_default(&g_font_atlas, 15.0f, NULL);
    if (!font) {
        pmv_desktop_ui_shutdown();
        return 0;
    }

    image = nk_font_atlas_bake(&g_font_atlas, &width, &height, NK_FONT_ATLAS_RGBA32);
    if (!image || width <= 0 || height <= 0) {
        pmv_desktop_ui_shutdown();
        return 0;
    }

    glGenTextures(1, &g_font_texture);
    glBindTexture(GL_TEXTURE_2D, g_font_texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image);
    nk_font_atlas_end(&g_font_atlas, nk_handle_id((int)g_font_texture), &g_null_texture);
    nk_style_set_font(g_context, &font->handle);

    nk_buffer_init_default(&g_commands);
    nk_buffer_init_default(&g_vertices);
    nk_buffer_init_default(&g_elements);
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

static void input_key(WPARAM key, int down)
{
    enum nk_keys nk_key;
    int mapped = 1;

    switch (key) {
    case VK_SHIFT: nk_key = NK_KEY_SHIFT; break;
    case VK_CONTROL: nk_key = NK_KEY_CTRL; break;
    case VK_DELETE: nk_key = NK_KEY_DEL; break;
    case VK_RETURN: nk_key = NK_KEY_ENTER; break;
    case VK_TAB: nk_key = NK_KEY_TAB; break;
    case VK_BACK: nk_key = NK_KEY_BACKSPACE; break;
    case VK_HOME: nk_key = NK_KEY_TEXT_START; break;
    case VK_END: nk_key = NK_KEY_TEXT_END; break;
    case VK_LEFT: nk_key = NK_KEY_LEFT; break;
    case VK_RIGHT: nk_key = NK_KEY_RIGHT; break;
    case VK_UP: nk_key = NK_KEY_UP; break;
    case VK_DOWN: nk_key = NK_KEY_DOWN; break;
    case VK_PRIOR: nk_key = NK_KEY_SCROLL_UP; break;
    case VK_NEXT: nk_key = NK_KEY_SCROLL_DOWN; break;
    case 'C': nk_key = NK_KEY_COPY; mapped = (GetKeyState(VK_CONTROL) & 0x8000) != 0; break;
    case 'V': nk_key = NK_KEY_PASTE; mapped = (GetKeyState(VK_CONTROL) & 0x8000) != 0; break;
    case 'X': nk_key = NK_KEY_CUT; mapped = (GetKeyState(VK_CONTROL) & 0x8000) != 0; break;
    case 'Z': nk_key = NK_KEY_TEXT_UNDO; mapped = (GetKeyState(VK_CONTROL) & 0x8000) != 0; break;
    case 'R': nk_key = NK_KEY_TEXT_REDO; mapped = (GetKeyState(VK_CONTROL) & 0x8000) != 0; break;
    case 'A': nk_key = NK_KEY_TEXT_SELECT_ALL; mapped = (GetKeyState(VK_CONTROL) & 0x8000) != 0; break;
    default: mapped = 0; nk_key = NK_KEY_NONE; break;
    }

    if (mapped)
        nk_input_key(g_context, nk_key, down);
}

int pmv_desktop_ui_handle_event(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void)window;
    if (!g_context)
        return 0;

    switch (message) {
    case WM_MOUSEMOVE:
        nk_input_motion(g_context, (short)LOWORD(lparam), (short)HIWORD(lparam));
        return 1;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
        nk_input_button(g_context, NK_BUTTON_LEFT, (short)LOWORD(lparam),
            (short)HIWORD(lparam), message == WM_LBUTTONDOWN);
        return 1;
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
        nk_input_button(g_context, NK_BUTTON_RIGHT, (short)LOWORD(lparam),
            (short)HIWORD(lparam), message == WM_RBUTTONDOWN);
        return 1;
    case WM_MBUTTONDOWN:
    case WM_MBUTTONUP:
        nk_input_button(g_context, NK_BUTTON_MIDDLE, (short)LOWORD(lparam),
            (short)HIWORD(lparam), message == WM_MBUTTONDOWN);
        return 1;
    case WM_MOUSEWHEEL:
        nk_input_scroll(g_context, nk_vec2(0.0f, (float)GET_WHEEL_DELTA_WPARAM(wparam) / (float)WHEEL_DELTA));
        return 1;
    case WM_KEYDOWN:
    case WM_KEYUP:
        input_key(wparam, message == WM_KEYDOWN);
        return 1;
    case WM_CHAR:
        if (wparam >= 32)
            nk_input_unicode(g_context, (nk_rune)wparam);
        return 1;
    case WM_ERASEBKGND:
        return 1;
    default:
        return 0;
    }
}

static void render_draw_commands(int width, int height)
{
    struct nk_convert_config config;
    const struct nk_draw_command *command;
    const nk_draw_index *offset;
    static const struct nk_convert_config default_config = {
        .vertex_layout = g_vertex_layout,
        .vertex_size = sizeof(pmv_vertex),
        .vertex_alignment = NK_ALIGNOF(pmv_vertex),
        .tex_null = { 0 },
        .circle_segment_count = 22,
        .curve_segment_count = 22,
        .arc_segment_count = 22,
        .global_alpha = 1.0f,
        .shape_AA = NK_ANTI_ALIASING_ON,
        .line_AA = NK_ANTI_ALIASING_ON
    };

    config = default_config;
    config.tex_null = g_null_texture;
    nk_buffer_clear(&g_commands);
    nk_buffer_clear(&g_vertices);
    nk_buffer_clear(&g_elements);
    if (nk_convert(g_context, &g_commands, &g_vertices, &g_elements, &config) != NK_CONVERT_SUCCESS)
        return;

    glViewport(0, 0, width, height);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0.0, (double)width, (double)height, 0.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(2, GL_FLOAT, sizeof(pmv_vertex),
        (const char *)nk_buffer_memory(&g_vertices) + offsetof(pmv_vertex, position));
    glTexCoordPointer(2, GL_FLOAT, sizeof(pmv_vertex),
        (const char *)nk_buffer_memory(&g_vertices) + offsetof(pmv_vertex, uv));
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(pmv_vertex),
        (const char *)nk_buffer_memory(&g_vertices) + offsetof(pmv_vertex, color));

    offset = (const nk_draw_index *)nk_buffer_memory(&g_elements);
    nk_draw_foreach(command, g_context, &g_commands) {
        if (!command->elem_count)
            continue;
        glBindTexture(GL_TEXTURE_2D, (GLuint)command->texture.id);
        glEnable(GL_SCISSOR_TEST);
        glScissor((GLint)command->clip_rect.x,
            height - (GLint)(command->clip_rect.y + command->clip_rect.h),
            (GLsizei)command->clip_rect.w, (GLsizei)command->clip_rect.h);
        glDrawElements(GL_TRIANGLES, (GLsizei)command->elem_count,
            GL_UNSIGNED_SHORT, offset);
        offset += command->elem_count;
    }
    glDisable(GL_SCISSOR_TEST);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void pmv_desktop_ui_render(const pmv_desktop_ui_status *status,
    pmv_desktop_scan_fn on_scan, void *user_data)
{
    RECT client;
    float width;
    float height;
    if (!g_context || !g_window || !g_gl_context)
        return;

    GetClientRect(g_window, &client);
    width = (float)(client.right - client.left);
    height = (float)(client.bottom - client.top);
    if (width <= 0.0f || height <= 0.0f)
        return;

    draw_sidebar(height);
    draw_header(width);

    if (nk_begin(g_context, "Workspace", nk_rect(224, 68, width - 224, height - 68),
        ((nk_flags)NK_WINDOW_NO_SCROLLBAR | (nk_flags)NK_WINDOW_BACKGROUND))) {
        nk_layout_row_dynamic(g_context, height - 92, 1);
        if (nk_group_begin(g_context, "WorkspaceContent", (nk_flags)NK_WINDOW_NO_SCROLLBAR)) {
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

    glClearColor(18.0f / 255.0f, 21.0f / 255.0f, 28.0f / 255.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    render_draw_commands((int)width, (int)height);
    SwapBuffers(g_window_dc);
    nk_clear(g_context);
}

void pmv_desktop_ui_reset_gallery(void)
{
    pmv_library_gallery_reset();
    g_selected_library_item = -1;
}

void pmv_desktop_ui_shutdown(void)
{
    pmv_library_gallery_reset();
    if (g_context) {
        nk_free(g_context);
        g_context = NULL;
    }
    if (g_atlas_initialized) {
        nk_font_atlas_clear(&g_font_atlas);
        g_atlas_initialized = 0;
    }
    nk_buffer_free(&g_commands);
    nk_buffer_free(&g_vertices);
    nk_buffer_free(&g_elements);
    if (g_font_texture) {
        glDeleteTextures(1, &g_font_texture);
        g_font_texture = 0;
    }
    if (g_gl_context) {
        wglMakeCurrent(NULL, NULL);
        wglDeleteContext(g_gl_context);
        g_gl_context = NULL;
    }
    if (g_window && g_window_dc) {
        ReleaseDC(g_window, g_window_dc);
        g_window_dc = NULL;
    }
    g_window = NULL;
}
