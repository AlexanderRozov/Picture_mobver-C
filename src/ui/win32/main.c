#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <objbase.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "picturemobver/pmv.h"
#include "picturemobver/pmv_library.h"
#include "desktop_ui.h"

static pmv_client *g_client;
static char g_library_path[1024];
static char g_status_text[256] = "Engine initialized. Choose a local folder to begin.";
static uint64_t g_files_found;
static int g_scan_succeeded;

static int on_library_item(void *user_data, const pmv_library_item *item)
{
    uint64_t *count = (uint64_t *)user_data;
    (void)item;
    ++(*count);
    return 1;
}

static void scan_local_folder(void *user_data)
{
    BROWSEINFOW browse;
    PIDLIST_ABSOLUTE folder;
    wchar_t selected_path[MAX_PATH];
    int utf8_length;
    pmv_library_scan_options options;
    pmv_status status;
    uint64_t count = 0;

    (void)user_data;
    ZeroMemory(&browse, sizeof(browse));
    browse.hwndOwner = GetActiveWindow();
    browse.lpszTitle = L"Select a folder containing images";
    browse.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;

    folder = SHBrowseForFolderW(&browse);
    if (!folder)
        return;

    if (!SHGetPathFromIDListW(folder, selected_path)) {
        CoTaskMemFree(folder);
        (void)snprintf(g_status_text, sizeof(g_status_text), "Could not read the selected folder path.");
        g_scan_succeeded = 0;
        return;
    }
    CoTaskMemFree(folder);

    utf8_length = WideCharToMultiByte(CP_UTF8, 0, selected_path, -1,
        g_library_path, (int)sizeof(g_library_path), NULL, NULL);
    if (utf8_length <= 0) {
        (void)snprintf(g_status_text, sizeof(g_status_text), "Could not convert the folder path to UTF-8.");
        g_scan_succeeded = 0;
        return;
    }

    pmv_library_scan_options_init(&options);
    options.recursive = 1;
    options.include_hidden = 0;
    options.max_depth = 64;

    status = pmv_library_scan_directory(g_library_path, &options,
        on_library_item, NULL, &count, &g_files_found);
    if (status == PMV_OK) {
        g_files_found = count;
        g_scan_succeeded = 1;
        (void)snprintf(g_status_text, sizeof(g_status_text),
            "Scan completed successfully. Found %llu image files.",
            (unsigned long long)count);
    } else {
        g_files_found = count;
        g_scan_succeeded = 0;
        (void)snprintf(g_status_text, sizeof(g_status_text),
            "Scan failed: %s", pmv_status_string(status));
    }
}

static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_SIZE:
        InvalidateRect(window, NULL, FALSE);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT paint;
        BeginPaint(window, &paint);
        EndPaint(window, &paint);
        return 0;
    }
    case WM_DESTROY:
        pmv_desktop_ui_shutdown();
        if (g_client) {
            pmv_destroy(g_client);
            g_client = NULL;
        }
        PostQuitMessage(0);
        return 0;
    default:
        pmv_desktop_ui_handle_event(window, message, wparam, lparam);
        break;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR command_line, int show_command)
{
    WNDCLASSEXW window_class;
    HWND window;
    MSG message;
    pmv_config config;
    pmv_status status;
    pmv_desktop_ui_status ui_status;

    (void)previous;
    (void)command_line;
    ZeroMemory(&window_class, sizeof(window_class));
    window_class.cbSize = sizeof(window_class);
    window_class.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    window_class.lpfnWndProc = window_proc;
    window_class.hInstance = instance;
    window_class.hCursor = LoadCursorW(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    window_class.lpszClassName = L"PictureMobverNuklearWindow";

    if (!RegisterClassExW(&window_class))
        return 1;

    window = CreateWindowExW(0, window_class.lpszClassName,
        L"PictureMobver",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 1280, 820,
        NULL, NULL, instance, NULL);
    if (!window)
        return 1;

    pmv_config_init(&config);
    status = pmv_create(&config, &g_client);
    if (status != PMV_OK) {
        (void)snprintf(g_status_text, sizeof(g_status_text),
            "Engine initialization failed: %s", pmv_status_string(status));
    }

    if (!pmv_desktop_ui_initialize(window)) {
        if (g_client)
            pmv_destroy(g_client);
        DestroyWindow(window);
        return 1;
    }

    ShowWindow(window, show_command);
    UpdateWindow(window);

    ZeroMemory(&ui_status, sizeof(ui_status));
    ui_status.status_text = g_status_text;

    while (1) {
        while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT)
                goto shutdown;
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }

        ui_status.library_path = g_library_path[0] ? g_library_path : NULL;
        ui_status.status_text = g_status_text;
        ui_status.files_found = g_files_found;
        ui_status.scan_succeeded = g_scan_succeeded;
        pmv_desktop_ui_render(&ui_status, scan_local_folder, NULL);
        Sleep(16);
    }

shutdown:
    return (int)message.wParam;
}
