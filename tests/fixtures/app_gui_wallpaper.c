/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The desktop's wallpaper set as Paint sets it (ADR-254): a 4x2 bitmap file
 * written to C:, blue at its top left and red elsewhere; the Desktop key's
 * TileWallpaper "1", then SPI_SETDESKWALLPAPER with SPIF_UPDATEINIFILE and
 * SPIF_SENDWININICHANGE. The screen's pixels where no window is show the
 * tiles, then the picture centred once TileWallpaper is "0", then the
 * desktop's colour once a missing file takes it away, answering FALSE with
 * ERROR_FILE_NOT_FOUND, and "" takes it away again (Q100WALL miss); with no
 * TileWallpaper at all, the picture tiles (Q100WALL). The
 * program's hidden window is told each change made with both flags, lParam
 * "Desktop", and none made with SPIF_SENDWININICHANGE alone (Q100WALL send);
 * the path is kept in the Desktop key and in WIN.INI's [Desktop] with the
 * tiling (Q100WINI paint1, paint0). PaintDesktop into a window lays the
 * tiles too, only where its DC draws. It reports through its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned int style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    void *hdc;
    int fErase;
    RECT rcPaint;
    int fRestore;
    int fIncUpdate;
    unsigned char rgbReserved[32];
} PAINTSTRUCT;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned long __stdcall GetProfileStringA(const char *lpAppName,
                                                               const char *lpKeyName,
                                                               const char *lpDefault,
                                                               char *lpReturnedString,
                                                               unsigned long nSize);
__declspec(dllimport) long __stdcall RegCreateKeyA(void *hKey, const char *lpSubKey,
                                                  void **phkResult);
__declspec(dllimport) long __stdcall RegDeleteValueA(void *hKey, const char *lpValueName);
__declspec(dllimport) long __stdcall RegSetValueExA(void *hKey, const char *lpValueName,
                                                   unsigned long Reserved, unsigned long dwType,
                                                   const unsigned char *lpData,
                                                   unsigned long cbData);
__declspec(dllimport) long __stdcall RegQueryValueExA(void *hKey, const char *lpValueName,
                                                     unsigned long *lpReserved,
                                                     unsigned long *lpType, unsigned char *lpData,
                                                     unsigned long *lpcbData);
__declspec(dllimport) long __stdcall RegCloseKey(void *hKey);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction,
                                                          unsigned int uiParam, void *pvParam,
                                                          unsigned int fWinIni);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall InvalidateRect(void *hWnd, const RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall PaintDesktop(void *hdc);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) int __stdcall ExcludeClipRect(void *hdc, int nLeftRect, int nTopRect,
                                                    int nRightRect, int nBottomRect);

#define GENERIC_WRITE 0x40000000UL
#define ERROR_FILE_NOT_FOUND 2UL
#define CREATE_ALWAYS 2UL
#define INVALID_HANDLE_VALUE ((void *) -1)
#define HKEY_CURRENT_USER ((void *) 0x80000001UL)
#define REG_SZ 1UL
#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define WM_PAINT 0x000FU
#define WM_SETTINGCHANGE 0x001AU
#define SPI_SETDESKWALLPAPER 20U
#define SPIF_UPDATEINIFILE 0x0001U
#define SPIF_SENDWININICHANGE 0x0002U
#define RGB(r, g, b) ((unsigned long) (r) | ((unsigned long) (g) << 8) | ((unsigned long) (b) << 16))
#define BLUE RGB(0, 0, 0xFF)
#define RED RGB(0xFF, 0, 0)
#define TEAL RGB(0, 0x80, 0x80)
#define GREEN RGB(0, 0xFF, 0)

#define PATH "C:\\WALL.BMP"

static unsigned long checks;
static int told;
static int desktop_painting;
static int desktop_painted;

/*
 * The file: BITMAPFILEHEADER, BITMAPINFOHEADER (4x2, 24 bits, BI_RGB) and
 * two rows of 12 bytes, the bottom one first: the top row's first pixel is
 * blue, every other red.
 */
/* clang-format off: one line per header, one per row. */
static const unsigned char wall[] = {
    'B', 'M', 78, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0,
    40, 0, 0, 0, 4, 0, 0, 0, 2, 0, 0, 0, 1, 0, 24, 0, 0, 0, 0, 0, 24, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0xFF, 0, 0, 0xFF, 0, 0, 0xFF, 0, 0, 0xFF,
    0xFF, 0, 0, 0, 0, 0xFF, 0, 0, 0xFF, 0, 0, 0xFF,
};
/* clang-format on */

static int same(const char *one, const char *other)
{
    while (*one != 0 && *one == *other) {
        one++;
        other++;
    }

    return *one == *other;
}

static long __stdcall window_proc(void *window, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_SETTINGCHANGE && wparam == SPI_SETDESKWALLPAPER && lparam != 0 &&
        same((const char *) lparam, "Desktop")) {
        told++;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

/* A window whose paint lays the desktop under it, as SHELL.EXE's desktop list does. */
static long __stdcall over_proc(void *window, unsigned int message, unsigned int wparam,
                                long lparam)
{
    if (message == WM_PAINT && desktop_painting) {
        PAINTSTRUCT paint;
        void *dc = BeginPaint(window, &paint);

        if (dc != 0 && PaintDesktop(dc)) {
            desktop_painted++;
        }
        EndPaint(window, &paint);
        return 0;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static int write_wall(void)
{
    unsigned long written = 0;
    void *file = CreateFileA(PATH, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    WriteFile(file, wall, sizeof(wall), &written, 0);
    CloseHandle(file);

    return written == sizeof(wall);
}

/* TileWallpaper set to @p tiled, or taken away for NULL. */
static void tile(const char *tiled)
{
    void *key;

    if (RegCreateKeyA(HKEY_CURRENT_USER, "Control Panel\\Desktop", &key) == 0) {
        if (tiled != 0) {
            RegSetValueExA(key, "TileWallpaper", 0, REG_SZ, (const unsigned char *) tiled, 2);
        } else {
            RegDeleteValueA(key, "TileWallpaper");
        }
        RegCloseKey(key);
    }
}

static int kept(const char *path)
{
    char value[64];
    unsigned long size = sizeof(value);
    unsigned long type = 0;
    void *key;
    long found;
    int index = 0;

    if (RegCreateKeyA(HKEY_CURRENT_USER, "Control Panel\\Desktop", &key) != 0) {
        return 0;
    }
    found = RegQueryValueExA(key, "Wallpaper", 0, &type, (unsigned char *) value, &size);
    RegCloseKey(key);
    if (found != 0 || type != REG_SZ) {
        return 0;
    }
    while (path[index] != 0 && value[index] == path[index]) {
        index++;
    }

    return path[index] == 0 && value[index] == 0;
}

/* WIN.INI's [Desktop] as SPIF_UPDATEINIFILE wrote it. */
static int in_win_ini(const char *path, const char *tiled)
{
    char value[64];

    GetProfileStringA("Desktop", "Wallpaper", "", value, sizeof(value));
    if (!same(value, path)) {
        return 0;
    }
    GetProfileStringA("Desktop", "TileWallpaper", "", value, sizeof(value));

    return same(value, tiled);
}

static int set(const char *path)
{
    return SystemParametersInfoA(SPI_SETDESKWALLPAPER, 0, (void *) path,
                                 SPIF_UPDATEINIFILE | SPIF_SENDWININICHANGE);
}

static void fill_green(void *over)
{
    static const RECT whole = {0, 0, 40, 20};
    void *green = CreateSolidBrush(GREEN);
    void *dc = GetDC(over);

    FillRect(dc, &whole, green);
    ReleaseDC(over, dc);
    DeleteObject(green);
}

/*
 * A green 40x20 window at (100,100) over the tiles, blue where both x is a
 * multiple of 4 and y of 2 and red elsewhere: a paint owing its two far
 * corners, then a DC with the middle excluded, each with PaintDesktop.
 */
static void paint_over(void *screen, void *instance)
{
    static const RECT first = {0, 0, 8, 10};
    static const RECT second = {32, 10, 40, 20};
    void *over = CreateWindowExA(0, "Over", "Over", WS_POPUP | WS_VISIBLE, 100, 100, 40, 20, 0,
                                 0, instance, 0);
    void *dc;

    if (over == 0) {
        return;
    }
    UpdateWindow(over);
    fill_green(over);
    desktop_painting = 1;
    InvalidateRect(over, &first, 0);
    InvalidateRect(over, &second, 0);
    UpdateWindow(over);
    desktop_painting = 0;
    if (desktop_painted == 1 && GetPixel(screen, 100, 100) == BLUE &&
        GetPixel(screen, 101, 100) == RED && GetPixel(screen, 132, 110) == BLUE &&
        GetPixel(screen, 120, 104) == GREEN && GetPixel(screen, 110, 110) == GREEN) {
        checks |= APP_GUI_WALL_PAINTED;
    }

    fill_green(over);
    dc = GetDC(over);
    ExcludeClipRect(dc, 8, 0, 32, 20);
    if (PaintDesktop(dc) && GetPixel(screen, 104, 102) == BLUE &&
        GetPixel(screen, 120, 104) == GREEN && GetPixel(screen, 136, 110) == BLUE) {
        checks |= APP_GUI_WALL_CLIPPED;
    }
    ReleaseDC(over, dc);
    DestroyWindow(over);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class = {0, (void *) window_proc, 0, 0, 0, 0, 0, 0, 0, "Wall"};
    WNDCLASSA over_class = {0, (void *) over_proc, 0, 0, 0, 0, 0, 0, 0, "Over"};
    int tiled_in_ini;
    void *window;
    void *screen;

    window_class.hInstance = GetModuleHandleA(0);
    over_class.hInstance = window_class.hInstance;
    RegisterClassA(&window_class);
    RegisterClassA(&over_class);
    window = CreateWindowExA(0, "Wall", "Wall", WS_POPUP, 0, 0, 10, 10, 0, 0,
                             window_class.hInstance, 0);
    screen = GetDC(0);
    if (window == 0 || screen == 0 || !write_wall()) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }

    tile("1");
    if (set(PATH) && GetPixel(screen, 0, 0) == BLUE && GetPixel(screen, 1, 0) == RED &&
        GetPixel(screen, 0, 1) == RED && GetPixel(screen, 4, 0) == BLUE &&
        GetPixel(screen, 8, 2) == BLUE && GetPixel(screen, 9, 3) == RED) {
        checks |= APP_GUI_WALL_TILED;
    }
    if (told == 1) {
        checks |= APP_GUI_WALL_TOLD;
    }
    if (kept(PATH)) {
        checks |= APP_GUI_WALL_KEPT;
    }
    paint_over(screen, window_class.hInstance);
    tiled_in_ini = in_win_ini(PATH, "1");

    tile("0");
    if (set(PATH) && GetPixel(screen, 318, 239) == BLUE && GetPixel(screen, 321, 240) == RED &&
        GetPixel(screen, 317, 239) == TEAL && GetPixel(screen, 0, 0) == TEAL) {
        checks |= APP_GUI_WALL_CENTRED;
    }
    if (tiled_in_ini && in_win_ini(PATH, "0")) {
        checks |= APP_GUI_WALL_INI;
    }
    if (SystemParametersInfoA(SPI_SETDESKWALLPAPER, 0, (void *) PATH, SPIF_SENDWININICHANGE) &&
        GetPixel(screen, 318, 239) == BLUE && told == 2) {
        checks |= APP_GUI_WALL_QUIET;
    }
    SetLastError(0);
    if (!SystemParametersInfoA(SPI_SETDESKWALLPAPER, 0, (void *) "C:\\MISSING.BMP",
                               SPIF_SENDWININICHANGE) &&
        GetLastError() == ERROR_FILE_NOT_FOUND && GetPixel(screen, 318, 239) == TEAL &&
        GetPixel(screen, 0, 0) == TEAL && told == 2) {
        checks |= APP_GUI_WALL_MISSING;
    }
    if (set("") && GetPixel(screen, 318, 239) == TEAL && kept("")) {
        checks |= APP_GUI_WALL_REMOVED;
    }
    tile(0);
    if (set(PATH) && GetPixel(screen, 0, 0) == BLUE && GetPixel(screen, 1, 0) == RED &&
        GetPixel(screen, 8, 2) == BLUE) {
        checks |= APP_GUI_WALL_ABSENT_TILES;
    }

    ReleaseDC(0, screen);
    DestroyWindow(window);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
