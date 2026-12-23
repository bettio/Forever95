/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * How many lines a notch of the wheel scrolls, a setting that came with
 * Windows NT 4.0: 3 until somebody sets another number. It is kept in the
 * registry when that is asked for, as text, a page as -1; and the windows are
 * told when they are to be told of a setting that was kept, as they are of
 * Windows 95's own. The program reports in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long style;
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
__declspec(dllimport) long __stdcall RegOpenKeyExA(void *hKey, const char *lpSubKey,
                                                   unsigned long ulOptions,
                                                   unsigned long samDesired, void **phkResult);
__declspec(dllimport) long __stdcall RegQueryValueExA(void *hKey, const char *lpValueName,
                                                      unsigned long *lpReserved,
                                                      unsigned long *lpType, unsigned char *lpData,
                                                      unsigned long *lpcbData);
__declspec(dllimport) long __stdcall RegCloseKey(void *hKey);

#define HKEY_CURRENT_USER ((void *) 0x80000001UL)
#define KEY_READ 0x20019UL
#define REG_SZ 1UL
#define WM_SETTINGCHANGE 0x001AU
#define SPI_GETWHEELSCROLLLINES 104U
#define SPI_SETWHEELSCROLLLINES 105U
#define SPIF_UPDATEINIFILE 1U
#define SPIF_SENDCHANGE 2U
#define WHEEL_PAGESCROLL 0xFFFFFFFFU
#define UNREADABLE ((void *) 0x10)

static int told;
static unsigned int told_action;
static int told_desktop;

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_SETTINGCHANGE) {
        told++;
        told_action = wparam;
        told_desktop = lparam != 0 && app_text_equal((const char *) lparam, "Desktop");
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* The number in force, and nothing written past it. */
static int is_set(unsigned int lines)
{
    unsigned int answer[2] = {99, 99};

    return SystemParametersInfoA(SPI_GETWHEELSCROLLLINES, 0, answer, 0) && answer[0] == lines &&
           answer[1] == 99;
}

/* Whether the registry holds @p text for it, or nothing at all for 0. */
static int is_kept(const char *text)
{
    char found[16] = "";
    unsigned long size = sizeof(found);
    unsigned long type = 0;
    void *key;
    long read;

    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Control Panel\\Desktop", 0, KEY_READ, &key) != 0) {
        return text == 0;
    }
    read = RegQueryValueExA(key, "WheelScrollLines", 0, &type, (unsigned char *) found, &size);
    RegCloseKey(key);

    return text == 0 ? read != 0 : read == 0 && type == REG_SZ && app_text_equal(found, text);
}

static int set(unsigned int lines, unsigned int flags)
{
    told = 0;

    return SystemParametersInfoA(SPI_SETWHEELSCROLLLINES, lines, UNREADABLE, flags) != 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long checks = 0;
    void *window;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "F95_WHEEL_LINES";
    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_WHEEL_LINES", "", 0, 0, 0, 0, 0, 0, 0, GetModuleHandleA(0), 0);
    if (window == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    if (is_set(3) && !SystemParametersInfoA(SPI_GETWHEELSCROLLLINES, 0, UNREADABLE, 0)) {
        checks |= APP_GUI_WHEEL_LINES_START;
    }
    if (set(7, 0) && is_set(7) && told == 0 && is_kept(0) && set(0, SPIF_SENDCHANGE) && is_set(0) &&
        told == 0 && is_kept(0)) {
        checks |= APP_GUI_WHEEL_LINES_SET;
    }
    if (set(WHEEL_PAGESCROLL, SPIF_UPDATEINIFILE) && is_set(WHEEL_PAGESCROLL) && told == 0 &&
        is_kept("-1")) {
        checks |= APP_GUI_WHEEL_LINES_KEPT;
    }
    if (set(4, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE) && is_set(4) && told == 1 &&
        told_action == SPI_SETWHEELSCROLLLINES && told_desktop && is_kept("4")) {
        checks |= APP_GUI_WHEEL_LINES_TOLD;
    }

    DestroyWindow(window);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
