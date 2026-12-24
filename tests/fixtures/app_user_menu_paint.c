/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * An open menu whose items its owner draws, each a colour of its own, painted
 * wherever it has to be. With Down and Right waiting as it opens, the next
 * level is open before the owner has drawn anything: the first level is drawn
 * all the same, once, and again at its edge when the next has closed. A
 * window laid over the menu and taken away leaves nothing of itself: over an
 * item and the frame beside it, the owner is asked for that item alone, over
 * the whole menu for each. The menu's own thread lays one on a tick of the
 * 55 ms timer its loop hands out, and another thread lays two with no timer
 * running, when nothing but their going wakes the loop. A last one, beside
 * the menu, leaves nothing of itself on the owner either, nor on another
 * window of the menu's thread. It reports what it found in its exit status
 * (ADR-029).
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
    unsigned int CtlType;
    unsigned int CtlID;
    unsigned int itemID;
    unsigned int itemWidth;
    unsigned int itemHeight;
    unsigned long itemData;
} MEASUREITEMSTRUCT;

typedef struct
{
    unsigned int CtlType;
    unsigned int CtlID;
    unsigned int itemID;
    unsigned int itemAction;
    unsigned int itemState;
    void *hwndItem;
    void *hDC;
    RECT rcItem;
    unsigned long itemData;
} DRAWITEMSTRUCT;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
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
                                                     void *hMenu, void *hInstance,
                                                     void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                               unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) int __stdcall DestroyMenu(void *hMenu);
__declspec(dllimport) int __stdcall TrackPopupMenu(void *hMenu, unsigned int uFlags, int x, int y,
                                                  int nReserved, void *hWnd,
                                                  const void *prcRect);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                     unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long color);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_POPUP_VISIBLE 0x90000000UL
#define WS_EX_TOPMOST 0x00000008UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define COLOR_HIGHLIGHT 13
#define MF_STRING 0x0000
#define MF_POPUP 0x0010
#define MF_OWNERDRAW 0x0100
#define TPM_RETURNCMD 0x0100
#define WM_DRAWITEM 0x002BU
#define WM_MEASUREITEM 0x002CU
#define WM_TIMER 0x0113U
#define VK_ESCAPE 0x1B
#define SCAN_ESCAPE 0x01
#define VK_LEFT 0x25
#define SCAN_LEFT 0x4B
#define VK_RIGHT 0x27
#define SCAN_RIGHT 0x4D
#define VK_DOWN 0x28
#define SCAN_DOWN 0x50
#define KEYEVENTF_EXTENDEDKEY 0x0001UL
#define KEYEVENTF_KEYUP 0x0002UL

#define STEP_TIMER 7U
#define STEP_MS 55U

/* How long a window of the other thread's lies on the menu, and how long the menu has to be painted. */
#define LAID_MS 60
#define PAINTED_MS 200

/* Three items 20 pixels high inside the menu's frame of 3. */
#define MENU_AT 100
#define ITEMS 3
#define ITEM_WIDTH 60
#define ITEM_HEIGHT 20
#define ITEM_Y(position) (MENU_AT + 3 + ITEM_HEIGHT * (position) + ITEM_HEIGHT / 2)
#define LEFT_X (MENU_AT + 20)
#define SECOND_ID 2U
#define THIRD_ID 3U

/* A menu opens over the last 6 pixels of its neighbour, 3 of them the frame's (Q82MENU). */
#define EDGE 5

/* The windows laid over the menu: the second item's left half and the frame there, and all of it. */
#define PART_AT (MENU_AT - 10), (ITEM_Y(1) - 5), 60, 10
#define WHOLE_AT (MENU_AT - 10), (MENU_AT - 10), 140, 100

/* Beside the menu: the thread's other window, what is laid over both, and a place in each. */
#define OTHER_AT 430, 20, 150, 100
#define BESIDE_AT 380, 60, 100, 40
#define BESIDE_Y 80
#define OWNER_X 400
#define OTHER_X 450
#define WHITE 0x00FFFFFFUL

static const unsigned long colors[ITEMS] = {0x0000FFUL, 0x00FF00UL, 0xFF0000UL};

static void *window;
static int ticks;
static int keys_wait;
static int stopped;
static int drawn[ITEMS];
static unsigned long frame[3];
static unsigned long checks;

static void tap(unsigned char vk, unsigned char scan, unsigned long flags)
{
    keybd_event(vk, scan, flags, 0);
    keybd_event(vk, scan, flags | KEYEVENTF_KEYUP, 0);
}

/* Whether every item shows its owner's colour at @p x. */
static int whole_at(int x)
{
    void *screen = GetDC(0);
    int position;
    int right = 1;

    for (position = 0; position < ITEMS; position++) {
        right = right && GetPixel(screen, x, ITEM_Y(position)) == colors[position];
    }
    ReleaseDC(0, screen);

    return right;
}

/* Inside the first menu's right edge, where the next one lay over it. */
static int edge_x(void)
{
    RECT rect;

    return GetWindowRect(FindWindowA("#32768", 0), &rect) ? (int) rect.right - EDGE : 0;
}

/* The menu's frame beside the second item: kept, or, with @p keep 0, whether it is as it was. */
static int frame_same(int keep)
{
    void *screen = GetDC(0);
    int same = 1;
    int x;

    for (x = 0; x < 3; x++) {
        if (keep) {
            frame[x] = GetPixel(screen, MENU_AT + x, ITEM_Y(1));
        }
        same = same && GetPixel(screen, MENU_AT + x, ITEM_Y(1)) == frame[x];
    }
    ReleaseDC(0, screen);

    return same;
}

static void *lay_over(int x, int y, int width, int height)
{
    return CreateWindowExA(WS_EX_TOPMOST, "F95_MENU_OVER", "", WS_POPUP_VISIBLE, x, y, width,
                           height, 0, 0, GetModuleHandleA(0), 0);
}

/* What the owner was asked for since the last look: each item so many times. */
static int drawn_exactly(int first, int second, int third)
{
    int exactly = drawn[0] == first && drawn[1] == second && drawn[2] == third;

    drawn[0] = drawn[1] = drawn[2] = 0;

    return exactly;
}

/* A window laid over the open menu by the caller's thread and gone again: whether nothing is left. */
static int nothing_left_of(void *laid)
{
    int covered;

    Sleep(LAID_MS);
    covered = !frame_same(0) && !whole_at(LEFT_X);
    DestroyWindow(laid);
    Sleep(PAINTED_MS);

    return covered && whole_at(LEFT_X) && frame_same(0);
}

/* Whether the owner and the thread's other window show their own ground beside the menu. */
static int beside_whole(int whole)
{
    void *screen = GetDC(0);
    int right = (GetPixel(screen, OWNER_X, BESIDE_Y) == WHITE) == whole &&
                (GetPixel(screen, OTHER_X, BESIDE_Y) == WHITE) == whole;

    ReleaseDC(0, screen);

    return right;
}

/* A window laid beside the open menu and gone: whether both are painted while the menu stays. */
static int beside_painted(void)
{
    int right = beside_whole(1);
    void *laid = lay_over(BESIDE_AT);

    Sleep(LAID_MS);
    right = right && beside_whole(0);
    DestroyWindow(laid);
    Sleep(PAINTED_MS);

    return right && beside_whole(1) && FindWindowA("#32768", 0) != 0;
}

static unsigned long __stdcall other_thread(void *unused)
{
    int right;

    (void) unused;
    Sleep(PAINTED_MS);
    (void) frame_same(1);
    (void) drawn_exactly(0, 0, 0);
    right = nothing_left_of(lay_over(PART_AT)) && drawn_exactly(0, 1, 0);
    right = nothing_left_of(lay_over(WHOLE_AT)) && drawn_exactly(1, 1, 1) && right;
    if (right) {
        checks |= APP_USER_MENU_PAINT_OTHER_THREAD;
    }
    if (beside_painted()) {
        checks |= APP_USER_MENU_PAINT_BESIDE;
    }
    tap(VK_ESCAPE, SCAN_ESCAPE, 0);

    return 0;
}

/* Down and Right waited as the menu opened, so the second level is open from the start. */
static void step_waiting(void)
{
    /* The first item was drawn as Down selected it too. */
    if (ticks == 4 && whole_at(LEFT_X) && drawn_exactly(2, 1, 1)) {
        checks |= APP_USER_MENU_PAINT_WAITING;
    }
    if (ticks == 5) {
        tap(VK_LEFT, SCAN_LEFT, KEYEVENTF_EXTENDEDKEY);
    }
    if (ticks == 8) {
        if (whole_at(edge_x())) {
            checks |= APP_USER_MENU_PAINT_EDGE;
        }
        stopped = 1;
    }
}

static void step_covered(void)
{
    static void *over;
    static int covered;

    switch (ticks) {
    case 4:
        (void) frame_same(1);
        (void) drawn_exactly(0, 0, 0);
        over = lay_over(PART_AT);
        break;
    case 6:
        covered = !frame_same(0) && !whole_at(LEFT_X);
        DestroyWindow(over);
        break;
    case 8:
        if (covered && whole_at(LEFT_X) && frame_same(0) && drawn_exactly(0, 1, 0)) {
            checks |= APP_USER_MENU_PAINT_UNCOVERED;
        }
        stopped = 1;
        break;
    default:
        break;
    }
}

static long __stdcall owner_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_TIMER && wparam == STEP_TIMER) {
        ticks++;
        if (stopped) {
            tap(VK_ESCAPE, SCAN_ESCAPE, 0);
        } else if (keys_wait) {
            step_waiting();
        } else {
            step_covered();
        }
        return 0;
    }
    if (message == WM_MEASUREITEM) {
        ((MEASUREITEMSTRUCT *) lparam)->itemWidth = ITEM_WIDTH;
        ((MEASUREITEMSTRUCT *) lparam)->itemHeight = ITEM_HEIGHT;
        return 1;
    }
    if (message == WM_DRAWITEM) {
        const DRAWITEMSTRUCT *draw = (const DRAWITEMSTRUCT *) lparam;
        int position = draw->itemID == SECOND_ID ? 1 : draw->itemID == THIRD_ID ? 2 : 0;
        void *brush = CreateSolidBrush(colors[position]);

        FillRect(draw->hDC, &draw->rcItem, brush);
        DeleteObject(brush);
        drawn[position]++;
        return 1;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* The menu tracked with its steps on a timer, keys waiting for it or not. */
static void track(void *menu, int with_keys)
{
    ticks = 0;
    stopped = 0;
    keys_wait = with_keys;
    drawn[0] = drawn[1] = drawn[2] = 0;
    if (with_keys) {
        tap(VK_DOWN, SCAN_DOWN, KEYEVENTF_EXTENDEDKEY);
        tap(VK_RIGHT, SCAN_RIGHT, KEYEVENTF_EXTENDEDKEY);
    }
    SetTimer(window, STEP_TIMER, STEP_MS, 0);
    TrackPopupMenu(menu, TPM_RETURNCMD, MENU_AT, MENU_AT, 0, window, 0);
    KillTimer(window, STEP_TIMER);
}

/* The menu tracked with no timer: the other thread ends it. */
static void track_beside_thread(void *menu)
{
    unsigned long id;
    void *other = CreateThread(0, 0, (void *) other_thread, 0, 0, &id);

    if (other != 0) {
        TrackPopupMenu(menu, TPM_RETURNCMD, MENU_AT, MENU_AT, 0, window, 0);
        WaitForSingleObject(other, 1000);
        CloseHandle(other);
    }
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    void *menu = CreatePopupMenu();
    void *next = CreatePopupMenu();
    void *other;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) owner_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszClassName = "F95_MENU_PAINT";
    RegisterClassA(&window_class);
    window_class.hbrBackground = (void *) (COLOR_HIGHLIGHT + 1);
    window_class.lpszClassName = "F95_MENU_OVER";
    RegisterClassA(&window_class);
    other = CreateWindowExA(0, "F95_MENU_PAINT", "o", WS_POPUP_VISIBLE, OTHER_AT, 0, 0,
                            GetModuleHandleA(0), 0);
    window = CreateWindowExA(0, "F95_MENU_PAINT", "m", WS_OVERLAPPEDWINDOW, 20, 20, 400, 300, 0, 0,
                             GetModuleHandleA(0), 0);
    ShowWindow(window, SW_SHOW);

    /* Five items, for the next level to cover the first one's edge from top to bottom. */
    AppendMenuA(next, MF_STRING, 11, "One");
    AppendMenuA(next, MF_STRING, 12, "Two");
    AppendMenuA(next, MF_STRING, 13, "Three");
    AppendMenuA(next, MF_STRING, 14, "Four");
    AppendMenuA(next, MF_STRING, 15, "Five");
    AppendMenuA(menu, MF_OWNERDRAW | MF_POPUP, (unsigned int) next, 0);
    AppendMenuA(menu, MF_OWNERDRAW, SECOND_ID, 0);
    AppendMenuA(menu, MF_OWNERDRAW, THIRD_ID, 0);

    track(menu, 1);
    track(menu, 0);
    track_beside_thread(menu);

    DestroyMenu(menu);
    DestroyWindow(window);
    DestroyWindow(other);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
