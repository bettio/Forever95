/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * WH_CBT on the program's own thread, as MFC sets it on each of its threads
 * (ADR-248): the hook hears of a window before the window hears anything, and
 * is handed the CREATESTRUCTA the window will be; it may subclass the window
 * there, and refuse it; it hears of DestroyWindow before anything is said,
 * and may refuse that too. Activation, the focus, minimizing, a system
 * command and a move are each the hook's to refuse first. Two hooks make a
 * chain the newest heads. A hook on every thread with no module is refused.
 * A press on a caption activates as the mouse does, and one that is refused
 * the activation asks for nothing more; a message box refused leaves its
 * owner enabled.
 * It reports through its exit status (ADR-029).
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
    void *lpCreateParams;
    void *hInstance;
    void *hMenu;
    void *hwndParent;
    int cy;
    int cx;
    int y;
    int x;
    long style;
    const char *lpszName;
    const char *lpszClass;
    unsigned long dwExStyle;
} CREATESTRUCTA;

typedef struct
{
    CREATESTRUCTA *lpcs;
    void *hwndInsertAfter;
} CBT_CREATEWNDA;

typedef struct
{
    int fMouse;
    void *hWndActive;
} CBTACTIVATESTRUCT;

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

typedef long(__stdcall *HOOKPROC)(int code, unsigned int wParam, long lParam);
typedef long(__stdcall *WNDPROC)(void *hwnd, unsigned int message, unsigned int wParam,
                                 long lParam);

__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) long __stdcall SetWindowLongA(void *hWnd, int nIndex, long dwNewLong);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                    long lParam);
__declspec(dllimport) void *__stdcall SetWindowsHookExA(int idHook, HOOKPROC lpfn, void *hMod,
                                                       unsigned long dwThreadId);
__declspec(dllimport) int __stdcall UnhookWindowsHookEx(void *hhk);
__declspec(dllimport) long __stdcall CallNextHookEx(void *hhk, int nCode, unsigned int wParam,
                                                    long lParam);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) void *__stdcall SetActiveWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetActiveWindow(void);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) void *__stdcall GetFocus(void);
__declspec(dllimport) int __stdcall IsIconic(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowEnabled(void *hWnd);
__declspec(dllimport) int __stdcall MessageBoxA(void *hWnd, const char *lpText,
                                                const char *lpCaption, unsigned int uType);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);

#define WH_CBT 5
#define HCBT_MOVESIZE 0
#define HCBT_MINMAX 1
#define HCBT_CREATEWND 3
#define HCBT_DESTROYWND 4
#define HCBT_ACTIVATE 5
#define HCBT_SYSCOMMAND 8
#define HCBT_SETFOCUS 9
#define GWL_WNDPROC (-4)
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define SW_SHOWNORMAL 1
#define SW_MINIMIZE 6
#define SW_RESTORE 9
#define WM_NCLBUTTONDOWN 0x00A1U
#define WM_NCRBUTTONDOWN 0x00A4U
#define HTCAPTION 2U
#define WM_SYSCOMMAND 0x0112U
#define SC_MOVE 0xF010U
#define SC_MINIMIZE 0xF020U
#define PM_REMOVE 1
#define WM_DESTROY 0x0002U
#define WM_ACTIVATE 0x0006U
#define WM_NCCREATE 0x0081U
#define WM_GETMINMAXINFO 0x0024U
#define ERROR_HOOK_NEEDS_HMOD 1428UL

static unsigned long checks;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* What happened, in order: a CBT code as 0xC0nn, a message to a procedure as its number. */
static unsigned long events[64];
static unsigned long event_count;

static void note(unsigned long event)
{
    if (event_count < sizeof(events) / sizeof(events[0])) {
        events[event_count] = event;
    }
    event_count++;
}

static void *hook;
static void *hooked_window;
static long hook_answer;
static int refuse_code = -1;
static int struct_right;
static int subclass_in_hook;

/* What the hook was handed for the codes beyond creation and destruction. */
static unsigned long heard_wparam[16];
static long heard_lparam[16];
static CBTACTIVATESTRUCT heard_activate;

static long __stdcall plain_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                 long lparam)
{
    note(message);

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static long __stdcall other_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                 long lparam)
{
    note(0x10000 | message);

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static long __stdcall cbt_hook(int code, unsigned int wparam, long lparam)
{
    note(0xC000 | (unsigned long) code);

    if (code >= 0 && code < 16) {
        heard_wparam[code] = wparam;
        heard_lparam[code] = lparam;
    }
    if (code == HCBT_ACTIVATE) {
        heard_activate = *(const CBTACTIVATESTRUCT *) lparam;
    }
    if (code == refuse_code) {
        return 1;
    }

    if (code == HCBT_CREATEWND) {
        const CBT_CREATEWNDA *cbt = (const CBT_CREATEWNDA *) lparam;
        const CREATESTRUCTA *create = cbt->lpcs;

        hooked_window = (void *) wparam;
        struct_right = cbt->hwndInsertAfter == 0 && create->x == 11 && create->y == 22 &&
                       create->cx == 133 && create->cy == 144 &&
                       (unsigned long) create->style == WS_OVERLAPPEDWINDOW &&
                       app_text_equal(create->lpszClass, "CbtClass") &&
                       app_text_equal(create->lpszName, "CbtTitle");
        if (subclass_in_hook) {
            SetWindowLongA((void *) wparam, GWL_WNDPROC, (long) other_proc);
        }
    }

    if (hook_answer != 0) {
        return hook_answer;
    }

    return CallNextHookEx(hook, code, wparam, lparam);
}

static void *make_window(void)
{
    return CreateWindowExA(0, "CbtClass", "CbtTitle", WS_OVERLAPPEDWINDOW, 11, 22, 133, 144, 0, 0,
                           GetModuleHandleA(0), 0);
}

/* The hook first, with the window's handle and its CREATESTRUCTA; then the window. */
static void check_create(void)
{
    void *window;

    event_count = 0;
    hook_answer = 0;
    subclass_in_hook = 0;
    CALL(window = make_window());

    if (window != 0 && hooked_window == window && event_count >= 3 &&
        events[0] == (0xC000 | HCBT_CREATEWND) && events[1] == WM_GETMINMAXINFO &&
        events[2] == WM_NCCREATE) {
        checks |= APP_GUI_CBT_CREATE_FIRST;
    }
    if (struct_right) {
        checks |= APP_GUI_CBT_CREATE_STRUCT;
    }

    /* DestroyWindow: the hook first, then WM_DESTROY. */
    event_count = 0;
    CALL(DestroyWindow(window));
    if (event_count >= 2 && events[0] == (0xC000 | HCBT_DESTROYWND) && events[1] == WM_DESTROY &&
        !IsWindow(window)) {
        checks |= APP_GUI_CBT_DESTROY;
    }
}

/* A procedure the hook sets is the one the window's first message goes to, as MFC relies on. */
static void check_subclass(void)
{
    void *window;

    event_count = 0;
    hook_answer = 0;
    subclass_in_hook = 1;
    CALL(window = make_window());
    subclass_in_hook = 0;

    if (window != 0 && event_count >= 3 && events[0] == (0xC000 | HCBT_CREATEWND) &&
        events[1] == (0x10000 | WM_GETMINMAXINFO) && events[2] == (0x10000 | WM_NCCREATE)) {
        checks |= APP_GUI_CBT_SUBCLASS;
    }
    CALL(DestroyWindow(window));
}

/* A hook answering other than 0 refuses: no window, nothing said to it; no destruction. */
static void check_refused(void)
{
    void *window;
    void *kept;
    int destroyed;

    event_count = 0;
    hook_answer = 1;
    CALL(window = make_window());
    hook_answer = 0;
    if (window == 0 && event_count == 1 && events[0] == (0xC000 | HCBT_CREATEWND) &&
        hooked_window != 0 && !IsWindow(hooked_window)) {
        checks |= APP_GUI_CBT_CREATE_REFUSED;
    }

    CALL(kept = make_window());
    event_count = 0;
    hook_answer = 1;
    CALL(destroyed = DestroyWindow(kept));
    hook_answer = 0;
    if (kept != 0 && !destroyed && IsWindow(kept) && event_count == 1 &&
        events[0] == (0xC000 | HCBT_DESTROYWND)) {
        checks |= APP_GUI_CBT_DESTROY_REFUSED;
    }
    CALL(DestroyWindow(kept));
}

static void *make_shown(const char *title, unsigned long style, void *parent)
{
    void *window = CreateWindowExA(0, "CbtClass", title, style, 40, 40, 200, 150, parent, 0,
                                   GetModuleHandleA(0), 0);

    ShowWindow(window, SW_SHOWNORMAL);

    return window;
}

/* Every message the thread has, dispatched. */
static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static int times(unsigned long event)
{
    int found = 0;

    for (unsigned long index = 0; index < event_count && index < 64; index++) {
        found += events[index] == event;
    }

    return found;
}

static int heard(unsigned long code)
{
    return times(0xC000 | code) != 0;
}

/*
 * Activation, with the window active before and how; the focus, with the
 * window losing it; minimizing, with the command; a system command, and the
 * minimize it makes; a move. Each is asked, then refused.
 */
/* The first press names a point of the caption, the second one of the client, which has no menu. */
static void check_caption(void *a, void *b)
{
    int refused;

    CALL(SetActiveWindow(b));
    event_count = 0;
    refuse_code = HCBT_ACTIVATE;
    CALL(SendMessageA(a, WM_NCLBUTTONDOWN, HTCAPTION, 50L << 16 | 120L));
    refused = heard(HCBT_ACTIVATE) && !heard(HCBT_SYSCOMMAND) && GetActiveWindow() == b;

    event_count = 0;
    refuse_code = HCBT_SYSCOMMAND;
    CALL(SendMessageA(a, WM_NCLBUTTONDOWN, HTCAPTION, 50L << 16 | 120L));
    refuse_code = -1;
    if (refused && heard(HCBT_ACTIVATE) && heard_activate.fMouse != 0 && heard(HCBT_SYSCOMMAND) &&
        heard_wparam[HCBT_SYSCOMMAND] == (SC_MOVE | HTCAPTION) && GetActiveWindow() == a) {
        event_count = 0;
        CALL(SendMessageA(b, WM_NCRBUTTONDOWN, HTCAPTION, 120L << 16 | 120L));
        if (heard(HCBT_ACTIVATE) && heard_activate.fMouse != 0 && !heard(HCBT_SYSCOMMAND) &&
            GetActiveWindow() == b) {
            checks |= APP_GUI_CBT_CAPTION;
        }
    }
}

static void check_box(void *owner)
{
    int answer;

    refuse_code = HCBT_CREATEWND;
    CALL(answer = MessageBoxA(owner, "words", "title", 0));
    refuse_code = -1;
    if (answer == 0 && IsWindowEnabled(owner)) {
        checks |= APP_GUI_CBT_BOX;
    }
}

/*
 * A window opened from its icon with its activation refused: it is asked for
 * again for the focus, which so stays where it is; and the window is told all
 * the same that it is active, for which DefWindowProcA asks once more.
 */
static int opens_unactivated(void *a, void *b)
{
    CALL(SetActiveWindow(b));
    CALL(SetFocus(b));
    event_count = 0;
    refuse_code = HCBT_ACTIVATE;
    CALL(ShowWindow(a, SW_RESTORE));
    refuse_code = -1;

    return !IsIconic(a) && GetActiveWindow() == b && GetFocus() == b &&
           times(0xC000 | HCBT_ACTIVATE) == 3 && times(WM_ACTIVATE) == 1;
}

static void check_the_rest(void)
{
    void *a;
    void *b;
    void *c;

    hook_answer = 0;
    refuse_code = -1;
    CALL(a = make_shown("A", WS_OVERLAPPEDWINDOW, 0));
    CALL(b = make_shown("B", WS_OVERLAPPEDWINDOW, 0));
    CALL(c = make_shown("C", WS_CHILD | WS_VISIBLE, a));

    event_count = 0;
    CALL(SetActiveWindow(a));
    if (heard(HCBT_ACTIVATE) && heard_wparam[HCBT_ACTIVATE] == (unsigned long) a &&
        heard_activate.hWndActive == b && heard_activate.fMouse == 0 && GetActiveWindow() == a) {
        refuse_code = HCBT_ACTIVATE;
        CALL(SetActiveWindow(b));
        refuse_code = -1;
        if (GetActiveWindow() == a) {
            checks |= APP_GUI_CBT_ACTIVATE;
        }
    }

    event_count = 0;
    CALL(SetFocus(a));
    CALL(SetFocus(c));
    if (heard(HCBT_SETFOCUS) && heard_wparam[HCBT_SETFOCUS] == (unsigned long) c &&
        heard_lparam[HCBT_SETFOCUS] == (long) a && GetFocus() == c) {
        refuse_code = HCBT_SETFOCUS;
        CALL(SetFocus(a));
        refuse_code = -1;
        if (GetFocus() == c) {
            checks |= APP_GUI_CBT_FOCUS;
        }
    }

    event_count = 0;
    refuse_code = HCBT_MINMAX;
    CALL(ShowWindow(a, SW_MINIMIZE));
    refuse_code = -1;
    if (heard(HCBT_MINMAX) && heard_wparam[HCBT_MINMAX] == (unsigned long) a &&
        heard_lparam[HCBT_MINMAX] == SW_MINIMIZE && !IsIconic(a)) {
        checks |= APP_GUI_CBT_MINMAX;
    }

    event_count = 0;
    refuse_code = HCBT_SYSCOMMAND;
    CALL(SendMessageA(a, WM_SYSCOMMAND, SC_MINIMIZE, 0));
    refuse_code = -1;
    if (heard(HCBT_SYSCOMMAND) && !heard(HCBT_MINMAX) && !IsIconic(a) &&
        heard_wparam[HCBT_SYSCOMMAND] == SC_MINIMIZE) {
        event_count = 0;
        CALL(SendMessageA(a, WM_SYSCOMMAND, SC_MINIMIZE, 0));
        if (heard(HCBT_SYSCOMMAND) && heard(HCBT_MINMAX) && IsIconic(a) &&
            opens_unactivated(a, b)) {
            checks |= APP_GUI_CBT_SYSCOMMAND;
        }
        CALL(SetActiveWindow(a));
    }

    /* Refused, the keyboard's move loop never starts: the pump would wait in it for keys. */
    event_count = 0;
    refuse_code = HCBT_MOVESIZE;
    CALL(PostMessageA(a, WM_SYSCOMMAND, SC_MOVE, 0));
    pump();
    refuse_code = -1;
    if (heard(HCBT_SYSCOMMAND) && heard(HCBT_MOVESIZE) &&
        heard_wparam[HCBT_MOVESIZE] == (unsigned long) a) {
        checks |= APP_GUI_CBT_MOVESIZE;
    }

    check_caption(a, b);
    check_box(a);
    CALL(DestroyWindow(b));
    CALL(DestroyWindow(a));
}

/* Two hooks: the newer first, passing on to the older with the same structure. */
static void *older;
static void *older_seen;

static long __stdcall older_hook(int code, unsigned int wparam, long lparam)
{
    (void) wparam;

    if (code == HCBT_CREATEWND) {
        older_seen = (void *) lparam;
        note(0xA1);
    }

    return CallNextHookEx(older, code, wparam, lparam);
}

static void check_chain(void)
{
    void *newer;
    void *window;

    CALL(older = SetWindowsHookExA(WH_CBT, older_hook, 0, GetCurrentThreadId()));
    CALL(newer = SetWindowsHookExA(WH_CBT, cbt_hook, 0, GetCurrentThreadId()));
    hook = newer;
    event_count = 0;
    CALL(window = make_window());
    if (window != 0 && event_count >= 2 && events[0] == (0xC000 | HCBT_CREATEWND) &&
        events[1] == 0xA1 && older_seen != 0) {
        checks |= APP_GUI_CBT_CHAIN;
    }
    CALL(DestroyWindow(window));
    CALL(UnhookWindowsHookEx(newer));
    CALL(UnhookWindowsHookEx(older));
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    void *every;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) plain_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "CbtClass";
    RegisterClassA(&window_class);

    CALL(hook = SetWindowsHookExA(WH_CBT, cbt_hook, 0, GetCurrentThreadId()));
    check_create();
    check_subclass();
    check_refused();
    check_the_rest();
    CALL(UnhookWindowsHookEx(hook));
    check_chain();

    SetLastError(0);
    CALL(every = SetWindowsHookExA(WH_CBT, cbt_hook, 0, 0));
    if (every == 0 && GetLastError() == ERROR_HOOK_NEEDS_HMOD) {
        checks |= APP_GUI_CBT_EVERY_THREAD;
    }

    if (stack_balanced) {
        checks |= APP_GUI_CBT_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
