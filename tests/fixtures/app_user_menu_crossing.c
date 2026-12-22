/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The pointer crossing the items of a popup menu while the menu of one of
 * them is open, as a hand moves it: a further small move follows on the item
 * it comes to. The menu it left closes after the delay all the same, and the
 * new item's opens. On the way into the open menu, its own item is selected
 * again and it stays (Q96HOVX, hs 2 and 4). Going back to that item stops no
 * close: the menu closes when it would have, and opens again later (Q96HOVX,
 * hs 12; Q100MHOV). A key stops a close, and the pointer's next move begins
 * it again. With the other item's menu still open, a click on a command
 * chooses it, and one on an item with a menu of its own opens that at once,
 * which the close begun before then leaves alone. Once a menu has closed,
 * the edge of its neighbour that it covered shows the items as they are now,
 * the owner-drawn one drawn whole by its owner. Each step is taken on a tick
 * of the 55 ms timer the menu's loop hands out, and what the owner
 * hears is held in its order. It reports what it found in its exit status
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
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) unsigned long __stdcall GetSysColor(int nIndex);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                unsigned long dy, unsigned long dwData,
                                                unsigned long dwExtraInfo);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define COLOR_MENU 4
#define COLOR_WINDOW 5
#define COLOR_HIGHLIGHT 13
#define ODA_DRAWENTIRE 1U
#define ODS_SELECTED 1U
#define MF_STRING 0x0000
#define MF_POPUP 0x0010
#define MF_OWNERDRAW 0x0100
#define MF_MOUSESELECT 0x8000U
#define TPM_RETURNCMD 0x0100
#define WM_DRAWITEM 0x002BU
#define WM_MEASUREITEM 0x002CU
#define WM_TIMER 0x0113U
#define WM_INITMENUPOPUP 0x0117U
#define WM_MENUSELECT 0x011FU
#define VK_ESCAPE 0x1B
#define SCAN_ESCAPE 0x01
#define VK_DOWN 0x28
#define SCAN_DOWN 0x50
#define KEYEVENTF_EXTENDEDKEY 0x0001UL
#define KEYEVENTF_KEYUP 0x0002UL
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL

#define STEP_TIMER 7U
#define STEP_MS 55U

/* The top menu's items: two with menus of their own and a command, 17 pixels each from its frame. */
#define FIRST 0
#define SECOND 1
#define PLAIN 71
#define ONE 72
#define TWO 73
#define MENU_AT 100
#define ITEM_X (MENU_AT + 20)
#define ITEM_HEIGHT 17
#define ITEM_Y(position) (MENU_AT + 3 + ITEM_HEIGHT * (position) + 8)

/* A menu opens over the last 6 pixels of its neighbour, 3 of them the frame's (Q82MENU). */
#define EDGE 5

/* The menus, as what the owner heard names them. */
#define TOP 1
#define MENU_OF_FIRST 2
#define MENU_OF_SECOND 3

/* What the owner heard: an item selected by the mouse, or a menu about to open. */
#define SELECTED(menu, item) (0x1000 | (menu) << 8 | (item))
#define OPENS(menu) (0x2000 | (menu) << 8)
#define SELECTED_BY_KEY 0x4000
#define HEARD_MAX 16

enum
{
    TO_FIRST,
    TO_SECOND,
    TO_PLAIN,
    NUDGE,
    INTO_MENU,
    KEY_DOWN,
    CLICK,
    STOP
};

/* What is done at a tick; a list ends with tick 0, which never comes. */
typedef struct
{
    int tick;
    int action;
} Step;

/*
 * A menu opens and closes 8 ticks after the pointer comes to its item or
 * leaves it: 10 to be sure that it is open, and 8 more and some to see what
 * the crossing led to.
 */
static const Step rest_steps[] = {{1, TO_FIRST}, {11, TO_SECOND}, {12, NUDGE},
                                  {14, NUDGE},   {24, STOP},      {0, STOP}};
static const Step enter_steps[] = {{1, TO_SECOND},  {11, TO_PLAIN}, {13, NUDGE},
                                   {14, INTO_MENU}, {25, STOP},     {0, STOP}};
static const Step back_steps[] = {{1, TO_SECOND}, {11, TO_PLAIN}, {15, TO_SECOND},
                                  {16, NUDGE},    {30, STOP},     {0, STOP}};
static const Step key_steps[] = {{1, TO_FIRST}, {11, TO_PLAIN}, {13, KEY_DOWN},
                                 {15, NUDGE},   {28, STOP},     {0, STOP}};
static const Step press_steps[] = {{1, TO_FIRST}, {11, TO_SECOND}, {13, CLICK},
                                   {27, STOP},    {0, STOP}};
static const Step click_steps[] = {{1, TO_FIRST}, {11, TO_PLAIN}, {13, NUDGE},
                                   {14, CLICK},   {24, STOP},     {0, STOP}};

static void *window;
static void *top;
static void *menu_of_first;
static void *menu_of_second;
static const Step *next_step;
static int ticks;
static int heard[HEARD_MAX];
static int heard_at[HEARD_MAX];
static int heard_len;
static int listening;
static int stopped;
static long pointer_x;
static long pointer_y;
static void *entered;
static int entered_stays;
static unsigned int plain_action;
static unsigned long first_edge;
static unsigned long plain_edge;

/* The pointer at a pixel, the absolute position scaled to 65536 across the screen. */
static void point(long x, long y)
{
    pointer_x = x;
    pointer_y = y;
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, (unsigned long) (x * 65536L / 640L + 51),
                (unsigned long) (y * 65536L / 480L + 68), 0, 0);
}

/* The top menu's right edge at the first item and at the plain one, as the screen shows it. */
static void look_at_edges(void)
{
    void *shown = FindWindowA("#32768", 0);
    void *screen = GetDC(0);
    RECT rect;

    if (GetWindowRect(shown, &rect)) {
        first_edge = GetPixel(screen, (int) rect.right - EDGE, ITEM_Y(FIRST));
        plain_edge = GetPixel(screen, (int) rect.right - EDGE, ITEM_Y(2));
    }
    ReleaseDC(0, screen);
}

static void act(int action)
{
    RECT open;

    switch (action) {
    case TO_FIRST:
        point(ITEM_X, ITEM_Y(FIRST));
        break;
    case TO_SECOND:
        point(ITEM_X, ITEM_Y(SECOND));
        break;
    case TO_PLAIN:
        point(ITEM_X, ITEM_Y(2));
        break;
    case NUDGE:
        point(pointer_x + 1, pointer_y);
        break;
    case INTO_MENU:
        entered = FindWindowA("#32768", 0);
        if (GetWindowRect(entered, &open)) {
            point(open.left + 20, open.top + 11);
        }
        break;
    case KEY_DOWN:
        keybd_event(VK_DOWN, SCAN_DOWN, KEYEVENTF_EXTENDEDKEY, 0);
        keybd_event(VK_DOWN, SCAN_DOWN, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP, 0);
        break;
    case CLICK:
        mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
        mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
        break;
    default:
        listening = 0;
        stopped = 1;
        entered_stays = entered != 0 && IsWindowVisible(entered);
        look_at_edges();
        break;
    }
}

static int name_of(void *menu)
{
    return menu == top ? TOP : menu == menu_of_first ? MENU_OF_FIRST : MENU_OF_SECOND;
}

static void hear(int what)
{
    if (listening && heard_len < HEARD_MAX) {
        heard[heard_len] = what;
        heard_at[heard_len++] = ticks;
    }
}

static long __stdcall owner_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_TIMER && wparam == STEP_TIMER) {
        ticks++;
        while (next_step->tick == ticks) {
            act((next_step++)->action);
        }
        /* An Escape a tick, a level each, so that none is left for the next menu. */
        if (stopped) {
            keybd_event(VK_ESCAPE, SCAN_ESCAPE, 0, 0);
            keybd_event(VK_ESCAPE, SCAN_ESCAPE, KEYEVENTF_KEYUP, 0);
        }
        return 0;
    }
    if (message == WM_MENUSELECT && lparam != 0) {
        hear(SELECTED(name_of((void *) lparam), (int) (wparam & 0xFFU)) |
             ((wparam >> 16 & MF_MOUSESELECT) != 0 ? 0 : SELECTED_BY_KEY));
    }
    if (message == WM_INITMENUPOPUP) {
        hear(OPENS(name_of((void *) wparam)));
    }
    /* The plain item is its owner's to draw: a bar in the menu's colours. */
    if (message == WM_MEASUREITEM) {
        ((MEASUREITEMSTRUCT *) lparam)->itemWidth = 60;
        ((MEASUREITEMSTRUCT *) lparam)->itemHeight = ITEM_HEIGHT;
        return 1;
    }
    if (message == WM_DRAWITEM) {
        const DRAWITEMSTRUCT *draw = (const DRAWITEMSTRUCT *) lparam;
        int colour = (draw->itemState & ODS_SELECTED) != 0 ? COLOR_HIGHLIGHT : COLOR_MENU;

        FillRect(draw->hDC, &draw->rcItem, (void *) (colour + 1));
        plain_action = draw->itemAction;
        return 1;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* The top menu tracked with the pointer away from it at first, the steps taken: the command. */
static int cross(const Step *steps)
{
    int chosen;

    next_step = steps;
    ticks = 0;
    heard_len = 0;
    entered = 0;
    entered_stays = 0;
    point(300, 300);
    stopped = 0;
    listening = 1;
    SetTimer(window, STEP_TIMER, STEP_MS, 0);
    chosen = TrackPopupMenu(top, TPM_RETURNCMD, MENU_AT, MENU_AT, 0, window, 0);
    KillTimer(window, STEP_TIMER);
    listening = 0;

    return chosen;
}

static int heard_exactly(const int *expected, int expected_len)
{
    int index;

    if (heard_len < expected_len) {
        return 0;
    }
    for (index = 0; index < expected_len; index++) {
        if (heard[index] != expected[index]) {
            return 0;
        }
    }
    return heard_len == expected_len;
}

#define HEARD(expected) heard_exactly(expected, sizeof(expected) / sizeof((expected)[0]))

/* The second item's selection comes again as the first's menu closes, and then its own opens. */
static const int rest_heard[] = {OPENS(TOP),
                                 SELECTED(TOP, FIRST),
                                 OPENS(MENU_OF_FIRST),
                                 SELECTED(TOP, SECOND),
                                 SELECTED(TOP, SECOND),
                                 OPENS(MENU_OF_SECOND)};
static const int enter_heard[] = {OPENS(TOP),
                                  SELECTED(TOP, SECOND),
                                  OPENS(MENU_OF_SECOND),
                                  SELECTED(TOP, PLAIN),
                                  SELECTED(TOP, SECOND),
                                  SELECTED(MENU_OF_SECOND, TWO)};
static const int back_heard[] = {OPENS(TOP),
                                 SELECTED(TOP, SECOND),
                                 OPENS(MENU_OF_SECOND),
                                 SELECTED(TOP, PLAIN),
                                 SELECTED(TOP, SECOND),
                                 SELECTED(TOP, SECOND),
                                 OPENS(MENU_OF_SECOND)};

static const int press_heard[] = {OPENS(TOP),
                                  SELECTED(TOP, FIRST),
                                  OPENS(MENU_OF_FIRST),
                                  SELECTED(TOP, SECOND),
                                  OPENS(MENU_OF_SECOND)};
static const int key_heard[] = {OPENS(TOP),
                                SELECTED(TOP, FIRST),
                                OPENS(MENU_OF_FIRST),
                                SELECTED(TOP, PLAIN),
                                SELECTED(MENU_OF_FIRST, ONE) | SELECTED_BY_KEY,
                                SELECTED(TOP, PLAIN)};

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long checks = 0;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) owner_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszClassName = "F95_MENU_CROSSING";
    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_MENU_CROSSING", "m", WS_OVERLAPPEDWINDOW, 20, 20, 400, 300, 0,
                             0, GetModuleHandleA(0), 0);
    ShowWindow(window, SW_SHOW);

    top = CreatePopupMenu();
    menu_of_first = CreatePopupMenu();
    menu_of_second = CreatePopupMenu();
    /* Three items, for the first menu to cover the top one's edge down to the plain item. */
    AppendMenuA(menu_of_first, MF_STRING, ONE, "One");
    AppendMenuA(menu_of_first, MF_STRING, ONE + 10, "One more");
    AppendMenuA(menu_of_first, MF_STRING, ONE + 11, "One more yet");
    AppendMenuA(menu_of_second, MF_STRING, TWO, "Two");
    AppendMenuA(top, MF_POPUP, (unsigned int) menu_of_first, "First");
    AppendMenuA(top, MF_POPUP, (unsigned int) menu_of_second, "Second");
    AppendMenuA(top, MF_OWNERDRAW, PLAIN, "Plain");

    if (cross(rest_steps) == 0 && HEARD(rest_heard)) {
        checks |= APP_USER_MENU_CROSSING_REST;
    }
    if (cross(enter_steps) == 0 && HEARD(enter_heard) && entered_stays) {
        checks |= APP_USER_MENU_CROSSING_ENTER;
    }
    /* It opens again as long after the close as the pointer took to come back, 4 ticks. */
    if (cross(back_steps) == 0 && HEARD(back_heard) && heard_at[6] - heard_at[5] >= 2) {
        checks |= APP_USER_MENU_CROSSING_BACK;
    }
    /* The close comes 8 ticks after the move that followed the key, not after the first. */
    if (cross(key_steps) == 0 && HEARD(key_heard) && heard_at[5] >= 15 + 7) {
        checks |= APP_USER_MENU_CROSSING_KEY;
    }
    if (first_edge == GetSysColor(COLOR_MENU) && plain_edge == GetSysColor(COLOR_HIGHLIGHT) &&
        plain_action == ODA_DRAWENTIRE) {
        checks |= APP_USER_MENU_CROSSING_EDGE;
    }
    if (cross(press_steps) == 0 && HEARD(press_heard) && heard_at[4] < 11 + 7) {
        checks |= APP_USER_MENU_CROSSING_PRESS;
    }
    if (cross(click_steps) == PLAIN) {
        checks |= APP_USER_MENU_CROSSING_CLICK;
    }

    DestroyMenu(top);
    DestroyWindow(window);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
