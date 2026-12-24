/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A Windows key, pressed with keybd_event under a taskbar's metrics. Pressed
 * and released by itself, either of the two posts HSHELL_TASKMAN to the task
 * list, as Ctrl+Esc does, once however long it is held; the window with the
 * focus hears its press and not its release. With another key's press or
 * release in between, a hot key's too, it is a key as any other. With
 * /exclusive the program shows a screen mode of its own, where the key opens
 * nothing; once the desktop is back, it opens the task list again.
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

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

typedef struct
{
    unsigned int cbSize;
    int iWidth;
    int iHorzGap;
    int iVertGap;
    int iArrange;
} MINIMIZEDMETRICS;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction,
                                                          unsigned int uiParam, void *pvParam,
                                                          unsigned int fWinIni);
__declspec(dllimport) unsigned int __stdcall RegisterWindowMessageA(const char *lpString);
__declspec(dllimport) int __stdcall RegisterHotKey(void *hWnd, int id, unsigned int fsModifiers,
                                                   unsigned int vk);
__declspec(dllimport) int __stdcall UnregisterHotKey(void *hWnd, int id);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd,
                                                 unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall RegisterShellHook(void *hwnd, unsigned long fn);

#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_EX_TOOLWINDOW 0x00000080UL
#define WM_KEYDOWN 0x0100U
#define WM_KEYUP 0x0101U
#define WM_HOTKEY 0x0312U
#define MOD_WIN 0x0008U
#define VK_TAB 0x09U
#define VK_MENU 0x12U
#define VK_LWIN 0x5BU
#define VK_RWIN 0x5CU
#define KEYEVENTF_KEYUP 0x0002UL
#define PM_REMOVE 0x0001U
#define SPI_SETMINIMIZEDMETRICS 0x002CU
#define ARW_HIDE 8
#define HSHELL_TASKMAN 7U

/* DDRAW.DLL's private calls: the level, the mode and its bits, and none to give the mode back. */
#define EXCLUSIVE_CALL 0xF044UL
#define MODE_CALL 0xF045UL
#define DONE 0UL
#define DDSCL_FULLSCREEN 0x0001UL
#define DDSCL_EXCLUSIVE 0x0010UL

static unsigned int shellhook;
static void *focus;
/* How often the task list was asked for, and what the window with the focus heard of the key. */
static int asked;
static int presses;
static int releases;
static int hot_keys;

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == shellhook && shellhook != 0 && wparam == HSHELL_TASKMAN) {
        asked++;
    }
    if (hwnd == focus && (wparam == VK_LWIN || wparam == VK_RWIN)) {
        presses += message == WM_KEYDOWN;
        releases += message == WM_KEYUP;
    }
    if (message == WM_HOTKEY) {
        hot_keys++;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void key(unsigned int vk, unsigned long flags)
{
    MSG message;

    keybd_event((unsigned char) vk, 0, flags, 0);
    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static void press(unsigned int vk)
{
    key(vk, 0);
}

static void release(unsigned int vk)
{
    key(vk, KEYEVENTF_KEYUP);
}

/* What came since the last look, which starts the counts again. */
static int came(int tasks, int down, int up)
{
    int right = asked == tasks && presses == down && releases == up;

    asked = 0;
    presses = 0;
    releases = 0;

    return right;
}

static unsigned long private_call(unsigned long id, unsigned long ecx, unsigned long edx,
                                  unsigned long ebx)
{
    __asm__ __volatile__("int $0x30"
                         : "+a"(id), "+c"(ecx), "+d"(edx), "+b"(ebx)
                         :
                         : "memory", "cc");

    return id;
}

static unsigned long check_alone(void)
{
    unsigned long checks = 0;

    press(VK_LWIN);
    release(VK_LWIN);

    int left = came(1, 1, 0);

    press(VK_RWIN);
    release(VK_RWIN);
    if (left && came(1, 1, 0)) {
        checks |= APP_WINDOWS_KEY_ALONE;
    }
    press(VK_LWIN);
    press(VK_LWIN);
    press(VK_LWIN);
    if (came(0, 3, 0)) {
        release(VK_LWIN);
        if (came(1, 0, 0)) {
            checks |= APP_WINDOWS_KEY_HELD;
        }
    }

    return checks;
}

static unsigned long check_with_others(void)
{
    unsigned long checks = 0;

    press(VK_LWIN);
    press('E');
    release('E');
    release(VK_LWIN);
    if (came(0, 1, 1)) {
        checks |= APP_WINDOWS_KEY_WITH;
    }
    /* Another key's release alone is enough. */
    press('E');
    press(VK_LWIN);
    release('E');
    release(VK_LWIN);
    if (came(0, 1, 1)) {
        checks |= APP_WINDOWS_KEY_AFTER;
    }
    /* A hot key's press comes to no window, and counts. */
    RegisterHotKey(focus, 1, MOD_WIN, 'R');
    press(VK_LWIN);
    press('R');
    release(VK_LWIN);
    release('R');
    UnregisterHotKey(focus, 1);
    if (came(0, 1, 1) && hot_keys == 1) {
        checks |= APP_WINDOWS_KEY_HOT;
    }

    return checks;
}

/* In the middle of Alt+Tab, its box goes first. */
static unsigned long check_while_switching(void)
{
    press(VK_MENU);
    press(VK_TAB);

    int open = IsWindowVisible(FindWindowA("#32771", 0));

    press(VK_LWIN);
    release(VK_LWIN);

    int gone = !IsWindowVisible(FindWindowA("#32771", 0));

    release(VK_TAB);
    release(VK_MENU);

    return open && gone && asked == 1 ? APP_WINDOWS_KEY_SWITCHING : 0;
}

static unsigned long check_exclusive(void)
{
    unsigned long checks = 0;

    if (private_call(EXCLUSIVE_CALL, (unsigned long) focus, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN,
                     0) != DONE ||
        private_call(MODE_CALL, 800, 600, 16) != DONE) {
        return 0;
    }
    press(VK_LWIN);
    release(VK_LWIN);
    if (came(0, 1, 0)) {
        checks |= APP_WINDOWS_KEY_EXCLUSIVE;
    }
    private_call(MODE_CALL, 0, 0, 0);
    private_call(EXCLUSIVE_CALL, 0, 0, 0);
    press(VK_LWIN);
    release(VK_LWIN);
    if (came(1, 1, 0)) {
        checks |= APP_WINDOWS_KEY_BACK;
    }

    return checks;
}

static int exclusive_wanted(void)
{
    for (const char *line = GetCommandLineA(); *line != '\0'; line++) {
        if (*line == '/' && line[1] == 'e') {
            return 1;
        }
    }

    return 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    MINIMIZEDMETRICS metrics;
    unsigned long checks = 0;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "F95_WINDOWS_KEY";
    RegisterClassA(&window_class);
    shellhook = RegisterWindowMessageA("SHELLHOOK");
    app_fill(&metrics, 0, sizeof(metrics));
    metrics.cbSize = sizeof(metrics);
    metrics.iWidth = 154;
    metrics.iArrange = ARW_HIDE;
    SystemParametersInfoA(SPI_SETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0);

    void *task_list = CreateWindowExA(WS_EX_TOOLWINDOW, "F95_WINDOWS_KEY", "tray", WS_POPUP, 0, 452,
                                      640, 28, 0, 0, GetModuleHandleA(0), 0);
    void *other = CreateWindowExA(0, "F95_WINDOWS_KEY", "other", WS_POPUP | WS_VISIBLE, 0, 0, 200,
                                  100, 0, 0, GetModuleHandleA(0), 0);

    focus = CreateWindowExA(0, "F95_WINDOWS_KEY", "focus", WS_POPUP | WS_VISIBLE, 0, 0, 640, 480, 0,
                            0, GetModuleHandleA(0), 0);
    SetForegroundWindow(focus);
    RegisterShellHook(task_list, 3);
    if (exclusive_wanted()) {
        checks = check_exclusive();
    } else {
        checks = check_alone() | check_with_others() | check_while_switching();
    }

    RegisterShellHook(task_list, 0);
    metrics.iArrange = 0;
    SystemParametersInfoA(SPI_SETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0);
    DestroyWindow(focus);
    DestroyWindow(other);
    DestroyWindow(task_list);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
