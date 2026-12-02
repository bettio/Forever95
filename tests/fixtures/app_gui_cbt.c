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
 * and may refuse that too. Two hooks make a chain the newest heads. A hook on
 * every thread with no module is refused. It reports through its exit status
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

#define WH_CBT 5
#define HCBT_CREATEWND 3
#define HCBT_DESTROYWND 4
#define GWL_WNDPROC (-4)
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WM_DESTROY 0x0002U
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
static unsigned long events[32];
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
static int struct_right;
static int subclass_in_hook;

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
