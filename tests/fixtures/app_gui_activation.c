/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Who takes the activation when the active window goes, as Q83ACT measured
 * it on Windows 95: the window that was active before it, whatever lies
 * between them in the stack, and never the topmost tool window shaped like
 * a taskbar that sits above everything. A destroyed popup's owner comes
 * before that window, even one never active (Q30DRAW). Disabling the active
 * window or sending it to the bottom keeps it active. With the window active
 * before gone too, the topmost window that is no tool window takes it, and
 * with none left the shell's desktop, as Explorer's did when a program
 * started from the Run box closed (Q95LNCH, Q100RUNB); but the taskbar, once
 * the last window is minimized (Q121ACT).
 *
 * Then how a window comes to have it: one brought to the top is activated
 * before anything of it is drawn, and one pressed on its caption as the press
 * is handled, where a press inside it does so before. How a child with the
 * focus leaves it as it is destroyed, to a parent that gives it back. And
 * that Alt+F4 closes the active window, whichever window is given the key.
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

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) long __stdcall RegisterShellHook(void *hwnd, unsigned long fn);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall EnableWindow(void *hWnd, int bEnable);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) void *__stdcall GetFocus(void);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long cButtons,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);

#define WM_DESTROY 0x0002U
#define WM_ACTIVATE 0x0006U
#define WM_SETFOCUS 0x0007U
#define WM_ERASEBKGND 0x0014U
#define WM_MOUSEACTIVATE 0x0021U
#define WM_NCPAINT 0x0085U
#define WM_NCLBUTTONDOWN 0x00A1U
#define WM_SYSKEYDOWN 0x0104U
#define WM_SYSCOMMAND 0x0112U
#define WM_LBUTTONDOWN 0x0201U
#define SC_CLOSE 0xF060U
#define VK_F4 0x73U
#define ALT_HELD 0x20000000L
#define CS_NOCLOSE 0x0200UL
#define MA_ACTIVATE 1
#define MA_NOACTIVATE 3
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define SCREEN_WIDTH 640UL
#define SCREEN_HEIGHT 480UL
#define HWND_TOP ((void *) 0)
#define WS_CHILD 0x40000000UL
#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_BORDER 0x00800000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_EX_TOPMOST 0x00000008UL
#define WS_EX_TOOLWINDOW 0x00000080UL
#define SW_HIDE 0
#define SW_SHOWNOACTIVATE 4
#define SW_MINIMIZE 6
#define SW_RESTORE 9
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_NOACTIVATE 0x0010U
#define HWND_BOTTOM ((void *) 1)
#define PM_REMOVE 0x0001U
#define RSH_PROGMAN 2UL

static const char class_name[] = "F95_ACTIVATION";
static const char lasting_name[] = "F95_LASTING";

/* What a window was told while it is listened to, by the order it came in; 0 for never. */
static struct
{
    void *window;
    unsigned int count;
    unsigned int activated;
    unsigned int drawn;
} order;

/* A press on a window: what it answered to WM_MOUSEACTIVATE, and who was active as it came. */
static struct
{
    void *window;
    long answer;
    void *active;
} press;

/* A parent that gives its child the focus back, and how often it was given it. */
static struct
{
    void *parent;
    void *child;
    int before;
    int after;
    int destroyed;
} bounce;

static void note_order(unsigned int message, unsigned int wparam)
{
    order.count++;
    if (message == WM_ACTIVATE && (wparam & 0xFFFFU) != 0 && order.activated == 0) {
        order.activated = order.count;
    } else if ((message == WM_NCPAINT || message == WM_ERASEBKGND) && order.drawn == 0) {
        order.drawn = order.count;
    }
}

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    long answer;

    if (hwnd == order.window && hwnd != 0) {
        note_order(message, wparam);
    }
    if (hwnd == press.window && hwnd != 0 &&
        (message == WM_NCLBUTTONDOWN || message == WM_LBUTTONDOWN)) {
        press.active = GetForegroundWindow();
    }
    if (hwnd == bounce.child && hwnd != 0 && message == WM_DESTROY) {
        bounce.destroyed = 1;
    }
    if (hwnd == bounce.parent && hwnd != 0 && message == WM_SETFOCUS) {
        *(bounce.destroyed ? &bounce.after : &bounce.before) += 1;
        SetFocus(bounce.child);
        return 0;
    }

    answer = DefWindowProcA(hwnd, message, wparam, lparam);
    if (hwnd == press.window && hwnd != 0 && message == WM_MOUSEACTIVATE) {
        press.answer = answer;
    }

    return answer;
}

/* Everything posted or left so far, handled. */
static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

/* A window shown and activated, as a program's new main window is. */
static void *made_active(const char *title, int x)
{
    void *window = CreateWindowExA(0, class_name, title, WS_OVERLAPPEDWINDOW | WS_VISIBLE, x, 40,
                                   200, 120, 0, 0, GetModuleHandleA(0), 0);

    pump();

    return window;
}

/* A window shown under the active one without taking the activation. */
static void *made_beside(const char *title, int x)
{
    void *window = CreateWindowExA(0, class_name, title, WS_OVERLAPPEDWINDOW, x, 80, 200, 120, 0,
                                   0, GetModuleHandleA(0), 0);

    ShowWindow(window, SW_SHOWNOACTIVATE);
    pump();

    return window;
}

/* Q83ACT's k: a topmost tool window shaped like a taskbar, above every other window. */
static void *made_taskbar(void)
{
    void *window =
        CreateWindowExA(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, class_name, "k",
                        WS_POPUP | WS_BORDER, 0, 452, 640, 28, 0, 0, GetModuleHandleA(0), 0);

    ShowWindow(window, SW_SHOWNOACTIVATE);
    pump();

    return window;
}

/* A window brought up over the active one is activated, then drawn (Q95OWN, rswr). */
static unsigned long check_drawn_after(void)
{
    void *under = made_active("u", 60);
    void *over = made_active("o", 100);

    app_fill(&order, 0, sizeof(order));
    order.window = under;
    SetWindowPos(under, HWND_TOP, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
    order.window = 0;
    pump();
    DestroyWindow(under);
    DestroyWindow(over);
    pump();

    return order.activated != 0 && order.drawn > order.activated ? APP_GUI_ACTIVATION_DRAWN_AFTER
                                                                 : 0;
}

static void click_at(unsigned long x, unsigned long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE,
                (x * 65536UL + SCREEN_WIDTH - 1) / SCREEN_WIDTH,
                (y * 65536UL + SCREEN_HEIGHT - 1) / SCREEN_HEIGHT, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    pump();
}

/*
 * A press on an inactive window's caption finds the other one active still,
 * and leaves it active itself (Q100FOC, nf_click); one inside it comes to a
 * window active already.
 */
static unsigned long check_caption(void)
{
    void *pressed = made_active("p", 60);
    void *other = made_active("o", 300);
    int on_caption;
    int inside;

    app_fill(&press, 0, sizeof(press));
    press.window = pressed;
    click_at(140, 52);
    on_caption = press.answer == MA_NOACTIVATE && press.active == other &&
                 GetForegroundWindow() == pressed;
    SetForegroundWindow(other);
    pump();
    click_at(140, 120);
    inside = press.answer == MA_ACTIVATE && press.active == pressed &&
             GetForegroundWindow() == pressed;
    press.window = 0;
    DestroyWindow(pressed);
    DestroyWindow(other);
    pump();

    return on_caption && inside ? APP_GUI_ACTIVATION_CAPTION : 0;
}

/* How often a parent that gives the focus back is given it as its child is destroyed. */
static int bounced(unsigned long shown, int before, int after)
{
    void *parent = made_active("b", 60);
    void *child = CreateWindowExA(0, class_name, "", WS_CHILD | shown, 10, 10, 60, 30, parent, 0,
                                  GetModuleHandleA(0), 0);

    SetFocus(child);
    app_fill(&bounce, 0, sizeof(bounce));
    bounce.parent = parent;
    bounce.child = child;
    DestroyWindow(child);
    bounce.parent = 0;
    bounce.child = 0;

    int left_alone = GetFocus() == 0;

    DestroyWindow(parent);
    pump();

    return left_alone && bounce.before == before && bounce.after == after;
}

/*
 * A child destroyed hands its focus on as it is hidden, before it is told
 * WM_DESTROY and after that (Q40MDI, destroywin); one hidden already has
 * nothing to do first.
 */
static unsigned long check_bounced(void)
{
    int shown = bounced(WS_VISIBLE, 2, 1);
    int hidden = bounced(0, 1, 1);

    return shown && hidden ? APP_GUI_ACTIVATION_BOUNCED : 0;
}

/* Which window is asked to close once @p given is given Alt+F4, or none. */
static void *asked_to_close(void *given)
{
    MSG message;
    void *asked = 0;

    DefWindowProcA(given, WM_SYSKEYDOWN, VK_F4, ALT_HELD);
    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        if (message.message == WM_SYSCOMMAND && message.wParam == SC_CLOSE) {
            asked = message.hwnd;
        } else {
            DispatchMessageA(&message);
        }
    }

    return asked;
}

/*
 * The active window is asked, not the one given the key, and has the focus
 * back first if nothing has it. One of a class with CS_NOCLOSE is not asked.
 */
static unsigned long check_close_key(void)
{
    void *behind = made_active("b", 60);
    void *front = made_active("f", 100);
    int asked = asked_to_close(behind) == front && GetFocus() == front;

    SetFocus(0);

    int focused = asked_to_close(behind) == front && GetFocus() == front;

    DestroyWindow(front);
    front = CreateWindowExA(0, lasting_name, "l", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 40, 200,
                            120, 0, 0, GetModuleHandleA(0), 0);
    pump();

    int lasting = GetForegroundWindow() == front && asked_to_close(behind) == 0;

    DestroyWindow(front);
    DestroyWindow(behind);
    pump();

    return asked && focused && lasting ? APP_GUI_ACTIVATION_CLOSE_KEY : 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long checks = 0;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = class_name;
    RegisterClassA(&window_class);
    window_class.style = CS_NOCLOSE;
    window_class.lpszClassName = lasting_name;
    RegisterClassA(&window_class);

    /* C, the console the probe ran from: active before everything else. */
    void *console = made_active("C", 20);
    void *taskbar = made_taskbar();
    void *a = made_active("a", 60);
    void *s = made_beside("s", 100);

    /* d_s: the window active before a gets it back, not the taskbar above everything. */
    DestroyWindow(a);
    pump();
    if (GetForegroundWindow() == console) {
        checks |= APP_GUI_ACTIVATION_DESTROY;
    }

    /* h_s and n_s: s active, then a fresh window over it hidden, or minimized. */
    SetForegroundWindow(s);
    pump();
    a = made_active("a", 60);
    ShowWindow(a, SW_HIDE);
    pump();
    if (GetForegroundWindow() == s) {
        checks |= APP_GUI_ACTIVATION_HIDE;
    }
    DestroyWindow(a);

    a = made_active("a", 60);
    ShowWindow(a, SW_MINIMIZE);
    pump();
    if (GetForegroundWindow() == s) {
        checks |= APP_GUI_ACTIVATION_MINIMIZE;
    }
    DestroyWindow(a);
    pump();

    /*
     * n_own: minimizing a window hides the popup it owns, the activation
     * going back to s all the same; restoring it shows the popup again.
     */
    a = made_active("a", 60);

    void *owned = CreateWindowExA(0, class_name, "o", WS_POPUP | WS_BORDER | WS_VISIBLE, 120, 120,
                                  150, 90, a, 0, GetModuleHandleA(0), 0);

    SetForegroundWindow(a);
    pump();
    ShowWindow(a, SW_MINIMIZE);
    pump();

    int hidden = owned != 0 && !IsWindowVisible(owned) && GetForegroundWindow() == s;

    ShowWindow(a, SW_RESTORE);
    pump();
    if (hidden && IsWindowVisible(owned)) {
        checks |= APP_GUI_ACTIVATION_OWNED;
    }
    DestroyWindow(a);
    pump();

    /* x_s: disabling the active window keeps it active; destroying it then gives s back. */
    a = made_active("a", 60);
    EnableWindow(a, 0);
    pump();

    int kept_disabled = GetForegroundWindow() == a;

    DestroyWindow(a);
    pump();
    if (kept_disabled && GetForegroundWindow() == s) {
        checks |= APP_GUI_ACTIVATION_DISABLE;
    }

    /* b_s: the active window sent to the bottom stays active. */
    a = made_active("a", 60);
    SetWindowPos(a, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
    pump();
    if (GetForegroundWindow() == a) {
        checks |= APP_GUI_ACTIVATION_BOTTOM;
    }
    DestroyWindow(a);
    pump();

    /* Q30DRAW's scr_uncover: C active, then a popup s owns; s takes the activation, not C. */
    SetForegroundWindow(console);
    pump();

    void *popup = CreateWindowExA(0, class_name, "w", WS_POPUP | WS_BORDER | WS_VISIBLE, 60, 360,
                                  80, 50, s, 0, GetModuleHandleA(0), 0);

    pump();

    int popup_active = GetForegroundWindow() == popup;

    DestroyWindow(popup);
    pump();
    if (popup_active && GetForegroundWindow() == s) {
        checks |= APP_GUI_ACTIVATION_OWNER;
    }

    /* d_last: only the taskbar and C left, C is given the activation back. */
    DestroyWindow(s);
    SetForegroundWindow(console);
    pump();
    a = made_active("a", 60);
    DestroyWindow(a);
    pump();
    if (GetForegroundWindow() == console) {
        checks |= APP_GUI_ACTIVATION_LAST;
    }

    /*
     * The window active before is gone too: the topmost window left that is
     * neither a tool window nor owned takes the activation (PROVISIONAL).
     */
    s = made_beside("s", 100);
    a = made_active("a", 60);
    DestroyWindow(console);
    DestroyWindow(a);
    pump();
    if (GetForegroundWindow() == s) {
        checks |= APP_GUI_ACTIVATION_FALLBACK;
    }

    checks |= check_drawn_after();
    checks |= check_caption();
    checks |= check_bounced();
    checks |= check_close_key();

    /* Only the taskbar and a desktop left, tool windows over and under everything. */
    void *desktop = CreateWindowExA(WS_EX_TOOLWINDOW, class_name, "p", WS_POPUP, 0, 0, 640, 480, 0,
                                    0, GetModuleHandleA(0), 0);

    RegisterShellHook(desktop, RSH_PROGMAN);
    SetWindowPos(desktop, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
    ShowWindow(desktop, SW_SHOWNOACTIVATE);
    pump();

    int still_active = GetForegroundWindow() == s;

    DestroyWindow(s);
    pump();

    int left_to_desktop = GetForegroundWindow() == desktop;

    /* One made after another that is gone then: the window before it would come first. */
    a = made_active("a", 60);
    s = made_active("s", 100);
    DestroyWindow(a);
    ShowWindow(s, SW_MINIMIZE);
    pump();
    if (still_active && left_to_desktop && GetForegroundWindow() == taskbar) {
        checks |= APP_GUI_ACTIVATION_DESKTOP;
    }

    DestroyWindow(s);
    DestroyWindow(desktop);
    DestroyWindow(taskbar);
    pump();

    ExitProcess(APP_CHECKS_STATUS(checks));
}
