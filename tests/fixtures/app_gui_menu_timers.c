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
 * that keeps the timers back ends the program with the check failed. Then
 * a window the owner invalidates from WM_ENTERIDLE, as MFC's status bar is
 * from its idle, is painted while the menu stays open, with no input to wake
 * the loop. It reports what it found in its exit status (ADR-029).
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
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) int __stdcall InvalidateRect(void *hWnd, const RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);

#define WM_PAINT 0x000FU
#define WM_ERASEBKGND 0x0014U
#define WM_TIMER 0x0113U
#define WM_ENTERIDLE 0x0121U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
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
#define PANE_WIDTH 40
#define PANE_HEIGHT 20
#define WHITE 0x00FFFFFFUL
#define RED 0x000000FFUL
/* How long the watcher looks for the pane's new colour before it ends the menu: 2 s. */
#define PANE_LOOKS 200

static void *window_m;
static void *pane;
static volatile unsigned long pane_colour = WHITE;
static volatile int in_pane_menu;
static volatile int pane_told;
static volatile int pane_seen;
static long pane_x;
static long pane_y;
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
    if (message == WM_ENTERIDLE && in_pane_menu) {
        if (!pane_told) {
            pane_colour = RED;
            InvalidateRect(pane, 0, 0);
            pane_told = 1;
        }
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

/* The pane paints itself whole in its colour, and erases nothing. */
static long __stdcall pane_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_ERASEBKGND) {
        return 1;
    }
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        RECT whole = {0, 0, PANE_WIDTH, PANE_HEIGHT};
        void *dc = BeginPaint(hwnd, &paint);
        void *brush = CreateSolidBrush(pane_colour);

        FillRect(dc, &whole, brush);
        DeleteObject(brush);
        EndPaint(hwnd, &paint);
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

/*
 * Looks at the pane on the screen while the menu stays open and nothing is
 * pressed, then ends the menu with a click on the desktop.
 */
static unsigned long __stdcall pane_watch(void *unused)
{
    int looked;

    (void) unused;
    for (looked = 0; looked < PANE_LOOKS && !pane_seen; looked++) {
        void *screen = GetDC(0);

        if (pane_told && in_pane_menu && GetPixel(screen, (int) pane_x, (int) pane_y) == RED) {
            pane_seen = 1;
        }
        ReleaseDC(0, screen);
        Sleep(10);
    }
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, DESKTOP_X, DESKTOP_Y, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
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
 * first item; the owner is told the menu is idle again after a key, not
 * after a tick that pressed none (Q82MENU, mhover's count).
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
    if (idles == 2 && idles_at_tick[1] == 1 && idles_at_tick[2] == 1 && idles_at_tick[3] == 2) {
        checks |= APP_GUI_MENU_TIMERS_IDLE;
    }

    return checks;
}

/*
 * What the owner invalidates when told the menu is idle is painted before the
 * loop waits again: MFC sets its status bar's text from WM_ENTERIDLE, and
 * Windows 95 shows it while the menu stays open (SHOTSPA, SHOTSWP: the menu
 * shots). Nothing is pressed until the watcher has looked for two seconds.
 */
static unsigned long check_idle_paint(void)
{
    unsigned long id;
    void *menu = CreatePopupMenu();
    void *thread;
    RECT place;

    GetWindowRect(pane, &place);
    pane_x = (place.left + place.right) / 2;
    pane_y = (place.top + place.bottom) / 2;
    AppendMenuA(menu, MF_STRING, ITEM_FIRST, "First");
    AppendMenuA(menu, MF_STRING, ITEM_SECOND, "Second");
    thread = CreateThread(0, 0, pane_watch, 0, 0, &id);

    in_pane_menu = 1;
    CALL(TrackPopupMenu(menu, TPM_RETURNCMD, 300, 300, 0, window_m, 0));
    in_pane_menu = 0;

    if (thread != 0) {
        WaitForSingleObject(thread, 5000);
        CloseHandle(thread);
    }
    DestroyMenu(menu);

    return pane_told && pane_seen ? APP_GUI_MENU_TIMERS_IDLE_PAINT : 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    register_class("F95_MENU_TIMERS", (void *) m_proc);
    register_class("F95_MENU_PANE", (void *) pane_proc);
    window_m = CreateWindowExA(0, "F95_MENU_TIMERS", "m", WS_OVERLAPPEDWINDOW, 20, 20, 400, 300, 0,
                               0, GetModuleHandleA(0), 0);
    if (window_m == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    pane = CreateWindowExA(0, "F95_MENU_PANE", "", WS_CHILD | WS_VISIBLE, 10, 10, PANE_WIDTH,
                           PANE_HEIGHT, window_m, 0, GetModuleHandleA(0), 0);
    ShowWindow(window_m, SW_SHOW);
    pump();

    checks |= check_menu_timers();
    pump();
    checks |= check_idle_paint();
    if (stack_balanced) {
        checks |= APP_GUI_MENU_TIMERS_STACK_BALANCE;
    }

    DestroyWindow(window_m);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
