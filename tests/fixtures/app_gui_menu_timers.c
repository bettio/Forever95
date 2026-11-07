/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A popup menu's loop hands the program its timers while it runs, as Windows
 * 95's does (Q48CCA, status_menu): here a timer chooses an item with the
 * keyboard from inside TrackPopupMenu. Its first tick presses nothing, its
 * second Down and its third Enter. A watchdog thread clicks the desktop if
 * the menu is still open after three seconds, which closes it, so a loop
 * that keeps the timers back ends the program with the check failed. It
 * reports what it found in its exit status (ADR-029).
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

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                  unsigned long dwStackSize,
                                                  unsigned long(__stdcall *lpStartAddress)(void *),
                                                  void *lpParameter, unsigned long dwCreationFlags,
                                                  unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long cButtons,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                                unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) int __stdcall DestroyMenu(void *hMenu);
__declspec(dllimport) int __stdcall TrackPopupMenu(void *hMenu, unsigned int uFlags, int x, int y,
                                                   int nReserved, void *hWnd, const void *prcRect);

#define WM_TIMER 0x0113U
#define WM_ENTERIDLE 0x0121U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define MF_STRING 0x0000U
#define TPM_RETURNCMD 0x0100U
#define KEYEVENTF_KEYUP 0x0002UL
#define KEYEVENTF_EXTENDEDKEY 0x0001UL
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define VK_RETURN 0x0D
#define VK_DOWN 0x28
#define SCAN_RETURN 0x1C
#define SCAN_DOWN 0x50
/* The desktop's bottom left corner, away from the window and the popup, as mouse_event has it. */
#define DESKTOP_X 512UL
#define DESKTOP_Y 64171UL

#define MENU_TIMER 3U
#define MENU_TIMER_MS 50U
#define PUMP_TIMER 7U
#define PUMP_MS 50U
#define ITEM_FIRST 101U
#define ITEM_SECOND 102U
#define TICKS_KEPT 4

static void *window_m;
static volatile int in_menu;
static volatile int menu_done;
static unsigned long ticks_inside;
static unsigned long idles;
static unsigned long idles_at_tick[TICKS_KEPT];
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void tap(unsigned char vk, unsigned char scan, unsigned long extended)
{
    keybd_event(vk, scan, extended, 0);
    keybd_event(vk, scan, extended | KEYEVENTF_KEYUP, 0);
}

static long __stdcall m_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_ENTERIDLE && in_menu) {
        idles++;
        return 0;
    }
    if (message == WM_TIMER && wparam == MENU_TIMER) {
        if (!in_menu) {
            return 0;
        }
        ticks_inside++;
        if (ticks_inside < TICKS_KEPT) {
            idles_at_tick[ticks_inside] = idles;
        }
        if (ticks_inside == 2) {
            tap(VK_DOWN, SCAN_DOWN, KEYEVENTF_EXTENDEDKEY);
        } else if (ticks_inside == 3) {
            tap(VK_RETURN, SCAN_RETURN, 0);
        }
        return 0;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* Everything queued so far is handled before the timer comes round. */
static void pump(void)
{
    MSG message;

    SetTimer(window_m, PUMP_TIMER, PUMP_MS, 0);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        if (message.message == WM_TIMER && message.hwnd == window_m &&
            message.wParam == PUMP_TIMER) {
            break;
        }
        DispatchMessageA(&message);
    }
    KillTimer(window_m, PUMP_TIMER);
}

/*
 * A click, not a key: mouse_event reaches the waiting loop at once, where a
 * key pressed from another thread waits in the machine's input ring until
 * the loop next looks.
 */
static unsigned long __stdcall watchdog(void *unused)
{
    int waited;

    (void) unused;
    for (waited = 0; waited < 300 && !menu_done; waited++) {
        Sleep(10);
    }
    if (!menu_done && in_menu) {
        mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, DESKTOP_X, DESKTOP_Y, 0, 0);
        mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
        mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    }
    return 0;
}

static void register_class(const char *name, void *procedure)
{
    WNDCLASSA window_class;

    window_class.style = 0;
    window_class.lpfnWndProc = procedure;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = name;
    RegisterClassA(&window_class);
}

/*
 * The timers run inside TrackPopupMenu, and the keys they press choose the
 * first item; the owner is told the menu is idle again after each tick
 * (PROVISIONAL: Q48CCA's timers each pressed a key).
 */
static unsigned long check_menu_timers(void)
{
    unsigned long checks = 0;
    unsigned long id;
    void *menu = CreatePopupMenu();
    void *thread;
    int chosen;

    AppendMenuA(menu, MF_STRING, ITEM_FIRST, "First");
    AppendMenuA(menu, MF_STRING, ITEM_SECOND, "Second");
    thread = CreateThread(0, 0, watchdog, 0, 0, &id);

    SetTimer(window_m, MENU_TIMER, MENU_TIMER_MS, 0);
    in_menu = 1;
    CALL(chosen = TrackPopupMenu(menu, TPM_RETURNCMD, 300, 300, 0, window_m, 0));
    in_menu = 0;
    menu_done = 1;
    KillTimer(window_m, MENU_TIMER);

    if (thread != 0) {
        WaitForSingleObject(thread, 5000);
        CloseHandle(thread);
    }
    DestroyMenu(menu);

    if (chosen == (int) ITEM_FIRST && ticks_inside == 3) {
        checks |= APP_GUI_MENU_TIMERS_INSIDE;
    }
    if (idles == 3 && idles_at_tick[1] == 1 && idles_at_tick[2] == 2 && idles_at_tick[3] == 3) {
        checks |= APP_GUI_MENU_TIMERS_IDLE;
    }

    return checks;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    register_class("F95_MENU_TIMERS", (void *) m_proc);
    window_m = CreateWindowExA(0, "F95_MENU_TIMERS", "m", WS_OVERLAPPEDWINDOW, 20, 20, 400, 300, 0,
                               0, GetModuleHandleA(0), 0);
    if (window_m == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    ShowWindow(window_m, SW_SHOW);
    pump();

    checks |= check_menu_timers();
    if (stack_balanced) {
        checks |= APP_GUI_MENU_TIMERS_STACK_BALANCE;
    }

    DestroyWindow(window_m);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
