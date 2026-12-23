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
 * started from the Run box closed (Q95LNCH, Q100RUNB).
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
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);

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

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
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

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long checks = 0;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = class_name;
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

    /* Only the taskbar and a desktop left, a tool window under everything, never active. */
    void *desktop = CreateWindowExA(WS_EX_TOOLWINDOW, class_name, "p", WS_POPUP, 0, 0, 640, 480, 0,
                                    0, GetModuleHandleA(0), 0);

    RegisterShellHook(desktop, RSH_PROGMAN);
    SetWindowPos(desktop, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
    ShowWindow(desktop, SW_SHOWNOACTIVATE);
    pump();

    int still_active = GetForegroundWindow() == s;

    ShowWindow(s, SW_MINIMIZE);
    pump();
    if (still_active && GetForegroundWindow() == desktop) {
        checks |= APP_GUI_ACTIVATION_DESKTOP;
    }

    DestroyWindow(s);
    DestroyWindow(desktop);
    DestroyWindow(taskbar);
    pump();

    ExitProcess(APP_CHECKS_STATUS(checks));
}
