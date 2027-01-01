/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What PeekMessageA sees of input it is not to remove. An MFC program waits
 * this way: it calls GetMessageA only once such a look has found something.
 *   - A press on a child of a window that is not active is seen as the message
 *     it will be, as often as it is looked at, the button itself not among the
 *     keys held; the child is asked where the pointer is and nothing more
 *     happens.
 *   - It is still there to be taken, and only then are the parent and the
 *     activation asked, the cursor set and the button down, in the message and
 *     for GetKeyState.
 *   - A second press is seen as the double click it will be taken as.
 *   - A press on the frame is seen as the frame's message.
 *   - Its window is decided again as it is taken: a capture set after the look
 *     has it.
 *   - A press over a disabled window comes to nothing and hides nothing.
 *   - A key is seen, and GetKeyState hears of it only once it is taken; Tab
 *     with Alt down, which switches windows, is no program's to see.
 *   - What a filter refuses hides nothing behind it, and stays for a look
 *     that asks for it, in its place.
 *   - A wait for input is over once there is some to take: a click on the bare
 *     desktop, no window's, hides nothing behind it; another thread's click
 *     does until that thread has taken it.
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
    long x;
    long y;
} POINT;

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
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) unsigned long __stdcall MsgWaitForMultipleObjects(
    unsigned long nCount, void **pHandles, int fWaitAll, unsigned long dwMilliseconds,
    unsigned long dwWakeMask);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall GetActiveWindow(void);
__declspec(dllimport) void *__stdcall SetActiveWindow(void *hWnd);
__declspec(dllimport) int __stdcall EnableWindow(void *hWnd, int bEnable);
__declspec(dllimport) void *__stdcall SetCapture(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseCapture(void);
__declspec(dllimport) short __stdcall GetKeyState(int nVirtKey);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long cButtons,
                                                 unsigned long dwExtraInfo);

#define WM_SETCURSOR 0x0020U
#define WM_MOUSEACTIVATE 0x0021U
#define WM_NCHITTEST 0x0084U
#define WM_NCLBUTTONDOWN 0x00A1U
#define WM_KEYDOWN 0x0100U
#define WM_KEYUP 0x0101U
#define WM_SYSKEYDOWN 0x0104U
#define WM_MOUSEMOVE 0x0200U
#define WM_LBUTTONDOWN 0x0201U
#define WM_LBUTTONUP 0x0202U
#define WM_LBUTTONDBLCLK 0x0203U
#define WM_PARENTNOTIFY 0x0210U
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define CS_DBLCLKS 0x0008UL
#define HTCAPTION 2U
#define MA_NOACTIVATE 3
#define SW_SHOWNOACTIVATE 4
#define QS_KEY 0x0001UL
#define WAIT_TIMEOUT 258UL
#define MK_LBUTTON 1U
#define PM_NOREMOVE 0x0000U
#define PM_REMOVE 0x0001U
#define VK_LBUTTON 0x01
#define VK_TAB 0x09
#define VK_MENU 0x12
#define SCAN_TAB 0x0F
#define SCAN_ALT 0x38
#define SCAN_Q 0x10
#define KEYEVENTF_KEYUP 0x0002UL
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define SCREEN_WIDTH 640UL
#define SCREEN_HEIGHT 480UL

/* The place pressed, in the child's client. */
#define PLACE_X 12
#define PLACE_Y 9
#define PLACE ((long) PLACE_Y << 16 | PLACE_X)

static void *first;
static void *second;
static void *kid;
/* Another thread's window, and what that thread does with its input. */
static void *volatile theirs;
static volatile int they_show;
static volatile int they_take;

/* What the windows were asked and told since the counts were cleared. */
static int hit_tests;
static int others;

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_NCHITTEST) {
        hit_tests++;
    }
    if (message == WM_SETCURSOR || message == WM_MOUSEACTIVATE || message == WM_PARENTNOTIFY) {
        others++;
    }
    /* A click on the other thread's window leaves the focus, and so the keys, where they are. */
    if (message == WM_MOUSEACTIVATE && hwnd == theirs) {
        return MA_NOACTIVATE;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void clear_counts(void)
{
    hit_tests = 0;
    others = 0;
}

/* Takes what waits, and dispatches it. */
static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static void move_to(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE,
                ((unsigned long) x * 65536UL + SCREEN_WIDTH - 1) / SCREEN_WIDTH,
                ((unsigned long) y * 65536UL + SCREEN_HEIGHT - 1) / SCREEN_HEIGHT, 0, 0);
}

/* The pointer brought to a place on the screen, and the move taken. */
static void go_to(long x, long y)
{
    move_to(x, y);
    pump();
}

static void go_to_place(void)
{
    POINT place = {PLACE_X, PLACE_Y};

    ClientToScreen(kid, &place);
    go_to(place.x, place.y);
}

static void press(void)
{
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
}

static void let_go(void)
{
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

/* One look for messages from one kind to another, or one taken: 0 when there is none. */
static unsigned int peek_for(MSG *message, unsigned int from, unsigned int to, unsigned int remove)
{
    app_fill(message, 0, sizeof(*message));

    return PeekMessageA(message, 0, from, to, remove) ? message->message : 0;
}

static unsigned int peek(MSG *message, unsigned int remove)
{
    return peek_for(message, 0, 0, remove);
}

static int is_place(const MSG *message, void *hwnd, unsigned int kind, unsigned int keys)
{
    return message->hwnd == hwnd && message->message == kind && message->wParam == keys &&
           message->lParam == PLACE;
}

static int button_down(void)
{
    return GetKeyState(VK_LBUTTON) < 0;
}

static unsigned long check_press(void)
{
    unsigned long checks = 0;
    MSG looked;
    MSG again;
    MSG taken;

    SetActiveWindow(first);
    go_to_place();
    press();
    clear_counts();
    peek(&looked, PM_NOREMOVE);
    peek(&again, PM_NOREMOVE);
    if (is_place(&looked, kid, WM_LBUTTONDOWN, 0) && is_place(&again, kid, WM_LBUTTONDOWN, 0) &&
        hit_tests == 2 && others == 0 && GetActiveWindow() == first && !button_down()) {
        checks |= APP_GUI_PEEK_PRESS;
    }

    clear_counts();
    peek(&taken, PM_REMOVE);
    if (is_place(&taken, kid, WM_LBUTTONDOWN, MK_LBUTTON) && hit_tests == 1 && others >= 3 &&
        GetActiveWindow() == second && button_down()) {
        checks |= APP_GUI_PEEK_TAKEN;
    }
    let_go();
    pump();

    /* The next press is the double click's second, and stays that after a look. */
    press();
    peek(&looked, PM_NOREMOVE);
    peek(&taken, PM_REMOVE);
    if (is_place(&looked, kid, WM_LBUTTONDBLCLK, 0) &&
        is_place(&taken, kid, WM_LBUTTONDBLCLK, MK_LBUTTON)) {
        checks |= APP_GUI_PEEK_DOUBLE;
    }
    let_go();
    pump();

    return checks;
}

static unsigned long check_frame(void)
{
    MSG looked;
    MSG taken;
    POINT caption = {40, -9};

    ClientToScreen(second, &caption);
    go_to(caption.x, caption.y);
    press();
    peek(&looked, PM_NOREMOVE);
    peek(&taken, PM_REMOVE);
    let_go();
    pump();

    return looked.hwnd == second && looked.message == WM_NCLBUTTONDOWN &&
                   looked.wParam == HTCAPTION && looked.lParam == (caption.y << 16 | caption.x) &&
                   taken.message == WM_NCLBUTTONDOWN && taken.lParam == looked.lParam
               ? APP_GUI_PEEK_FRAME
               : 0;
}

static unsigned long check_window_again(void)
{
    MSG looked;
    MSG taken;

    go_to_place();
    press();
    peek(&looked, PM_NOREMOVE);
    SetCapture(first);
    peek(&taken, PM_REMOVE);
    ReleaseCapture();
    let_go();
    pump();

    return looked.hwnd == kid && taken.hwnd == first && taken.message == WM_LBUTTONDOWN
               ? APP_GUI_PEEK_AGAIN
               : 0;
}

static unsigned long check_disabled(void)
{
    MSG looked;
    unsigned int seen;

    /* The key typed behind the press is the other window's. */
    SetActiveWindow(first);
    go_to_place();
    EnableWindow(second, 0);
    clear_counts();
    press();
    let_go();
    keybd_event('Q', SCAN_Q, 0, 0);
    keybd_event('Q', SCAN_Q, KEYEVENTF_KEYUP, 0);
    seen = peek(&looked, PM_NOREMOVE);
    EnableWindow(second, 1);
    pump();

    return seen == WM_KEYDOWN && looked.wParam == 'Q' && hit_tests == 0 && others == 2
               ? APP_GUI_PEEK_DISABLED
               : 0;
}

static unsigned long check_keys(void)
{
    unsigned long checks = 0;
    MSG looked;
    MSG taken;
    int before;
    int after;

    SetActiveWindow(first);
    pump();
    keybd_event('Q', SCAN_Q, 0, 0);
    peek(&looked, PM_NOREMOVE);
    before = GetKeyState('Q') < 0;
    peek(&taken, PM_REMOVE);
    after = GetKeyState('Q') < 0;
    if (looked.message == WM_KEYDOWN && looked.wParam == 'Q' && looked.hwnd != 0 &&
        looked.hwnd == taken.hwnd && taken.message == WM_KEYDOWN &&
        looked.lParam == taken.lParam && !before && after) {
        checks |= APP_GUI_PEEK_KEY;
    }
    keybd_event('Q', SCAN_Q, KEYEVENTF_KEYUP, 0);
    pump();

    /* Alt is a program's to see; the Tab after it opens the switcher's box. */
    keybd_event(VK_MENU, SCAN_ALT, 0, 0);
    peek(&taken, PM_REMOVE);
    keybd_event(VK_TAB, SCAN_TAB, 0, 0);
    keybd_event(VK_TAB, SCAN_TAB, KEYEVENTF_KEYUP, 0);
    if (taken.message == WM_SYSKEYDOWN && taken.wParam == VK_MENU &&
        peek(&looked, PM_NOREMOVE) == 0) {
        checks |= APP_GUI_PEEK_SWITCH;
    }
    keybd_event(VK_MENU, SCAN_ALT, KEYEVENTF_KEYUP, 0);
    pump();

    return checks;
}

/*
 * Two moves, a key and a click, asked for by their kinds and not in the order
 * they came in. The button is let go over the bare desktop, and a look for
 * keys alone passes over that too: once the press has set the capture, the
 * release is the window's.
 */
static unsigned long check_filter(void)
{
    MSG message;
    int ok;

    SetActiveWindow(first);
    go_to(120, 100);
    move_to(130, 100);
    keybd_event('Q', SCAN_Q, 0, 0);
    press();
    keybd_event('Q', SCAN_Q, KEYEVENTF_KEYUP, 0);
    move_to(300, 400);
    let_go();

    ok = peek_for(&message, WM_KEYDOWN, WM_KEYUP, PM_NOREMOVE) == WM_KEYDOWN &&
         peek_for(&message, WM_KEYDOWN, WM_KEYUP, PM_REMOVE) == WM_KEYDOWN &&
         message.wParam == 'Q' &&
         peek_for(&message, WM_KEYDOWN, WM_KEYUP, PM_REMOVE) == WM_KEYUP &&
         peek_for(&message, WM_KEYDOWN, WM_KEYUP, PM_REMOVE) == 0 &&
         peek_for(&message, WM_LBUTTONDOWN, WM_LBUTTONDOWN, PM_REMOVE) == WM_LBUTTONDOWN &&
         message.hwnd == first;
    SetCapture(first);
    ok = ok && peek_for(&message, WM_LBUTTONUP, WM_LBUTTONUP, PM_NOREMOVE) == WM_LBUTTONUP &&
         peek_for(&message, WM_LBUTTONUP, WM_LBUTTONUP, PM_REMOVE) == WM_LBUTTONUP &&
         message.hwnd == first && peek(&message, PM_REMOVE) == WM_MOUSEMOVE && message.x == 130 &&
         peek(&message, PM_REMOVE) == WM_MOUSEMOVE && message.x == 300;
    ReleaseCapture();
    pump();

    return ok ? APP_GUI_PEEK_FILTER : 0;
}

static unsigned long __stdcall other_thread(void *unused)
{
    (void) unused;
    theirs = CreateWindowExA(0, "F95_PEEK_INPUT", "theirs", WS_OVERLAPPEDWINDOW, 330, 220, 240, 160,
                             0, 0, GetModuleHandleA(0), 0);
    ShowWindow(theirs, SW_SHOWNOACTIVATE);
    pump();
    they_show = 1;
    while (!they_take) {
        Sleep(10);
    }
    pump();
    they_take = 0;
    while (!they_take) {
        Sleep(10);
    }
    DestroyWindow(theirs);

    return 0;
}

/* A click at a place, and then a key, which goes to the window with the focus. */
static void click_and_type(long x, long y)
{
    move_to(x, y);
    press();
    let_go();
    keybd_event('Q', SCAN_Q, 0, 0);
}

static unsigned long wait_for_key(unsigned long milliseconds)
{
    return MsgWaitForMultipleObjects(0, 0, 0, milliseconds, QS_KEY);
}

static unsigned long check_wait(void)
{
    MSG message;
    void *thread;
    unsigned long id;
    int ok;

    SetActiveWindow(first);
    pump();
    click_and_type(600, 460);
    ok = wait_for_key(500) == 0 && peek(&message, PM_REMOVE) == WM_KEYDOWN && message.hwnd == first;
    keybd_event('Q', SCAN_Q, KEYEVENTF_KEYUP, 0);
    pump();

    thread = CreateThread(0, 0, (void *) other_thread, 0, 0, &id);
    while (!they_show) {
        Sleep(10);
    }
    click_and_type(450, 300);
    ok = ok && wait_for_key(100) == WAIT_TIMEOUT && peek(&message, PM_REMOVE) == 0;
    they_take = 1;
    ok = ok && wait_for_key(2000) == 0 && peek(&message, PM_REMOVE) == WM_KEYDOWN &&
         message.hwnd == first;
    keybd_event('Q', SCAN_Q, KEYEVENTF_KEYUP, 0);
    while (they_take) {
        Sleep(10);
    }
    they_take = 1;
    WaitForSingleObject(thread, 5000);
    CloseHandle(thread);
    pump();

    return ok ? APP_GUI_PEEK_WAIT : 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long checks = 0;
    void *instance = GetModuleHandleA(0);

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.style = CS_DBLCLKS;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.hInstance = instance;
    window_class.lpszClassName = "F95_PEEK_INPUT";
    RegisterClassA(&window_class);

    second = CreateWindowExA(0, "F95_PEEK_INPUT", "second", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 330,
                             20, 240, 160, 0, 0, instance, 0);
    kid = CreateWindowExA(0, "F95_PEEK_INPUT", "kid", WS_CHILD | WS_VISIBLE, 20, 20, 100, 60,
                          second, (void *) 1, instance, 0);
    first = CreateWindowExA(0, "F95_PEEK_INPUT", "first", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20,
                            240, 160, 0, 0, instance, 0);
    pump();

    if (first != 0 && second != 0 && kid != 0) {
        checks |= check_press();
        checks |= check_frame();
        checks |= check_window_again();
        checks |= check_disabled();
        checks |= check_keys();
        checks |= check_filter();
        checks |= check_wait();
    }

    DestroyWindow(first);
    DestroyWindow(second);
    pump();

    ExitProcess(APP_CHECKS_STATUS(checks));
}
