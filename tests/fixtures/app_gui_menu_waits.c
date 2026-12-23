/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What goes on in a program while one of its menus is open and waits, each
 * step taken from inside WM_ENTERIDLE:
 *   - a message it posts is dispatched, and the owner told again after it that
 *     the menu is idle (Q41MDIB, remax), unless a message filter takes it;
 *   - what it draws under the menu is there once the menu has closed, none of
 *     it comes over the menu (Q41MDIB, btn_close), and what was there before
 *     is not shown again, not even until it is drawn;
 *   - where a window under the menu went, the desktop is there once the menu
 *     has closed;
 *   - an item put in front of the open one leaves that one marked, as Windows
 *     95 takes the mark off a place (Q41MDIB, bar), and otherwise the mark
 *     goes with the menu;
 *   - a second press on the menu's title, no double click's, closes it as it
 *     is let go (PROVISIONAL).
 * A thread clicks the desktop if a menu stays open for two seconds, so that a
 * step that never comes ends the program with its check failed. It reports
 * what it found in its exit status (ADR-029).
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

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize, void *lpStartAddress,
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
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall InvalidateRect(void *hWnd, const RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall CreateMenu(void);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                                unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) int __stdcall InsertMenuA(void *hMenu, unsigned int uPosition,
                                                unsigned int uFlags, unsigned int uIDNewItem,
                                                const char *lpNewItem);
__declspec(dllimport) int __stdcall DeleteMenu(void *hMenu, unsigned int uPosition,
                                               unsigned int uFlags);
__declspec(dllimport) int __stdcall SetMenu(void *hWnd, void *hMenu);
__declspec(dllimport) unsigned int __stdcall GetMenuState(void *hMenu, unsigned int uId,
                                                          unsigned int uFlags);
__declspec(dllimport) int __stdcall GetMenuItemRect(void *hWnd, void *hMenu, unsigned int uItem,
                                                    RECT *lprcItem);
__declspec(dllimport) int __stdcall TrackPopupMenu(void *hMenu, unsigned int uFlags, int x, int y,
                                                   int nReserved, void *hWnd, const RECT *prcRect);
__declspec(dllimport) void *__stdcall SetWindowsHookExA(int idHook, void *lpfn, void *hmod,
                                                        unsigned long dwThreadId);
__declspec(dllimport) int __stdcall UnhookWindowsHookEx(void *hhk);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long cButtons,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);

#define WM_PAINT 0x000FU
#define WM_COMMAND 0x0111U
#define WM_SYSCOMMAND 0x0112U
#define WM_ENTERIDLE 0x0121U
#define WM_ASKED 0x0401U
#define SC_KEYMENU 0xF100U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_POPUP 0x80000000UL
#define SW_HIDE 0
#define SW_SHOWNOACTIVATE 4
#define SW_SHOW 5
#define WH_MSGFILTER (-1)
#define MSGF_MENU 2
#define PM_REMOVE 0x0001U
#define MF_STRING 0x0000U
#define MF_POPUP 0x0010U
#define MF_HILITE 0x0080U
#define MF_BYPOSITION 0x0400U
#define VK_ESCAPE 0x1B
#define SCAN_ESCAPE 0x01
#define KEYEVENTF_KEYUP 0x0002UL
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define SCREEN_WIDTH 640UL
#define SCREEN_HEIGHT 480UL
#define WHITE 0x00FFFFFFUL
#define RED 0x000000FFUL

/* How long a menu may stay open before the watcher closes it, and how often it looks. */
#define STUCK_LOOKS 40
#define LOOK_MS 50UL

/* What the program does the next times it is told that its menu is idle. */
typedef enum
{
    StepNone,
    StepPost,
    StepPosted,
    StepDraw,
    StepInsert,
    StepHide,
    StepPressAgain,
    StepLeave
} step_t;

static void *window_m;
static void *window_n;
static void *bar;
static void *file;
static volatile step_t step;
static volatile int menu_open;
static volatile int stuck;
static volatile int done;
static int posted_inside;
static int asked;
static int taken;
static int commands;
/* What was on the screen before the owner drew itself in another colour was seen again. */
static int old_seen;
static int menu_whole;
static unsigned long color = WHITE;
static RECT title;

static void escape(void)
{
    int times;

    /* The first closes the popup, the second leaves the bar. */
    for (times = 0; times < 2; times++) {
        keybd_event(VK_ESCAPE, SCAN_ESCAPE, 0, 0);
        keybd_event(VK_ESCAPE, SCAN_ESCAPE, KEYEVENTF_KEYUP, 0);
    }
}

static void click_at(unsigned long x, unsigned long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE,
                (x * 65536UL + SCREEN_WIDTH - 1) / SCREEN_WIDTH,
                (y * 65536UL + SCREEN_HEIGHT - 1) / SCREEN_HEIGHT, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

static unsigned long pixel_at(int x, int y)
{
    void *screen = GetDC(0);
    unsigned long pixel = GetPixel(screen, x, y);

    ReleaseDC(0, screen);

    return pixel;
}

/* The owner draws all of itself in another colour; none of it may show on the menu's own edge. */
static void draw_under(void)
{
    RECT popup;

    color = RED;
    InvalidateRect(window_m, 0, 0);
    UpdateWindow(window_m);
    menu_whole = GetWindowRect(FindWindowA("#32768", 0), &popup) &&
                 pixel_at((int) popup.left + 1, (int) popup.top + 10) != RED &&
                 pixel_at((int) popup.right + 5, (int) popup.top + 10) == RED;
}

static void take_step(void)
{
    step_t now = step;

    step = StepLeave;
    switch (now) {
    case StepPost:
        step = StepPosted;
        PostMessageA(window_m, WM_ASKED, 0, 0);
        break;
    case StepPosted:
        posted_inside *= 2;
        escape();
        break;
    case StepDraw:
        draw_under();
        escape();
        break;
    case StepInsert:
        InsertMenuA(bar, 0, MF_BYPOSITION | MF_STRING, 900, "New");
        escape();
        break;
    case StepHide:
        ShowWindow(window_n, SW_HIDE);
        escape();
        break;
    case StepPressAgain:
        /* Further from the first press than a double click's second may be. */
        step = StepNone;
        click_at((unsigned long) title.right - 3, (unsigned long) title.top + 5);
        break;
    case StepNone:
    case StepLeave:
        step = StepNone;
        break;
    }
}

static long __stdcall m_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_ENTERIDLE) {
        take_step();
        return 0;
    }
    if (message == WM_ASKED) {
        asked++;
        posted_inside = menu_open;
        return 0;
    }
    if (message == WM_COMMAND) {
        commands++;
        return 0;
    }
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        RECT whole = {0, 0, 640, 480};
        void *dc;
        void *brush = CreateSolidBrush(color);

        old_seen |= color == RED &&
                    pixel_at((int) title.left + 10, (int) title.bottom + 15) == WHITE;
        dc = BeginPaint(hwnd, &paint);
        FillRect(dc, &whole, brush);
        DeleteObject(brush);
        EndPaint(hwnd, &paint);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static unsigned long __stdcall watch(void *unused)
{
    int looks = 0;

    (void) unused;
    while (!done) {
        Sleep(LOOK_MS);
        looks = menu_open ? looks + 1 : 0;
        if (looks == STUCK_LOOKS) {
            stuck++;
            looks = 0;
            click_at(5, 470);
        }
    }

    return 0;
}

/* The File menu opened by its letter, @p first the first thing done in it; whether it ended itself. */
static int by_keys(step_t first)
{
    int before = stuck;

    step = first;
    menu_open = 1;
    SendMessageA(window_m, WM_SYSCOMMAND, SC_KEYMENU, 'f');
    menu_open = 0;
    pump();

    return stuck == before && commands == 0;
}

static long __stdcall taking(int code, unsigned int wparam, long lparam)
{
    (void) wparam;
    if (code == MSGF_MENU && ((const MSG *) lparam)->message == WM_ASKED) {
        taken++;
        return 1;
    }

    return 0;
}

static unsigned long check_filter(void)
{
    void *hook = SetWindowsHookExA(WH_MSGFILTER, (void *) taking, 0, GetCurrentThreadId());
    unsigned long checks = 0;

    asked = 0;
    if (by_keys(StepPost) && taken == 1 && asked == 0) {
        checks |= APP_GUI_MENU_WAITS_FILTERED;
    }
    UnhookWindowsHookEx(hook);
    if ((GetMenuState(bar, 0, MF_BYPOSITION) & MF_HILITE) == 0) {
        checks |= APP_GUI_MENU_WAITS_MARK_GONE;
    }

    return checks;
}

/* A popup over a window beside the owner, which goes while the menu waits. */
static unsigned long check_desktop(void)
{
    int before = stuck;

    window_n = CreateWindowExA(0, "F95_MENU_WAITS", "", WS_POPUP, 450, 60, 150, 200, 0, 0,
                               GetModuleHandleA(0), 0);
    ShowWindow(window_n, SW_SHOWNOACTIVATE);
    UpdateWindow(window_n);
    step = StepHide;
    menu_open = 1;
    TrackPopupMenu(file, 0, 470, 90, 0, window_m, 0);
    menu_open = 0;
    pump();
    DestroyWindow(window_n);

    return stuck == before && commands == 0 && pixel_at(480, 100) == pixel_at(620, 440)
               ? APP_GUI_MENU_WAITS_DESKTOP
               : 0;
}

static unsigned long check_steps(void)
{
    unsigned long checks = 0;
    RECT popup_place;

    if (by_keys(StepPost) && posted_inside == 2) {
        checks |= APP_GUI_MENU_WAITS_POSTED;
    }

    GetMenuItemRect(window_m, bar, 0, &title);
    popup_place = title;
    if (by_keys(StepDraw) && menu_whole && !old_seen &&
        pixel_at((int) popup_place.left + 10, (int) popup_place.bottom + 15) == RED) {
        checks |= APP_GUI_MENU_WAITS_DRAWN_UNDER;
    }

    if (by_keys(StepInsert) && (GetMenuState(bar, 0, MF_BYPOSITION) & MF_HILITE) == 0 &&
        (GetMenuState(bar, 1, MF_BYPOSITION) & MF_HILITE) != 0) {
        checks |= APP_GUI_MENU_WAITS_MARK_KEPT;
    }
    DeleteMenu(bar, 0, MF_BYPOSITION);

    return checks;
}

static unsigned long check_second_press(void)
{
    int before = stuck;

    SetMenu(window_m, bar);
    pump();
    GetMenuItemRect(window_m, bar, 0, &title);
    step = StepPressAgain;
    menu_open = 1;
    click_at((unsigned long) title.left + 3, (unsigned long) title.top + 5);
    pump();
    menu_open = 0;

    return stuck == before && commands == 0 && step == StepNone && FindWindowA("#32768", 0) != 0
               ? APP_GUI_MENU_WAITS_SECOND_PRESS
               : 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long checks = 0;
    unsigned long id;
    void *watcher;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) m_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "F95_MENU_WAITS";
    RegisterClassA(&window_class);

    bar = CreateMenu();
    file = CreatePopupMenu();
    AppendMenuA(file, MF_STRING, 101, "&Open");
    AppendMenuA(file, MF_STRING, 102, "&Close");
    AppendMenuA(bar, MF_POPUP, (unsigned int) file, "&File");
    window_m = CreateWindowExA(0, "F95_MENU_WAITS", "m", WS_OVERLAPPEDWINDOW, 20, 20, 400, 300, 0,
                               bar, GetModuleHandleA(0), 0);
    ShowWindow(window_m, SW_SHOW);
    pump();

    watcher = CreateThread(0, 0, (void *) watch, 0, 0, &id);
    if (window_m != 0 && watcher != 0) {
        checks |= check_filter();
        checks |= check_steps();
        checks |= check_desktop();
        checks |= check_second_press();
    }
    done = 1;
    WaitForSingleObject(watcher, 5000);
    CloseHandle(watcher);
    DestroyWindow(window_m);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
