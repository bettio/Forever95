/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The system menus of an MDI client's children, by the keyboard and by the
 * mouse on an icon:
 *   - a child that never asked for a menu of its own is shown the words of a
 *     child's, Next among them;
 *   - the menu behind a maximized child's picture in the frame's bar has its
 *     items grayed as the child is now, whatever the program did to them, and
 *     a double click on the picture closes the child;
 *   - an icon's menu opens above it, or under it where there is no room;
 *   - the second press of a double click restores the icon, unless its menu
 *     has Restore grayed as it opens;
 *   - another press on the icon closes its menu as it is let go.
 * Where no recorded program has gone, the rules are PROVISIONAL. A thread
 * clicks the desktop if a menu stays open for two seconds, so that a step that
 * never comes ends the program with its check failed. It reports what it found
 * in its exit status (ADR-029); an assertion that does not hold names its line
 * on the program's output, for the log's reader.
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
    void *hWindowMenu;
    unsigned int idFirstChild;
} CLIENTCREATESTRUCT;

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
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) void *__stdcall CreateMDIWindowA(const char *lpClassName,
                                                       const char *lpWindowName,
                                                       unsigned long dwStyle, int X, int Y,
                                                       int nWidth, int nHeight, void *hWndParent,
                                                       void *hInstance, long lParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsIconic(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) long __stdcall DefFrameProcA(void *hWnd, void *hWndMDIClient,
                                                   unsigned int uMsg, unsigned int wParam,
                                                   long lParam);
__declspec(dllimport) long __stdcall DefMDIChildProcA(void *hWnd, unsigned int uMsg,
                                                      unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void *__stdcall CreateMenu(void);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                                unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) void *__stdcall GetSystemMenu(void *hWnd, int bRevert);
__declspec(dllimport) int __stdcall EnableMenuItem(void *hMenu, unsigned int uIDEnableItem,
                                                   unsigned int uEnable);
__declspec(dllimport) unsigned int __stdcall GetMenuState(void *hMenu, unsigned int uId,
                                                          unsigned int uFlags);
__declspec(dllimport) int __stdcall GetMenuStringA(void *hMenu, unsigned int uIDItem,
                                                   char *lpString, int nMaxCount,
                                                   unsigned int uFlag);
__declspec(dllimport) int __stdcall GetMenuItemRect(void *hWnd, void *hMenu, unsigned int uItem,
                                                    RECT *lprcItem);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long dwData,
                                                 unsigned long dwExtraInfo);

#define WM_INITMENUPOPUP 0x0117U
#define WM_ENTERIDLE 0x0121U
#define WM_SYSCOMMAND 0x0112U
#define SC_SIZE 0xF000U
#define SC_MOVE 0xF010U
#define SC_MAXIMIZE 0xF030U
#define SC_NEXTWINDOW 0xF040U
#define SC_CLOSE 0xF060U
#define SC_KEYMENU 0xF100U
#define SC_RESTORE 0xF120U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CLIPCHILDREN 0x02000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CHILD 0x40000000UL
#define SW_MAXIMIZE 3
#define SW_SHOW 5
#define SW_MINIMIZE 6
#define SW_RESTORE 9
#define SWP_NOSIZE 0x0001U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define PM_REMOVE 0x0001U
#define MF_GRAYED 0x0001U
#define MF_POPUP 0x0010U
#define VK_ESCAPE 0x1B
#define SCAN_ESCAPE 0x01
#define KEYEVENTF_KEYUP 0x0002UL
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define SCREEN_WIDTH 640UL
#define SCREEN_HEIGHT 480UL
#define NO_ITEM 0xFFFFFFFFU

/* How long a menu may stay open before the watcher closes it, and how often it looks. */
#define STUCK_LOOKS 40
#define LOOK_MS 50UL

/* What the program does the next time it is told that a menu is idle. */
typedef enum
{
    StepNone,
    StepLeave,
    StepPressAgain,
    StepPressTwice
} step_t;

static void *frame;
static void *bar;
static void *client;
static volatile step_t step;
static volatile int menu_open;
static volatile int stuck;
static volatile int done;

/* The menu open last, whether Restore is grayed as it opens, and what was found while it waited. */
static void *shown;
static int grays_restore;
static RECT shown_at;
static char close_words[32];
static unsigned int next_state;
static unsigned int restore_state;
static unsigned int move_state;
static unsigned int size_state;
static unsigned int maximize_state;

/* Where the menu was opened by a click. */
static unsigned long pressed_x;
static unsigned long pressed_y;

static int held_at(unsigned long line, int held)
{
    void *out = GetStdHandle(STD_OUTPUT_HANDLE);
    char number[11];

    if (!held) {
        app_dec(line, number);
        app_write_text(out, "line ");
        app_write_text(out, number);
        app_write_text(out, " did not hold\r\n");
    }

    return held;
}

#define HELD(condition) held_at(__LINE__, (condition) != 0)

static void escape(void)
{
    int times;

    /* From the frame's bar the first closes the popup, and the second leaves the bar. */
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

static void look_at_menu(void)
{
    GetWindowRect(FindWindowA("#32768", 0), &shown_at);
    close_words[0] = '\0';
    GetMenuStringA(shown, SC_CLOSE, close_words, sizeof(close_words), 0);
    next_state = GetMenuState(shown, SC_NEXTWINDOW, 0);
    restore_state = GetMenuState(shown, SC_RESTORE, 0);
    move_state = GetMenuState(shown, SC_MOVE, 0);
    size_state = GetMenuState(shown, SC_SIZE, 0);
    maximize_state = GetMenuState(shown, SC_MAXIMIZE, 0);
}

static void take_step(void)
{
    step_t now = step;

    step = StepNone;
    if (now != StepNone) {
        look_at_menu();
    }
    if (now == StepLeave) {
        escape();
    } else if (now == StepPressAgain) {
        /* Further from the first press than a double click's second may be, and on no button. */
        click_at(pressed_x - 30, pressed_y);
    } else if (now == StepPressTwice) {
        click_at(pressed_x, pressed_y);
    }
}

/* Whether the message was about a menu that opens or waits, and is done with. */
static int hear(unsigned int message, unsigned int wparam)
{
    if (message == WM_INITMENUPOPUP) {
        shown = (void *) wparam;
        if (grays_restore) {
            EnableMenuItem(shown, SC_RESTORE, MF_GRAYED);
        }
    }
    if (message == WM_ENTERIDLE) {
        take_step();
        return 1;
    }

    return 0;
}

static long __stdcall frame_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    return hear(message, wparam) ? 0 : DefFrameProcA(hwnd, client, message, wparam, lparam);
}

static long __stdcall child_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    return hear(message, wparam) ? 0 : DefMDIChildProcA(hwnd, message, wparam, lparam);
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

static void *make(const char *title)
{
    return CreateMDIWindowA("F95_ICON_C", title, 0, 10, 10, 200, 120, client, GetModuleHandleA(0),
                            0);
}

/* A child's menu opened as Alt and the minus key open it; whether it opened, and ended by itself. */
static int by_keys(void *child)
{
    int before = stuck;

    shown = 0;
    step = StepLeave;
    menu_open = 1;
    SendMessageA(child, WM_SYSCOMMAND, SC_KEYMENU, '-');
    menu_open = 0;
    pump();

    return shown != 0 && step == StepNone && stuck == before;
}

/* The same by a click at a point, @p first what is done while the menu waits. */
static int by_click(unsigned long x, unsigned long y, step_t first)
{
    int before = stuck;

    pressed_x = x;
    pressed_y = y;
    shown = 0;
    step = first;
    menu_open = 1;
    click_at(x, y);
    pump();
    menu_open = 0;

    return shown != 0 && step == StepNone && stuck == before;
}

/*
 * By a click on the child's icon, each further along it than the last, or it
 * would be the second press of a double click.
 */
static int by_icon(void *child, step_t first)
{
    static unsigned long along = 10;
    RECT icon;

    along += 14;
    GetWindowRect(child, &icon);

    return by_click((unsigned long) icon.left + along, (unsigned long) icon.top + 10, first);
}

static void move_to(void *child, int x, int y)
{
    SetWindowPos(child, 0, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    pump();
}

static unsigned long check_words(void)
{
    void *child = make("words");
    int ok = HELD(by_keys(child)) && HELD(app_text_equal(close_words, "&Close\tCtrl+F4")) &&
             HELD(next_state != NO_ITEM);

    DestroyWindow(child);
    pump();

    return ok ? APP_GUI_ICON_MENU_WORDS : 0;
}

static unsigned long check_picture(void)
{
    void *child = make("picture");
    void *menu;
    int ok;

    ShowWindow(child, SW_MAXIMIZE);
    pump();
    menu = GetSystemMenu(child, 0);
    EnableMenuItem(menu, SC_RESTORE, MF_GRAYED);
    EnableMenuItem(menu, SC_MOVE, 0);
    EnableMenuItem(menu, SC_SIZE, 0);
    EnableMenuItem(menu, SC_MAXIMIZE, 0);
    ok = HELD(by_keys(child)) && HELD(shown == menu) && HELD((restore_state & MF_GRAYED) == 0) &&
         HELD((move_state & MF_GRAYED) != 0) && HELD((size_state & MF_GRAYED) != 0) &&
         HELD((maximize_state & MF_GRAYED) != 0);
    DestroyWindow(child);
    pump();

    return ok ? APP_GUI_ICON_MENU_PICTURE : 0;
}

static unsigned long check_closed(void)
{
    void *child = make("closed");
    RECT picture;

    ShowWindow(child, SW_MAXIMIZE);
    pump();
    GetMenuItemRect(frame, bar, 0, &picture);

    return HELD(by_click((unsigned long) picture.left + 8, (unsigned long) picture.top + 8,
                         StepPressTwice)) &&
                   HELD(!IsWindow(child))
               ? APP_GUI_ICON_MENU_CLOSED
               : 0;
}

static unsigned long check_place(void *child)
{
    RECT icon;
    int ok;

    move_to(child, 0, 250);
    GetWindowRect(child, &icon);
    ok = HELD(by_icon(child, StepLeave)) && HELD(shown_at.bottom == icon.top) &&
         HELD(shown_at.left == icon.left);
    move_to(child, 0, 0);
    GetWindowRect(child, &icon);
    ok = HELD(by_icon(child, StepLeave)) && HELD(shown_at.top == icon.bottom) && ok;

    return ok ? APP_GUI_ICON_MENU_PLACE : 0;
}

static unsigned long check_twice(void *child)
{
    int ok;

    grays_restore = 1;
    ok = HELD(by_icon(child, StepPressTwice)) && HELD((restore_state & MF_GRAYED) != 0) &&
         HELD(IsIconic(child));
    grays_restore = 0;
    ok = HELD(by_icon(child, StepPressTwice)) && HELD(!IsIconic(child)) && ok;
    ShowWindow(child, SW_MINIMIZE);
    pump();

    return ok ? APP_GUI_ICON_MENU_TWICE : 0;
}

static unsigned long check_again(void *child)
{
    return HELD(by_icon(child, StepPressAgain)) && HELD(IsIconic(child)) &&
                   HELD(!IsWindowVisible(FindWindowA("#32768", 0)))
               ? APP_GUI_ICON_MENU_AGAIN
               : 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    CLIENTCREATESTRUCT create;
    unsigned long checks = 0;
    unsigned long id;
    void *instance = GetModuleHandleA(0);
    void *window_menu = CreatePopupMenu();
    void *watcher;
    void *icon;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) frame_proc;
    window_class.hInstance = instance;
    window_class.lpszClassName = "F95_ICON_F";
    RegisterClassA(&window_class);
    window_class.lpfnWndProc = (void *) child_proc;
    window_class.lpszClassName = "F95_ICON_C";
    RegisterClassA(&window_class);

    bar = CreateMenu();
    AppendMenuA(window_menu, 0, 110, "&Tile");
    AppendMenuA(bar, MF_POPUP, (unsigned int) window_menu, "&Window");
    frame = CreateWindowExA(0, "F95_ICON_F", "frame", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 20, 20,
                            560, 400, 0, bar, instance, 0);
    create.hWindowMenu = window_menu;
    create.idFirstChild = 200;
    client = CreateWindowExA(0, "MDICLIENT", 0, WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 0, 0,
                             frame, (void *) 1, instance, &create);
    ShowWindow(frame, SW_SHOW);
    pump();

    watcher = CreateThread(0, 0, (void *) watch, 0, 0, &id);
    if (HELD(frame != 0 && client != 0 && watcher != 0)) {
        checks |= check_words();
        checks |= check_picture();
        checks |= check_closed();
        icon = make("icon");
        ShowWindow(icon, SW_MINIMIZE);
        pump();
        checks |= check_place(icon);
        checks |= check_twice(icon);
        checks |= check_again(icon);
    }
    done = 1;
    WaitForSingleObject(watcher, 5000);
    CloseHandle(watcher);
    DestroyWindow(frame);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
