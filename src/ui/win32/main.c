#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>

#include "picturemobver/pmv.h"

#define ID_CHECK_ENGINE 1001
#define ID_EXIT_APP 1002
#define ID_STATUS_LABEL 1003
#define ID_LOG 1004

static HWND g_status;
static HWND g_log;
static pmv_client *g_client;

static void append_log(const wchar_t *message)
{
    int length;
    if (g_log == NULL) return;
    length = GetWindowTextLengthW(g_log);
    SendMessageW(g_log, EM_SETSEL, (WPARAM)length, (LPARAM)length);
    SendMessageW(g_log, EM_REPLACESEL, FALSE, (LPARAM)message);
    SendMessageW(g_log, EM_REPLACESEL, FALSE, (LPARAM)L"\r\n");
}

static void check_engine(void)
{
    pmv_config config;
    pmv_version version;
    pmv_status status;
    wchar_t message[256];

    if (g_client != NULL) {
        pmv_destroy(g_client);
        g_client = NULL;
    }

    pmv_config_init(&config);
    status = pmv_create(&config, &g_client);
    if (status != PMV_OK) {
        (void)swprintf(message, sizeof(message) / sizeof(message[0]),
            L"Engine initialization failed: %hs", pmv_status_string(status));
        SetWindowTextW(g_status, message);
        append_log(message);
        return;
    }

    version = pmv_get_version();
    (void)swprintf(message, sizeof(message) / sizeof(message[0]),
        L"Engine ready — PictureMobver C %u.%u.%u",
        version.major, version.minor, version.patch);
    SetWindowTextW(g_status, message);
    append_log(L"Engine initialization: OK");
    append_log(L"C ABI client creation/destruction: OK");
    append_log(L"Version query: OK");
}

static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void)lparam;

    switch (message) {
    case WM_CREATE:
        CreateWindowExW(0, L"STATIC", L"PICTUREMOBVER",
            WS_CHILD | WS_VISIBLE, 28, 22, 500, 34,
            window, NULL, NULL, NULL);
        CreateWindowExW(0, L"STATIC",
            L"Native Windows desktop host for the PictureMobver C17 engine",
            WS_CHILD | WS_VISIBLE, 28, 58, 620, 24,
            window, NULL, NULL, NULL);
        g_status = CreateWindowExW(0, L"STATIC", L"Initializing engine...",
            WS_CHILD | WS_VISIBLE, 28, 112, 620, 28,
            window, (HMENU)(INT_PTR)ID_STATUS_LABEL, NULL, NULL);
        CreateWindowExW(0, L"BUTTON", L"Check engine",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 28, 158, 150, 34,
            window, (HMENU)(INT_PTR)ID_CHECK_ENGINE, NULL, NULL);
        CreateWindowExW(0, L"BUTTON", L"Exit",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 190, 158, 100, 34,
            window, (HMENU)(INT_PTR)ID_EXIT_APP, NULL, NULL);
        g_log = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY |
            ES_AUTOVSCROLL | WS_VSCROLL,
            28, 218, 620, 250, window,
            (HMENU)(INT_PTR)ID_LOG, NULL, NULL);
        check_engine();
        return 0;

    case WM_COMMAND:
        switch (LOWORD(wparam)) {
        case ID_CHECK_ENGINE:
            check_engine();
            return 0;
        case ID_EXIT_APP:
            DestroyWindow(window);
            return 0;
        }
        break;

    case WM_DESTROY:
        if (g_client != NULL) {
            pmv_destroy(g_client);
            g_client = NULL;
        }
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(window, message, wparam, lparam);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR command_line, int show_command)
{
    WNDCLASSEXW window_class;
    HWND window;
    MSG message;

    (void)previous;
    (void)command_line;

    InitCommonControls();

    ZeroMemory(&window_class, sizeof(window_class));
    window_class.cbSize = sizeof(window_class);
    window_class.lpfnWndProc = window_proc;
    window_class.hInstance = instance;
    window_class.hCursor = LoadCursorW(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    window_class.lpszClassName = L"PictureMobverCDesktopWindow";

    if (!RegisterClassExW(&window_class)) return 1;

    window = CreateWindowExW(0, window_class.lpszClassName,
        L"PictureMobver C",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 700, 560,
        NULL, NULL, instance, NULL);
    if (window == NULL) return 1;

    ShowWindow(window, show_command);
    UpdateWindow(window);

    while (GetMessageW(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    return (int)message.wParam;
}
