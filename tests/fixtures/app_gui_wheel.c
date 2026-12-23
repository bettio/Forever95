/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Who hears the mouse's wheel, which came with Windows NT 4.0. The rules are
 * PROVISIONAL: none was measured on that system. A window holds a child, and
 * that one another; the innermost has the focus.
 *   - It gets the turn wherever the pointer is, and whoever holds the capture,
 *     with nothing asked on the way: 120 a notch in wParam's high word, the
 *     keys and buttons held in the low one, the pointer's place on the screen.
 *   - Turns that wait together are one; a key between two keeps them apart.
 *   - DefWindowProc sends it on to the parent, up to a window that wants it,
 *     and answers 0. A popup's owner is not its parent.
 *   - With no focus it is nobody's, hides nothing behind it and leaves the
 *     cursor as it is.
 *   - A menu and a window being moved have no use for it, and leave none; it
 *     selects nothing in a menu, and is no click that waits as one closes.
 *   - A wait for mouse buttons ends for it, and only a filter that reaches
 *     past a middle button's double click lets it through.
 *   - A window that does not know it stays still, its scroll bar too.
 *   - mouse_event turns the wheel between its buttons and its move.
 * It reports what it found in its exit status (ADR-029).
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
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    long x;
    long y;
} POINT;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) void *__stdcall LoadCursorA(void *hInstance, const char *lpCursorName);
__declspec(dllimport) void *__stdcall GetCursor(void);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) unsigned long __stdcall MsgWaitForMultipleObjects(
    unsigned long nCount, void **pHandles, int fWaitAll, unsigned long dwMilliseconds,
    unsigned long dwWakeMask);
__declspec(dllimport) unsigned long __stdcall GetQueueStatus(unsigned int flags);
__declspec(dllimport) int __stdcall GetSystemMetrics(int nIndex);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) void *__stdcall SetActiveWindow(void *hWnd);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) void *__stdcall SetCapture(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseCapture(void);
__declspec(dllimport) int __stdcall SetScrollRange(void *hWnd, int nBar, int nMinPos, int nMaxPos,
                                                   int bRedraw);
__declspec(dllimport) int __stdcall GetScrollPos(void *hWnd, int nBar);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                                unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) int __stdcall TrackPopupMenu(void *hMenu, unsigned int uFlags, int x, int y,
                                                   int nReserved, void *hWnd, const RECT *prcRect);
__declspec(dllimport) int __stdcall DestroyMenu(void *hMenu);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long cButtons,
                                                 unsigned long dwExtraInfo);

#define WM_SETCURSOR 0x0020U
#define WM_MOUSEACTIVATE 0x0021U
#define WM_NCHITTEST 0x0084U
#define WM_KEYDOWN 0x0100U
#define WM_HSCROLL 0x0114U
#define WM_VSCROLL 0x0115U
#define WM_MENUSELECT 0x011FU
#define WM_ENTERIDLE 0x0121U
#define WM_MOUSEMOVE 0x0200U
#define WM_LBUTTONDOWN 0x0201U
#define WM_MBUTTONDBLCLK 0x0209U
#define WM_MOUSEWHEEL 0x020AU
#define WS_CHILD 0x40000000UL
#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_VSCROLL 0x00200000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SB_VERT 1
#define IDC_CROSS ((const char *) 32515)
#define SM_MOUSEWHEELPRESENT 75
#define QS_MOUSEBUTTON 0x0004U
#define QS_ALLINPUT 0x00FFU
#define WAIT_OBJECT_0 0UL
#define MF_STRING 0U
#define MK_LBUTTON 0x0001U
#define MK_SHIFT 0x0004U
#define MK_CONTROL 0x0008U
#define PM_NOREMOVE 0x0000U
#define PM_REMOVE 0x0001U
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_ESCAPE 0x1B
#define SCAN_ESCAPE 0x01
#define SCAN_CONTROL 0x1D
#define SCAN_SHIFT 0x2A
#define SCAN_Q 0x10
#define KEYEVENTF_KEYUP 0x0002UL
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_WHEEL 0x0800UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define SCREEN_WIDTH 640UL
#define SCREEN_HEIGHT 480UL

#define PACK(x, y) ((long) (((unsigned long) (unsigned short) (x)) | ((unsigned long) (y) << 16)))
/* wParam for a turn, with the keys held. */
#define TURNED(turn, keys) (((unsigned int) (unsigned short) (turn) << 16) | (keys))

/* A place of the innermost child's client, and one on no window of the program. */
#define INNER_X 30
#define INNER_Y 25
#define FAR_X 600
#define FAR_Y 440

static void *top;
static void *middle;
static void *inner;
static void *popup;
/* The window that takes the wheel for itself; the others pass on it. */
static void *taker;
/* What an open menu gets, once: a turn before Escape, one after it, or Escape alone. */
static int menu_gets;
static int items_selected;

#define MENU_TURN_FIRST 1
#define MENU_TURN_LAST 2
#define MENU_ESCAPE 3

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wparam;
    long lparam;
} Heard;

#define HEARD_MOST 16

static Heard heard[HEARD_MOST];
static int heard_count;
static int asked;

static void turn(int by)
{
    mouse_event(MOUSEEVENTF_WHEEL, 0, 0, (unsigned long) by, 0);
}

static void key(unsigned char vk, unsigned char scan, int up)
{
    keybd_event(vk, scan, up ? KEYEVENTF_KEYUP : 0, 0);
}

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    switch (message) {
    case WM_NCHITTEST:
    case WM_SETCURSOR:
    case WM_MOUSEACTIVATE:
        asked++;
        break;
    case WM_KEYDOWN:
    case WM_HSCROLL:
    case WM_VSCROLL:
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_MOUSEWHEEL:
        if (heard_count < HEARD_MOST) {
            Heard now = {hwnd, message, wparam, lparam};

            heard[heard_count] = now;
        }
        heard_count++;
        if (message == WM_MOUSEWHEEL && hwnd == taker) {
            return 5;
        }
        break;
    case WM_MENUSELECT:
        /* One that names no item says that the menu closed. */
        items_selected += (wparam >> 16) != 0xFFFFU;
        break;
    case WM_ENTERIDLE:
        /* The menu is up and waits. */
        if (menu_gets != 0) {
            int gets = menu_gets;

            menu_gets = 0;
            asked = 0;
            if (gets == MENU_TURN_FIRST) {
                turn(120);
            }
            key(VK_ESCAPE, SCAN_ESCAPE, 0);
            if (gets == MENU_TURN_LAST) {
                turn(120);
            }
        }
        break;
    default:
        break;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* Takes what waits, and dispatches it. */
static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static void clear(void)
{
    pump();
    app_fill(heard, 0, sizeof(heard));
    heard_count = 0;
    asked = 0;
}

static int is_heard(int at, void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    return heard[at].hwnd == hwnd && heard[at].message == message && heard[at].wparam == wparam &&
           heard[at].lparam == lparam;
}

static int turns_heard(void)
{
    int turns = 0;

    for (int at = 0; at < heard_count && at < HEARD_MOST; at++) {
        turns += heard[at].message == WM_MOUSEWHEEL;
    }

    return turns;
}

static void go_to(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE,
                ((unsigned long) x * 65536UL + SCREEN_WIDTH - 1) / SCREEN_WIDTH,
                ((unsigned long) y * 65536UL + SCREEN_HEIGHT - 1) / SCREEN_HEIGHT, 0, 0);
    pump();
}

/* The pointer brought over the innermost child; where that is on the screen. */
static long go_to_inner(void)
{
    POINT place = {INNER_X, INNER_Y};

    ClientToScreen(inner, &place);
    go_to(place.x, place.y);

    return PACK(place.x, place.y);
}

/* Far from every window, with the focus on @p focused, which @p takes the wheel or not. */
static void ready(void *focused, void *takes)
{
    SetActiveWindow(top);
    SetFocus(focused);
    taker = takes;
    go_to(FAR_X, FAR_Y);
    clear();
}

static unsigned long check_focus(void)
{
    unsigned long checks = 0;

    ready(inner, inner);
    turn(120);
    pump();
    if (heard_count == 1 && asked == 0 &&
        is_heard(0, inner, WM_MOUSEWHEEL, TURNED(120, 0), PACK(FAR_X, FAR_Y))) {
        checks |= APP_GUI_WHEEL_FOCUS;
    }

    clear();
    SetCapture(top);
    turn(120);
    pump();
    if (turns_heard() == 1 && heard[0].hwnd == inner) {
        checks |= APP_GUI_WHEEL_CAPTURED;
    }
    ReleaseCapture();

    return checks;
}

static unsigned long check_keys(void)
{
    long place;
    int ok;

    ready(inner, inner);
    place = go_to_inner();
    key(VK_SHIFT, SCAN_SHIFT, 0);
    key(VK_CONTROL, SCAN_CONTROL, 0);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    clear();
    turn(-120);
    pump();
    ok = heard_count == 1 && is_heard(0, inner, WM_MOUSEWHEEL,
                                      TURNED(-120, MK_LBUTTON | MK_SHIFT | MK_CONTROL), place);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    key(VK_CONTROL, SCAN_CONTROL, 1);
    key(VK_SHIFT, SCAN_SHIFT, 1);

    return ok ? APP_GUI_WHEEL_KEYS : 0;
}

/* Three parts of a notch, a notch there and back, and two notches with a key between. */
static unsigned long check_joined(void)
{
    long place = PACK(FAR_X, FAR_Y);
    int ok;

    ready(inner, inner);
    turn(40);
    turn(50);
    turn(30);
    pump();
    ok = heard_count == 1 && is_heard(0, inner, WM_MOUSEWHEEL, TURNED(120, 0), place);

    clear();
    turn(120);
    turn(-120);
    pump();
    ok = ok && heard_count == 1 && is_heard(0, inner, WM_MOUSEWHEEL, TURNED(0, 0), place);

    clear();
    turn(120);
    key('Q', SCAN_Q, 0);
    turn(240);
    pump();
    ok = ok && heard_count == 3 && is_heard(0, inner, WM_MOUSEWHEEL, TURNED(120, 0), place) &&
         heard[1].message == WM_KEYDOWN &&
         is_heard(2, inner, WM_MOUSEWHEEL, TURNED(240, 0), place);
    key('Q', SCAN_Q, 1);

    return ok ? APP_GUI_WHEEL_JOINED : 0;
}

static unsigned long check_parents(void)
{
    long place = PACK(FAR_X, FAR_Y);
    unsigned int turned = TURNED(-240, 0);
    unsigned long checks = 0;

    ready(inner, top);
    turn(-240);
    pump();
    if (heard_count == 3 && is_heard(0, inner, WM_MOUSEWHEEL, turned, place) &&
        is_heard(1, middle, WM_MOUSEWHEEL, turned, place) &&
        is_heard(2, top, WM_MOUSEWHEEL, turned, place) &&
        SendMessageA(inner, WM_MOUSEWHEEL, turned, place) == 0) {
        taker = middle;
        clear();
        turn(-240);
        pump();
        if (turns_heard() == 2 && heard[1].hwnd == middle) {
            checks |= APP_GUI_WHEEL_PARENT;
        }
    }

    popup = CreateWindowExA(0, "F95_WHEEL", "", WS_POPUP | WS_VISIBLE, 400, 60, 100, 100, top, 0,
                            GetModuleHandleA(0), 0);
    ready(popup, 0);
    SetActiveWindow(popup);
    SetFocus(popup);
    clear();
    turn(120);
    pump();
    if (popup != 0 && heard_count == 1 && heard[0].hwnd == popup) {
        checks |= APP_GUI_WHEEL_POPUP;
    }
    DestroyWindow(popup);

    return checks;
}

/* The key behind the turn is the active window's, as a system key. */
static unsigned long check_no_focus(void)
{
    MSG message;
    void *cross = LoadCursorA(0, IDC_CROSS);
    int ok;

    ready(inner, 0);
    go_to_inner();
    SetFocus(0);
    clear();
    ok = GetCursor() == cross;
    turn(120);
    key('Q', SCAN_Q, 0);
    ok = PeekMessageA(&message, 0, 0, 0, PM_NOREMOVE) && message.hwnd == top &&
         message.wParam == 'Q' && GetCursor() == cross && ok;
    key('Q', SCAN_Q, 1);
    pump();

    return ok && turns_heard() == 0 ? APP_GUI_WHEEL_NO_FOCUS : 0;
}

/*
 * A menu opened under the resting pointer, over a window of the program, and
 * closed by Escape. The answer is how often that window was asked where the
 * pointer is since the menu waited.
 */
static int open_menu(void *menu, int gets)
{
    POINT place = {INNER_X, INNER_Y};
    int hits;

    ready(inner, inner);
    go_to_inner();
    ClientToScreen(inner, &place);
    clear();
    items_selected = 0;
    menu_gets = gets;
    TrackPopupMenu(menu, 0, place.x - 10, place.y - 10, 0, top, 0);
    hits = asked;
    key(VK_ESCAPE, SCAN_ESCAPE, 1);
    pump();

    return menu_gets == 0 ? hits : -1;
}

static unsigned long check_menu(void)
{
    void *menu = CreatePopupMenu();
    int plain;
    int ok;

    AppendMenuA(menu, MF_STRING, 1, "One");
    AppendMenuA(menu, MF_STRING, 2, "Two");
    plain = open_menu(menu, MENU_ESCAPE);
    ok = plain > 0 && items_selected == 0;
    ok = ok && open_menu(menu, MENU_TURN_FIRST) == plain && items_selected == 0 &&
         turns_heard() == 0;
    /* What waits behind the key that closes it is the window's again. */
    ok = ok && open_menu(menu, MENU_TURN_LAST) == plain && turns_heard() == 1;
    DestroyMenu(menu);

    return ok ? APP_GUI_WHEEL_MENU : 0;
}

static unsigned long check_move(void)
{
    RECT before;
    RECT after;

    ready(inner, inner);
    GetWindowRect(top, &before);
    go_to(before.left + 100, before.top + 12);
    clear();
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    turn(120);
    mouse_event(MOUSEEVENTF_MOVE, 10, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    pump();
    GetWindowRect(top, &after);

    return after.left == before.left + 20 && turns_heard() == 0 ? APP_GUI_WHEEL_MOVE : 0;
}

static unsigned long check_wait(void)
{
    MSG message;
    unsigned long before;
    unsigned long status;
    unsigned long waited;
    int hidden;
    int looked;
    int taken;

    ready(inner, inner);
    GetQueueStatus(QS_ALLINPUT);
    before = GetQueueStatus(QS_ALLINPUT);
    turn(120);
    /* The wait first: a look at the queue's state makes all it holds old. */
    waited = MsgWaitForMultipleObjects(0, 0, 0, 0, QS_MOUSEBUTTON);
    status = GetQueueStatus(QS_ALLINPUT);
    hidden = !PeekMessageA(&message, 0, WM_MOUSEMOVE, WM_MBUTTONDBLCLK, PM_REMOVE);
    looked = PeekMessageA(&message, 0, WM_MOUSEMOVE, WM_MOUSEWHEEL, PM_NOREMOVE) &&
             message.hwnd == inner && message.message == WM_MOUSEWHEEL &&
             message.wParam == TURNED(120, 0);
    taken = PeekMessageA(&message, 0, WM_MOUSEMOVE, WM_MOUSEWHEEL, PM_REMOVE) &&
            message.message == WM_MOUSEWHEEL;

    return before == 0 && status == (QS_MOUSEBUTTON << 16 | QS_MOUSEBUTTON) &&
                   waited == WAIT_OBJECT_0 && hidden && looked && taken &&
                   !PeekMessageA(&message, 0, 0, 0, PM_REMOVE)
               ? APP_GUI_WHEEL_WAIT
               : 0;
}

static unsigned long check_still(void)
{
    ready(middle, 0);
    SetScrollRange(middle, SB_VERT, 0, 100, 0);
    turn(-120);
    pump();

    return heard_count == 2 && heard[0].hwnd == middle && heard[1].hwnd == top &&
                   turns_heard() == 2 && GetScrollPos(middle, SB_VERT) == 0
               ? APP_GUI_WHEEL_STILL
               : 0;
}

/* One call that presses, turns and moves, and the turn's own 16 bits. */
static unsigned long check_call(void)
{
    long place;
    long client = PACK(INNER_X, INNER_Y);
    int ok;

    ready(inner, inner);
    place = go_to_inner();
    clear();
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_WHEEL | MOUSEEVENTF_LEFTDOWN, 5, 0,
                (unsigned long) -40, 0);
    pump();
    ok = heard_count == 3 && is_heard(0, inner, WM_LBUTTONDOWN, MK_LBUTTON, client) &&
         is_heard(1, inner, WM_MOUSEWHEEL, TURNED(-40, MK_LBUTTON), place) &&
         is_heard(2, inner, WM_MOUSEMOVE, MK_LBUTTON, client + 10);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);

    clear();
    turn(0);
    turn(0x10000);
    pump();
    ok = ok && heard_count == 0;
    turn(0x10078);
    pump();

    return ok && heard_count == 1 && heard[0].wparam == TURNED(120, 0) ? APP_GUI_WHEEL_CALL : 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long checks = 0;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hCursor = LoadCursorA(0, IDC_CROSS);
    window_class.lpszClassName = "F95_WHEEL";
    RegisterClassA(&window_class);

    top = CreateWindowExA(0, "F95_WHEEL", "wheel", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 320,
                          240, 0, 0, GetModuleHandleA(0), 0);
    middle = CreateWindowExA(0, "F95_WHEEL", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL, 20, 20, 240,
                             160, top, 0, GetModuleHandleA(0), 0);
    inner = CreateWindowExA(0, "F95_WHEEL", "", WS_CHILD | WS_VISIBLE, 20, 20, 120, 80, middle, 0,
                            GetModuleHandleA(0), 0);
    if (top == 0 || middle == 0 || inner == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    checks |= check_focus();
    checks |= check_keys();
    checks |= check_joined();
    checks |= check_parents();
    checks |= check_no_focus();
    checks |= check_menu();
    checks |= check_move();
    checks |= check_wait();
    checks |= check_still();
    checks |= check_call();
    if (GetSystemMetrics(SM_MOUSEWHEELPRESENT) == 1) {
        checks |= APP_GUI_WHEEL_PRESENT;
    }

    DestroyWindow(top);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
