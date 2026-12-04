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
 * desktop's colour once "" takes it away; a missing file changes nothing.
 * The program's hidden window is told each change, and the path is kept in
 * the Desktop key. It reports through its exit status (ADR-029).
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
__declspec(dllimport) long __stdcall RegCreateKeyA(void *hKey, const char *lpSubKey,
                                                  void **phkResult);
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

#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define INVALID_HANDLE_VALUE ((void *) -1)
#define HKEY_CURRENT_USER ((void *) 0x80000001UL)
#define REG_SZ 1UL
#define WS_POPUP 0x80000000UL
#define WM_SETTINGCHANGE 0x001AU
#define SPI_SETDESKWALLPAPER 20U
#define SPIF_UPDATEINIFILE 0x0001U
#define SPIF_SENDWININICHANGE 0x0002U
#define RGB(r, g, b) ((unsigned long) (r) | ((unsigned long) (g) << 8) | ((unsigned long) (b) << 16))
#define BLUE RGB(0, 0, 0xFF)
#define RED RGB(0xFF, 0, 0)
#define TEAL RGB(0, 0x80, 0x80)

#define PATH "C:\\WALL.BMP"

static unsigned long checks;
static int told;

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

static long __stdcall window_proc(void *window, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_SETTINGCHANGE && wparam == SPI_SETDESKWALLPAPER) {
        told++;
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

static void tile(const char *tiled)
{
    void *key;

    if (RegCreateKeyA(HKEY_CURRENT_USER, "Control Panel\\Desktop", &key) == 0) {
        RegSetValueExA(key, "TileWallpaper", 0, REG_SZ, (const unsigned char *) tiled, 2);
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

static int set(const char *path)
{
    return SystemParametersInfoA(SPI_SETDESKWALLPAPER, 0, (void *) path,
                                 SPIF_UPDATEINIFILE | SPIF_SENDWININICHANGE);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class = {0, (void *) window_proc, 0, 0, 0, 0, 0, 0, 0, "Wall"};
    void *window;
    void *screen;

    window_class.hInstance = GetModuleHandleA(0);
    RegisterClassA(&window_class);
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

    tile("0");
    if (set(PATH) && GetPixel(screen, 318, 239) == BLUE && GetPixel(screen, 321, 240) == RED &&
        GetPixel(screen, 317, 239) == TEAL && GetPixel(screen, 0, 0) == TEAL) {
        checks |= APP_GUI_WALL_CENTRED;
    }
    if (!SystemParametersInfoA(SPI_SETDESKWALLPAPER, 0, (void *) "C:\\MISSING.BMP",
                               SPIF_SENDWININICHANGE) &&
        GetPixel(screen, 318, 239) == BLUE && told == 2) {
        checks |= APP_GUI_WALL_MISSING;
    }
    if (set("") && GetPixel(screen, 318, 239) == TEAL && kept("")) {
        checks |= APP_GUI_WALL_REMOVED;
    }

    ReleaseDC(0, screen);
    DestroyWindow(window);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
