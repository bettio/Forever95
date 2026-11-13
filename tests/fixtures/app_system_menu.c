/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The system menu program: a window that never asks for its system menu,
 * worked with the mouse and keys as Q27KMENU works it, all queued before the
 * message loop runs. It refuses WM_CLOSE and reports in its exit status
 * (ADR-029):
 *   - a right press on the caption opens the system menu at the point, told
 *     with -1 in WM_INITMENUPOPUP's high word, and C chooses Close: a posted
 *     SC_CLOSE, then WM_CLOSE;
 *   - a press on the icon opens it as the icon's, with nothing selected, and
 *     a second press on the icon closes the window the same way, its release
 *     reaching nobody;
 *   - Esc twice closes a menu the icon opened and chooses nothing;
 *   - X chooses Maximize from the icon's menu, and the window is maximized;
 *   - every time it opens from the mouse, Restore is grayed and Close is the
 *     default;
 *   - from the keyboard, the window having no menu bar: Alt alone selects
 *     the system menu's place and Down opens it, Esc twice ends it; F10
 *     alone does the same, and F10 again ends it without opening it again
 *     as it is let go; Alt+Space opens it and R restores the window; Alt
 *     and a letter nothing names asks with WM_MENUCHAR and ends the loop,
 *     told twice; in the open popup such a letter asks too, naming the
 *     system menu's popup, and leaves the popup open, so that N then
 *     minimizes;
 *   - a popup of its own through TrackPopupMenu: Z, which no item names,
 *     asks with MF_POPUP alone and leaves it open, so that O then chooses
 *     One; K, which the window answers with MNC_CLOSE, ends it with nothing
 *     chosen;
 *   - Move from the keyboard: each arrow moves the window 9 pixels, telling
 *     WM_MOVING twice, Enter puts it there and Esc leaves it; Size: the
 *     first arrow on an axis picks the edge, the next one moves it.
 */

#include "app_checks.h"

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
    long x;
    long y;
} POINT;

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
    POINT pt;
} MSG;

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define SW_RESTORE 9
#define COLOR_WINDOW 5
#define WM_CLOSE 0x0010U
#define WM_TIMER 0x0113U
#define WM_SYSCOMMAND 0x0112U
#define WM_INITMENUPOPUP 0x0117U
#define WM_MENUSELECT 0x011FU
#define WM_NCLBUTTONUP 0x00A2U
#define WM_MENUCHAR 0x0120U
#define WM_ENTERMENULOOP 0x0211U
#define WM_EXITMENULOOP 0x0212U
#define WM_SIZING 0x0214U
#define WM_MOVING 0x0216U
#define WM_EXITSIZEMOVE 0x0232U
#define VK_RETURN 0x0D
#define VK_RIGHT 0x27
#define VK_MENU 0x12
#define VK_DOWN 0x28
#define VK_SPACE 0x20
#define VK_F10 0x79
#define KEYEVENTF_EXTENDEDKEY 0x0001UL
#define WM_NCRBUTTONUP 0x00A5U
#define SC_MAXIMIZE 0xF030U
#define SC_CLOSE 0xF060U
#define SC_RESTORE 0xF120U
#define SC_MINIMIZE 0xF020U
#define MF_STRING 0x0000U
#define TPM_RETURNCMD 0x0100U
#define MNC_CLOSE 1UL
#define ID_ONE 301
#define LOW_FLAGS 0xFFFFU
#define MF_BYCOMMAND 0x0000U
#define VK_ESCAPE 0x1B
#define KEYEVENTF_KEYUP 0x0002UL
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_RIGHTDOWN 0x0008UL
#define MOUSEEVENTF_RIGHTUP 0x0010UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define END_TIMER 1
#define END_MS 300
#define LOG_CAP 200

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long dwData,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) int __stdcall IsZoomed(void *hWnd);
__declspec(dllimport) int __stdcall TranslateMessage(const MSG *lpMsg);
__declspec(dllimport) unsigned int __stdcall GetMenuState(void *hMenu, unsigned int uId,
                                                          unsigned int uFlags);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                               unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) int __stdcall DestroyMenu(void *hMenu);
__declspec(dllimport) int __stdcall TrackPopupMenu(void *hMenu, unsigned int uFlags, int x, int y,
                                                  int nReserved, void *hWnd, const RECT *prcRect);

/* A message the procedure was given, or (posted) one the loop retrieved. */
typedef struct
{
    int posted;
    unsigned int message;
    unsigned int wparam;
    long lparam;
} Entry;

static void *window;
static volatile int finished;
static Entry log_entries[LOG_CAP];
static int log_len;
static int states_right = 1;
static int popups;

static void log_message(int posted, unsigned int message, unsigned int wparam, long lparam)
{
    if (log_len < LOG_CAP) {
        Entry *entry = &log_entries[log_len++];

        entry->posted = posted;
        entry->message = message;
        entry->wparam = wparam;
        entry->lparam = lparam;
    }
}

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    switch (message) {
    case WM_TIMER:
        if (wparam == END_TIMER) {
            finished = 1;
            return 0;
        }
        break;
    case WM_CLOSE:
        log_message(0, message, wparam, lparam);
        return 0;
    case WM_INITMENUPOPUP:
        log_message(0, message, wparam, lparam);
        popups++;
        if (popups <= 4 && (GetMenuState((void *) wparam, SC_RESTORE, MF_BYCOMMAND) != 3 ||
                            GetMenuState((void *) wparam, SC_CLOSE, MF_BYCOMMAND) != 0x1000)) {
            states_right = 0;
        }
        break;
    case WM_MENUCHAR:
        log_message(0, message, wparam, lparam);
        /* K closes the menu: MNC_CLOSE in the high word. */
        if ((wparam & LOW_FLAGS) == 'k') {
            return (long) (MNC_CLOSE << 16);
        }
        break;
    case WM_MENUSELECT:
    case WM_MOVING:
    case WM_SIZING:
    case WM_EXITSIZEMOVE:
    case WM_ENTERMENULOOP:
    case WM_EXITMENULOOP:
    case WM_SYSCOMMAND:
    case WM_NCLBUTTONUP:
    case WM_NCRBUTTONUP:
        log_message(0, message, wparam, lparam);
        break;
    default:
        break;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static unsigned long absolute(long pixel, long extent)
{
    return ((unsigned long) pixel * 65536UL + 32768UL) / (unsigned long) extent;
}

static void click(long x, long y, unsigned long down, unsigned long up)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, absolute(x, 640), absolute(y, 480), 0,
                0);
    mouse_event(down, 0, 0, 0, 0);
    mouse_event(up, 0, 0, 0, 0);
}

static void left(long x, long y)
{
    click(x, y, MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP);
}

static void tap(unsigned char vk, unsigned char scan)
{
    keybd_event(vk, scan, 0, 0);
    keybd_event(vk, scan, KEYEVENTF_KEYUP, 0);
}

static void arrow(unsigned char vk, unsigned char scan)
{
    keybd_event(vk, scan, KEYEVENTF_EXTENDEDKEY, 0);
    keybd_event(vk, scan, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP, 0);
}

static void alt_with(unsigned char vk, unsigned char scan)
{
    keybd_event(VK_MENU, 0x38, 0, 0);
    tap(vk, scan);
    keybd_event(VK_MENU, 0x38, KEYEVENTF_KEYUP, 0);
}

/* Every logged message of a kind, whatever it carried. */
static int count_any(unsigned int message)
{
    int count = 0;
    int index;

    for (index = 0; index < log_len; index++) {
        if (log_entries[index].message == message) {
            count++;
        }
    }

    return count;
}

static int count_of(int posted, unsigned int message, unsigned int wparam, long lparam)
{
    int count = 0;
    int index;

    for (index = 0; index < log_len; index++) {
        const Entry *entry = &log_entries[index];

        if (entry->posted == posted && entry->message == message && entry->wparam == wparam &&
            entry->lparam == lparam) {
            count++;
        }
    }

    return count;
}

/* WM_MENUSELECTs for the system menu's place opened by the mouse: MF_MOUSESELECT|MF_SYSMENU. */
static int icon_selects(void)
{
    int count = 0;
    int index;

    for (index = 0; index < log_len; index++) {
        const Entry *entry = &log_entries[index];

        if (entry->message == WM_MENUSELECT && entry->wparam == 0xA0900000UL) {
            count++;
        }
    }

    return count;
}

/* WM_INITMENUPOPUPs that opened the system menu at a point: -1 in the high word. */
static int popup_at_point(void)
{
    int count = 0;
    int index;

    for (index = 0; index < log_len; index++) {
        if (log_entries[index].message == WM_INITMENUPOPUP &&
            log_entries[index].lparam == (long) 0xFFFF0000UL) {
            count++;
        }
    }

    return count;
}

/* WM_MENUSELECTs for the system menu's place from the keyboard: MF_SYSMENU, no MF_MOUSESELECT. */
static int armed_selects(void)
{
    int count = 0;
    int index;

    for (index = 0; index < log_len; index++) {
        if (log_entries[index].message == WM_MENUSELECT &&
            log_entries[index].wparam == 0x20900000UL) {
            count++;
        }
    }

    return count;
}

/* WM_SIZINGs naming @p edge. */
static int sizings_by(unsigned int edge)
{
    int count = 0;
    int index;

    for (index = 0; index < log_len; index++) {
        if (log_entries[index].message == WM_SIZING && log_entries[index].wparam == edge) {
            count++;
        }
    }

    return count;
}

/* The edge the last WM_SIZING named. */
static unsigned int last_sizing_edge(void)
{
    unsigned int edge = 0;
    int index;

    for (index = 0; index < log_len; index++) {
        if (log_entries[index].message == WM_SIZING) {
            edge = log_entries[index].wparam;
        }
    }

    return edge;
}

/* WM_INITMENUPOPUPs for the system menu opened as the icon's: TRUE in the high word. */
static int system_popups(void)
{
    int count = 0;
    int index;

    for (index = 0; index < log_len; index++) {
        if (log_entries[index].message == WM_INITMENUPOPUP &&
            log_entries[index].lparam == 0x00010000L) {
            count++;
        }
    }

    return count;
}

/* WM_MENUCHARs for @p letter naming @p flags. */
static int menu_chars_of(unsigned int letter, unsigned int flags)
{
    int count = 0;
    int index;

    for (index = 0; index < log_len; index++) {
        if (log_entries[index].message == WM_MENUCHAR &&
            (log_entries[index].wparam & LOW_FLAGS) == letter &&
            (log_entries[index].wparam >> 16) == flags) {
            count++;
        }
    }

    return count;
}

/*
 * WM_MENUCHAR for q, naming the system menu, as the window has no bar, when
 * the only others are z's from the open system popup and z's and k's from
 * the popup of its own.
 */
static int menu_chars(void)
{
    int count = menu_chars_of('q', 0x2000U);
    int others = menu_chars_of('z', 0x2010U) + menu_chars_of('z', 0x0010U) +
                 menu_chars_of('k', 0x0010U);

    return count + others == count_any(WM_MENUCHAR) ? count : 0;
}

/* Non-client releases that reached the window: the menus take every one. */
static int releases(void)
{
    int count = 0;
    int index;

    for (index = 0; index < log_len; index++) {
        if (log_entries[index].message == WM_NCLBUTTONUP ||
            log_entries[index].message == WM_NCRBUTTONUP) {
            count++;
        }
    }

    return count;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    MSG message;
    RECT rect;
    unsigned long bits = 0;
    long icon_x;
    long icon_y;
    void *popup;
    int ignored;
    int closed;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_SYSMENU";
    RegisterClassA(&window_class);

    window = CreateWindowExA(0, "F95_SYSMENU", "system", WS_OVERLAPPEDWINDOW, 40, 40, 360, 260, 0,
                             0, GetModuleHandleA(0), 0);
    if (window == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    ShowWindow(window, SW_SHOW);

    GetWindowRect(window, &rect);
    icon_x = rect.left + 13;
    icon_y = rect.top + 13;
    click(rect.left + 120, rect.top + 12, MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP);
    tap('C', 0x2E);
    left(icon_x, icon_y);
    left(icon_x, icon_y);
    /* A click in the client between the icon's gestures, so none is a double click. */
    left(rect.left + 200, rect.top + 150);
    left(icon_x, icon_y);
    tap(VK_ESCAPE, 0x01);
    tap(VK_ESCAPE, 0x01);
    left(rect.left + 200, rect.top + 150);
    left(icon_x, icon_y);
    tap('X', 0x2D);
    tap(VK_MENU, 0x38);
    keybd_event(VK_DOWN, 0x50, KEYEVENTF_EXTENDEDKEY, 0);
    keybd_event(VK_DOWN, 0x50, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP, 0);
    tap(VK_ESCAPE, 0x01);
    tap(VK_ESCAPE, 0x01);
    tap(VK_F10, 0x44);
    tap(VK_F10, 0x44);
    alt_with(VK_SPACE, 0x39);
    tap('R', 0x13);
    alt_with('Q', 0x10);
    alt_with(VK_SPACE, 0x39);
    tap('M', 0x32);
    arrow(VK_RIGHT, 0x4D);
    arrow(VK_RIGHT, 0x4D);
    arrow(VK_RIGHT, 0x4D);
    tap(VK_RETURN, 0x1C);
    alt_with(VK_SPACE, 0x39);
    tap('M', 0x32);
    arrow(VK_DOWN, 0x50);
    arrow(VK_DOWN, 0x50);
    tap(VK_ESCAPE, 0x01);
    alt_with(VK_SPACE, 0x39);
    tap('S', 0x1F);
    arrow(VK_RIGHT, 0x4D);
    arrow(VK_RIGHT, 0x4D);
    arrow(VK_DOWN, 0x50);
    tap(VK_RETURN, 0x1C);
    alt_with(VK_SPACE, 0x39);
    tap('Z', 0x2C);
    tap('N', 0x31);
    SetTimer(window, END_TIMER, END_MS, 0);

    while (!finished && GetMessageA(&message, 0, 0, 0) > 0) {
        if (message.message == WM_SYSCOMMAND) {
            log_message(1, message.message, message.wParam, message.lParam);
        }
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    /* N minimized it: back where the moves and sizes left it. */
    ShowWindow(window, SW_RESTORE);

    /* A popup of its own: Z, answered 0, leaves it open for O; K's MNC_CLOSE ends it. */
    popup = CreatePopupMenu();
    AppendMenuA(popup, MF_STRING, ID_ONE, "&One");
    tap('Z', 0x2C);
    tap('O', 0x18);
    ignored = TrackPopupMenu(popup, TPM_RETURNCMD, 100, 100, 0, window, 0);
    /* O again: it chooses One only if K left the popup open. */
    tap('K', 0x25);
    tap('O', 0x18);
    closed = TrackPopupMenu(popup, TPM_RETURNCMD, 100, 100, 0, window, 0);
    DestroyMenu(popup);

    if (popup_at_point() == 1) {
        bits |= APP_SYSTEM_MENU_CAPTION;
    }
    if (icon_selects() == 3) {
        bits |= APP_SYSTEM_MENU_ICON;
    }
    if (count_of(1, WM_SYSCOMMAND, SC_CLOSE, 0) == 2 && count_of(0, WM_CLOSE, 0, 0) == 2 &&
        releases() == 0) {
        bits |= APP_SYSTEM_MENU_CLOSE;
    }
    if (count_of(1, WM_SYSCOMMAND, SC_MAXIMIZE, 0) == 1) {
        bits |= APP_SYSTEM_MENU_CHOICE;
    }
    /* Six from the mouse and Down, three for Move and Size, Z's, and its own popup twice. */
    if (states_right && popups == 6 + 3 + 1 + 2) {
        bits |= APP_SYSTEM_MENU_STATES;
    }
    /*
     * The place selected from the keyboard: by Esc in the icon's menu and in
     * Down's, by Alt, F10 and Alt+Space, then by the three Alt+Spaces for
     * Move and Size and the one for Z; opened as the system menu by the icon
     * three times, by Down and by the five Alt+Spaces.
     */
    if (armed_selects() == 5 + 3 + 1 && system_popups() == 5 + 3 + 1) {
        bits |= APP_SYSTEM_MENU_KEYS;
    }
    if (count_of(1, WM_SYSCOMMAND, SC_RESTORE, 0) == 1 && !IsZoomed(window)) {
        bits |= APP_SYSTEM_MENU_KEY_CHOICE;
    }
    /*
     * Eight loops before the moves: four from the mouse, Alt, F10, Alt+Space, Alt+Q, ended
     * twice; three for Move and Size, the one for Z, and its own popup's two.
     */
    if (count_any(WM_ENTERMENULOOP) == 8 + 3 + 1 + 2 &&
        count_any(WM_EXITMENULOOP) == 9 + 3 + 1 + 2 &&
        menu_chars() == 1) {
        bits |= APP_SYSTEM_MENU_KEY_ENDS;
    }
    GetWindowRect(window, &rect);
    /* Three arrows moved it 27 pixels, two told twice each before Esc left it. */
    if (count_any(WM_MOVING) == 3 * 2 + 2 * 2 && count_any(WM_EXITSIZEMOVE) == 3 &&
        rect.left == 67 && rect.top == 40) {
        bits |= APP_SYSTEM_MENU_KEY_MOVE;
    }
    /* Right picks the right edge, Right moves it 9, Down picks the bottom, which stays. */
    if (sizings_by(2) == 4 && sizings_by(8) == 2 && last_sizing_edge() == 8 &&
        rect.right == 436 && rect.bottom == 300) {
        bits |= APP_SYSTEM_MENU_KEY_SIZE;
    }
    /* Z, which no item names, left the popup open: N then chose Minimize. */
    if (menu_chars_of('z', 0x2010U) == 1 && count_of(1, WM_SYSCOMMAND, SC_MINIMIZE, 0) == 1) {
        bits |= APP_SYSTEM_MENU_POPUP_CHAR;
    }
    /* Its own popup: Z asked as a plain popup's and O chose One; K closed it with nothing. */
    if (ignored == ID_ONE && closed == 0 && menu_chars_of('z', 0x0010U) == 1 &&
        menu_chars_of('k', 0x0010U) == 1) {
        bits |= APP_SYSTEM_MENU_OWN_POPUP;
    }

    DestroyWindow(window);
    ExitProcess(APP_CHECKS_STATUS(bits));
}
