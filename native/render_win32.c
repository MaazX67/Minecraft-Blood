/* native/render_win32.c - Win32 framebuffer window for Minecraft Blood.
 * Exposed to Blood via FFI. Windows-only; stubs for Linux link-compat.
 */
#include <stdint.h>
#include <stddef.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>

#ifdef _MSC_VER
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#endif

static HWND g_hwnd = NULL;
static int g_should_close = 0;
static int g_width = 854;
static int g_height = 480;
static uint8_t g_keys[256];

static void mb_ensure_dir(const char* path) {
    CreateDirectoryA(path, NULL);
}

static int mb_file_exists(const char* path) {
    DWORD a = GetFileAttributesA(path);
    return (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY));
}

static void mb_run_hidden(const char* cmd) {
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    char buf[4096];
    strncpy(buf, cmd, sizeof(buf)-1);
    buf[sizeof(buf)-1] = 0;
    if (CreateProcessA(NULL, buf, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 30000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

static LRESULT CALLBACK mb_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CLOSE:
        g_should_close = 1;
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        g_should_close = 1;
        PostQuitMessage(0);
        return 0;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (wp < 256) g_keys[(unsigned)wp] = 1;
        if (wp == VK_ESCAPE) { g_should_close = 1; }
        return 0;
    case WM_KEYUP:
    case WM_SYSKEYUP:
        if (wp < 256) g_keys[(unsigned)wp] = 0;
        return 0;
    case WM_SIZE: {
        RECT rc;
        GetClientRect(hwnd, &rc);
        if (rc.right > 0) g_width = rc.right;
        if (rc.bottom > 0) g_height = rc.bottom;
        return 0;
    }
    default:
        return DefWindowProcA(hwnd, msg, wp, lp);
    }
}

int32_t mb_window_create(int32_t width, int32_t height) {
    g_width = width > 0 ? width : 854;
    g_height = height > 0 ? height : 480;
    g_should_close = 0;
    memset(g_keys, 0, sizeof(g_keys));

    HINSTANCE inst = GetModuleHandleA(NULL);
    WNDCLASSA wc;
    memset(&wc, 0, sizeof(wc));
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
    wc.lpfnWndProc = mb_wndproc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = "MinecraftBloodWindow";
    RegisterClassA(&wc);

    RECT rc = {0, 0, g_width, g_height};
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);
    int win_w = rc.right - rc.left;
    int win_h = rc.bottom - rc.top;

    g_hwnd = CreateWindowExA(
        0, wc.lpszClassName, "Minecraft Blood - Maazstudio",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, win_w, win_h,
        NULL, NULL, inst, NULL);
    if (!g_hwnd) return 0;

    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);
    return 1;
}

int32_t mb_window_poll(void) {
    MSG msg;
    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) { g_should_close = 1; break; }
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return g_should_close ? 0 : 1;
}

void mb_window_present(const uint32_t* pixels, size_t pixels_len, int32_t width, int32_t height) {
    (void)pixels_len;
    if (!g_hwnd || !pixels) return;
    if (width <= 0 || height <= 0) return;
    HDC dc = GetDC(g_hwnd);
    if (!dc) return;
    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height; /* top-down */
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    StretchDIBits(dc, 0, 0, g_width, g_height, 0, 0, width, height, pixels, &bmi, DIB_RGB_COLORS, SRCCOPY);
    ReleaseDC(g_hwnd, dc);
}

void mb_window_close(void) {
    if (g_hwnd) {
        DestroyWindow(g_hwnd);
        g_hwnd = NULL;
    }
    g_should_close = 1;
}

int32_t mb_window_should_close(void) { return g_should_close ? 1 : 0; }
int32_t mb_window_width(void) { return g_width; }
int32_t mb_window_height(void) { return g_height; }
int32_t mb_window_key_down(int32_t vk) { if (vk < 0 || vk >= 256) return 0; return g_keys[vk] ? 1 : 0; }
void mb_window_sleep_ms(int32_t ms) { if (ms > 0) Sleep((DWORD)ms); }
uint64_t mb_time_ms(void) { return (uint64_t)GetTickCount64(); }

#else
/* Non-Windows stubs for link compatibility (Linux CI builds console main). */
int32_t mb_window_create(int32_t width, int32_t height) { (void)width; (void)height; return 0; }
int32_t mb_window_poll(void) { return 0; }
void mb_window_present(const uint32_t* pixels, size_t pixels_len, int32_t width, int32_t height) { (void)pixels; (void)pixels_len; (void)width; (void)height; }
void mb_window_close(void) {}
int32_t mb_window_should_close(void) { return 1; }
int32_t mb_window_width(void) { return 854; }
int32_t mb_window_height(void) { return 480; }
int32_t mb_window_key_down(int32_t vk) { (void)vk; return 0; }
void mb_window_sleep_ms(int32_t ms) { (void)ms; }
uint64_t mb_time_ms(void) { return 0; }
#endif
