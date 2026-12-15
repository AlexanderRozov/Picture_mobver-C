#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <objbase.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "picturemobver/pmv.h"
#include "picturemobver/pmv_library.h"
#include "picturemobver/pmv_thumbnail.h"
#include "desktop_ui.h"

static pmv_client *g_client;
static char g_library_path[1024];
static char g_status_text[256] = "Engine initialized. Choose a local folder to begin.";
static uint64_t g_files_found;
static int g_scan_succeeded;
static pmv_thumbnail_cache *g_thumbnail_cache;
static pmv_desktop_library_item *g_library_items;
static size_t g_library_item_count;
static size_t g_library_item_capacity;
static volatile LONG64 g_thumbnail_failure_count;
static HANDLE g_scan_thread;
static volatile LONG g_scan_active;

static char *duplicate_string(const char *value)
{
    size_t length = strlen(value) + 1;
    char *copy = (char *)malloc(length);
    if (copy)
        memcpy(copy, value, length);
    return copy;
}

static void clear_library_items(void)
{
    size_t i;
    for (i = 0; i < g_library_item_count; ++i) {
        free((void *)g_library_items[i].file_path);
        free((void *)g_library_items[i].thumbnail_path);
    }
    free(g_library_items);
    g_library_items = NULL;
    g_library_item_count = 0;
    g_library_item_capacity = 0;
}

static int on_library_item(void *user_data, const pmv_library_item *item)
{
    char *thumbnail_path;
    size_t required = 0;
    pmv_status status;
    (void)user_data;

    if (!g_thumbnail_cache || !item || !item->full_path)
        return 0;

    status = pmv_thumbnail_cache_get_or_create(g_thumbnail_cache,
        item->full_path, 192, 144, pmv_thumbnail_render_file, NULL,
        NULL, 0, &required, NULL);
    if (status != PMV_OK || !required) {
        InterlockedIncrement64(&g_thumbnail_failure_count);
        return 1;
    }

    thumbnail_path = (char *)malloc(required);
    if (!thumbnail_path)
        return 0;
    status = pmv_thumbnail_cache_get_or_create(g_thumbnail_cache,
        item->full_path, 192, 144, pmv_thumbnail_render_file, NULL,
        thumbnail_path, required, &required, NULL);
    if (status != PMV_OK) {
        free(thumbnail_path);
        InterlockedIncrement64(&g_thumbnail_failure_count);
        return 1;
    }

    if (g_library_item_count == g_library_item_capacity) {
        size_t capacity = g_library_item_capacity ? g_library_item_capacity * 2 : 128;
        pmv_desktop_library_item *items =
            (pmv_desktop_library_item *)realloc(g_library_items,
                capacity * sizeof(*items));
        if (!items) {
            free(thumbnail_path);
            return 0;
        }
        g_library_items = items;
        g_library_item_capacity = capacity;
    }

    g_library_items[g_library_item_count].file_path = duplicate_string(item->full_path);
    g_library_items[g_library_item_count].thumbnail_path = thumbnail_path;
    if (!g_library_items[g_library_item_count].file_path) {
        free(thumbnail_path);
        return 0;
    }
    ++g_library_item_count;
    return 1;
}

static DWORD WINAPI scan_library_worker(LPVOID parameter)
{
    char *path = (char *)parameter;
    pmv_library_scan_options options;
    pmv_status status;
    uint64_t count = 0;

    pmv_library_scan_options_init(&options);
    options.recursive = 1;
    options.include_hidden = 0;
    options.max_depth = 64;

    status = pmv_library_scan_directory(path, &options,
        on_library_item, NULL, NULL, &count);
    g_files_found = count;
    if (status == PMV_OK) {
        g_scan_succeeded = 1;
        (void)snprintf(g_status_text, sizeof(g_status_text),
            "Scanned %llu images; %llu thumbnails ready; %llu failed.",
            (unsigned long long)count,
            (unsigned long long)g_library_item_count,
            (unsigned long long)g_thumbnail_failure_count);
    } else {
        g_scan_succeeded = 0;
        (void)snprintf(g_status_text, sizeof(g_status_text),
            "Scan failed: %s", pmv_status_string(status));
    }

    free(path);
    InterlockedExchange(&g_scan_active, 0);
    return 0;
}

static void scan_local_folder(void *user_data)
{
    BROWSEINFOW browse;
    PIDLIST_ABSOLUTE folder;
    wchar_t selected_path[MAX_PATH];
    int utf8_length;
    char *worker_path;
    (void)user_data;

    if (InterlockedCompareExchange(&g_scan_active, 0, 0))
        return;
    if (!g_thumbnail_cache) {
        (void)snprintf(g_status_text, sizeof(g_status_text),
            "Thumbnail cache initialization failed. Check the temporary folder permissions.");
        g_scan_succeeded = 0;
        return;
    }
    if (g_scan_thread) {
        CloseHandle(g_scan_thread);
        g_scan_thread = NULL;
    }

    ZeroMemory(&browse, sizeof(browse));
    browse.hwndOwner = GetActiveWindow();
    browse.lpszTitle = L"Select a folder containing images";
    browse.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;

    folder = SHBrowseForFolderW(&browse);
    if (!folder)
        return;

    if (!SHGetPathFromIDListW(folder, selected_path)) {
        CoTaskMemFree(folder);
        (void)snprintf(g_status_text, sizeof(g_status_text),
            "Could not read the selected folder path.");
        g_scan_succeeded = 0;
        return;
    }
    CoTaskMemFree(folder);

    utf8_length = WideCharToMultiByte(CP_UTF8, 0, selected_path, -1,
        g_library_path, (int)sizeof(g_library_path), NULL, NULL);
    if (utf8_length <= 0) {
        (void)snprintf(g_status_text, sizeof(g_status_text),
            "Could not convert the folder path to UTF-8.");
        g_scan_succeeded = 0;
        return;
    }

    pmv_desktop_ui_reset_gallery();
    clear_library_items();
    g_files_found = 0;
    InterlockedExchange64(&g_thumbnail_failure_count, 0);
    g_scan_succeeded = 0;
    (void)snprintf(g_status_text, sizeof(g_status_text),
        "Scanning folder and generating thumbnails...");

    worker_path = duplicate_string(g_library_path);
    if (!worker_path) {
        (void)snprintf(g_status_text, sizeof(g_status_text),
            "Could not allocate scan context.");
        return;
    }

    InterlockedExchange(&g_scan_active, 1);
    g_scan_thread = CreateThread(NULL, 0, scan_library_worker,
        worker_path, 0, NULL);
    if (!g_scan_thread) {
        InterlockedExchange(&g_scan_active, 0);
        free(worker_path);
        (void)snprintf(g_status_text, sizeof(g_status_text),
            "Could not start the library scan worker.");
    }
}

static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_ERASEBKGND:
        return 1;
    case WM_DESTROY:
        if (g_scan_thread) {
            (void)WaitForSingleObject(g_scan_thread, INFINITE);
            CloseHandle(g_scan_thread);
            g_scan_thread = NULL;
        }
        pmv_desktop_ui_shutdown();
        clear_library_items();
        if (g_thumbnail_cache) {
            pmv_thumbnail_cache_close(g_thumbnail_cache);
            g_thumbnail_cache = NULL;
        }
        if (g_client) {
            pmv_destroy(g_client);
            g_client = NULL;
        }
        PostQuitMessage(0);
        return 0;
    default:
        if (pmv_desktop_ui_handle_event(window, message, wparam, lparam))
            return 0;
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

    {
        char temp_path[MAX_PATH];
        char cache_root[MAX_PATH];
        char thumbnail_root[MAX_PATH];
        char database_path[MAX_PATH];
        DWORD temp_length = GetTempPathA((DWORD)sizeof(temp_path), temp_path);
        if (temp_length > 0 && temp_length < sizeof(temp_path)) {
            DWORD attributes;
            (void)snprintf(cache_root, sizeof(cache_root), "%sPictureMobverC", temp_path);
            (void)snprintf(thumbnail_root, sizeof(thumbnail_root), "%s\\thumbnails", cache_root);
            (void)snprintf(database_path, sizeof(database_path), "%s\\library-cache.sqlite", cache_root);
            if (!CreateDirectoryA(cache_root, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
                (void)snprintf(g_status_text, sizeof(g_status_text),
                    "Cannot create thumbnail cache directory (error %lu).", (unsigned long)GetLastError());
            } else if (!CreateDirectoryA(thumbnail_root, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
                (void)snprintf(g_status_text, sizeof(g_status_text),
                    "Cannot create thumbnail directory (error %lu).", (unsigned long)GetLastError());
            } else {
                attributes = GetFileAttributesA(thumbnail_root);
                if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY)) {
                    (void)snprintf(g_status_text, sizeof(g_status_text),
                        "Thumbnail cache path is not a directory.");
                } else if (pmv_thumbnail_cache_open(database_path, thumbnail_root,
                    512ULL * 1024ULL * 1024ULL, &g_thumbnail_cache) != PMV_OK) {
                    (void)snprintf(g_status_text, sizeof(g_status_text),
                        "Cannot initialize the thumbnail cache database.");
                }
            }
        } else {
            (void)snprintf(g_status_text, sizeof(g_status_text),
                "Cannot resolve the Windows temporary directory.");
        }
    }

    pmv_config_init(&config);
    status = pmv_create(&config, &g_client);
    if (status != PMV_OK) {
        (void)snprintf(g_status_text, sizeof(g_status_text),
            "Engine initialization failed: %s", pmv_status_string(status));
    }

    if (!pmv_desktop_ui_initialize(window)) {
        if (g_client) {
            pmv_destroy(g_client);
            g_client = NULL;
        }
        if (g_thumbnail_cache) {
            pmv_thumbnail_cache_close(g_thumbnail_cache);
            g_thumbnail_cache = NULL;
        }
        DestroyWindow(window);
        return 1;
    }

    ShowWindow(window, show_command);
    UpdateWindow(window);

    ZeroMemory(&ui_status, sizeof(ui_status));
    ui_status.status_text = g_status_text;

    while (1) {
        pmv_desktop_ui_begin_input();
        while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT)
                goto shutdown;
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }

        pmv_desktop_ui_end_input();
        ui_status.library_path = g_library_path[0] ? g_library_path : NULL;
        {
            int scanning = InterlockedCompareExchange(&g_scan_active, 0, 0) != 0;
            ui_status.status_text = scanning ? "Scanning folder and generating thumbnails..." : g_status_text;
            ui_status.files_found = scanning ? 0 : g_files_found;
            ui_status.scan_succeeded = scanning ? 0 : g_scan_succeeded;
            ui_status.library_items = scanning ? NULL : g_library_items;
            ui_status.library_item_count = scanning ? 0 : g_library_item_count;
        }
        if (g_scan_thread && WaitForSingleObject(g_scan_thread, 0) == WAIT_OBJECT_0) {
            CloseHandle(g_scan_thread);
            g_scan_thread = NULL;
        }
        pmv_desktop_ui_render(&ui_status, scan_local_folder, NULL);
        Sleep(16);
    }

shutdown:
    return (int)message.wParam;
}
