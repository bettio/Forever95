/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * CloseWindow as Q80SHL's close phase measured it on Windows 95: any live
 * window minimized, the active one telling which window it goes under and,
 * with its own thread taking over, that it is minimized; a window that was not
 * active moving the activation too; a child minimized to a bar at its
 * parent's client's bottom left; another thread's window shown and minimized
 * from here; no window FALSE. And ShowWindow maximizing, and restoring
 * another thread's window. It reports what it found in its exit status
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

typedef struct
{
    unsigned int length;
    unsigned int flags;
    unsigned int showCmd;
    POINT ptMinPosition;
    POINT ptMaxPosition;
    RECT rcNormalPosition;
} WINDOWPLACEMENT;

typedef struct
{
    void *hwnd;
    void *hwndInsertAfter;
    int x;
    int y;
    int cx;
    int cy;
    unsigned int flags;
} WINDOWPOS;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                  unsigned long dwStackSize,
                                                  unsigned long(__stdcall *lpStartAddress)(void *),
                                                  void *lpParameter, unsigned long dwCreationFlags,
                                                  unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall CloseWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsIconic(void *hWnd);
__declspec(dllimport) int __stdcall IsZoomed(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) int __stdcall GetWindowPlacement(void *hWnd, WINDOWPLACEMENT *lpwndpl);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);

#define WM_DESTROY 0x0002U
#define WM_NCACTIVATE 0x0086U
#define WM_WINDOWPOSCHANGING 0x0046U
#define WM_USER 0x0400U
#define WS_OVERLAPPED 0x00000000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CAPTION 0x00C00000UL
#define WS_SYSMENU 0x00080000UL
#define WS_THICKFRAME 0x00040000UL
#define WS_MINIMIZEBOX 0x00020000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_DISABLED 0x08000000UL
#define SW_SHOWMINNOACTIVE 7
#define SW_SHOWNOACTIVATE 4
#define SW_SHOWMAXIMIZED 3
#define SW_RESTORE 9
#define SW_SHOWMINIMIZED 2
#define PM_REMOVE 0x0001U
#define COLOR_WINDOW 5

#define QUIT (WM_USER + 1)
#define SENTINEL 0x5A5AUL
#define POLL_MS 10UL

static void *volatile window_o;
static void *traced;
static void *volatile told_after;
static volatile unsigned long told_ncactivate_w = 0xFFFFFFFFUL;
static volatile long told_ncactivate_l = -1;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static long __stdcall plain_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                 long lparam)
{
    if (hwnd == traced && message == WM_WINDOWPOSCHANGING) {
        told_after = ((const WINDOWPOS *) lparam)->hwndInsertAfter;
    }
    if (hwnd == traced && message == WM_NCACTIVATE) {
        told_ncactivate_w = wparam;
        told_ncactivate_l = lparam;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static long __stdcall o_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == QUIT) {
        DestroyWindow(hwnd);
        return 0;
    }
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static unsigned long __stdcall o_thread(void *unused)
{
    MSG message;

    (void) unused;
    window_o = CreateWindowExA(0, "F95_CLOSE_O", "o", WS_OVERLAPPEDWINDOW, 240, 240, 200, 120, 0,
                               0, GetModuleHandleA(0), 0);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    return 0;
}

static void register_class(const char *name, void *procedure)
{
    WNDCLASSA window_class;

    window_class.style = 0;
    window_class.lpfnWndProc = procedure;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = name;
    RegisterClassA(&window_class);
}

static void *make(unsigned long style, int x, int y, int width, int height, void *parent)
{
    return CreateWindowExA(0, "F95_CLOSE", "w", style, x, y, width, height, parent, 0,
                           GetModuleHandleA(0), 0);
}

/* Everything posted or left so far, handled. */
static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

/* CloseWindow answered TRUE with the error kept, and left the window minimized and shown. */
static int closes(void *window)
{
    int answer;

    SetLastError(SENTINEL);
    CALL(answer = CloseWindow(window));
    pump();

    return answer == 1 && GetLastError() == SENTINEL && IsIconic(window) &&
           IsWindowVisible(window);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *anchor;
    void *normal;
    void *minimized;
    void *hidden;
    void *disabled;
    void *child;
    void *boxless;
    void *dead;
    void *other;
    int waited;
    int answer;

    register_class("F95_CLOSE", plain_proc);
    register_class("F95_CLOSE_O", o_proc);
    other = CreateThread(0, 0, o_thread, 0, 0, 0);
    for (waited = 0; waited < 300 && window_o == 0; waited++) {
        Sleep(POLL_MS);
    }

    anchor = make(WS_OVERLAPPEDWINDOW | WS_VISIBLE, 400, 280, 200, 150, 0);
    normal = make(WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 200, 120, 0);
    minimized = make(WS_OVERLAPPEDWINDOW | WS_VISIBLE, 80, 80, 200, 120, 0);
    ShowWindow(minimized, SW_SHOWMINNOACTIVE);
    hidden = make(WS_OVERLAPPEDWINDOW, 120, 120, 200, 120, 0);
    disabled = make(WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_DISABLED, 160, 160, 200, 120, 0);
    child = make(WS_CHILD | WS_VISIBLE | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_MINIMIZEBOX,
                 10, 10, 120, 80, anchor);
    boxless = make(WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_VISIBLE, 200, 200,
                   200, 120, 0);

    /* Another thread's window shown from here, as Q80SHL's close phase shows its "co". */
    CALL(ShowWindow(window_o, SW_SHOWNOACTIVATE));
    if (IsWindowVisible(window_o) && !IsIconic(window_o)) {
        checks |= APP_CLOSE_SHOWN_ELSEWHERE;
    }

    traced = normal;
    SetForegroundWindow(normal);
    pump();

    /* The active window: the activation goes to the topmost other (Q80SHL close_n). */
    if (closes(normal) && GetForegroundWindow() == boxless) {
        checks |= APP_CLOSE_ACTIVE;
    }
    if (told_after == minimized && told_ncactivate_w == 0x00200000UL &&
        told_ncactivate_l == (long) boxless) {
        checks |= APP_CLOSE_TOLD;
    }

    SetForegroundWindow(anchor);
    pump();
    if (closes(minimized) && GetForegroundWindow() == anchor) {
        checks |= APP_CLOSE_MINIMIZED;
    }

    /* Windows that were not active move the activation to the topmost of the rest. */
    if (closes(hidden) && GetForegroundWindow() == boxless && closes(disabled) &&
        GetForegroundWindow() == anchor) {
        checks |= APP_CLOSE_INACTIVE;
    }

    {
        RECT client;
        RECT rect;
        POINT origin = {0, 0};
        WINDOWPLACEMENT place;

        place.length = sizeof(place);
        GetClientRect(anchor, &client);
        ClientToScreen(anchor, &origin);
        if (closes(child) && GetForegroundWindow() == anchor &&
            GetWindowPlacement(child, &place) && place.showCmd == SW_SHOWMINIMIZED &&
            place.ptMinPosition.x == 0 && place.ptMinPosition.y == client.bottom - 24 &&
            GetWindowRect(child, &rect) && rect.left == origin.x &&
            rect.top == origin.y + client.bottom - 24 && rect.right == origin.x + 160 &&
            rect.bottom == origin.y + client.bottom) {
            checks |= APP_CLOSE_CHILD;
        }
    }

    if (closes(window_o) && GetForegroundWindow() == boxless) {
        checks |= APP_CLOSE_ELSEWHERE;
    }
    if (closes(boxless) && GetForegroundWindow() == anchor) {
        checks |= APP_CLOSE_BOXLESS;
    }

    /* Another thread's minimized window restored from here, as TASKMAN's Switch To does. */
    CALL(ShowWindow(window_o, SW_RESTORE));
    pump();
    if (!IsIconic(window_o) && IsWindowVisible(window_o)) {
        checks |= APP_CLOSE_RESTORED_ELSEWHERE;
    }

    CALL(ShowWindow(anchor, SW_SHOWMAXIMIZED));
    pump();
    if (IsZoomed(anchor) && !IsIconic(anchor)) {
        checks |= APP_CLOSE_MAXIMIZED;
    }

    dead = make(WS_OVERLAPPEDWINDOW, 40, 40, 100, 80, 0);
    DestroyWindow(dead);
    SetLastError(SENTINEL);
    CALL(answer = CloseWindow(dead));
    if (answer == 0 && GetLastError() == SENTINEL) {
        checks |= APP_CLOSE_DEAD;
    }

    PostMessageA(window_o, QUIT, 0, 0);
    WaitForSingleObject(other, 2000);
    CloseHandle(other);
    DestroyWindow(boxless);
    DestroyWindow(disabled);
    DestroyWindow(hidden);
    DestroyWindow(minimized);
    DestroyWindow(normal);
    DestroyWindow(anchor);

    if (stack_balanced) {
        checks |= APP_CLOSE_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
