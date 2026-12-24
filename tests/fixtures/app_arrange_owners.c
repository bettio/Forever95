/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * One thread maximizes, restores, cascades and tiles another's windows
 * (ADR-728). The second thread owns them, one of which its program keeps no
 * larger than 400 by 300, and looks at its messages only when it is let: until
 * then they are where they were, and then no message finds that one larger
 * than its program allows. The first thread's own windows are placed at once,
 * and a window above all others, a tool window, one with no caption and one
 * off the screen by nobody. One hidden and shown again by the first thread is
 * drawn by the second, its frame too, though nothing lay over it. It reports
 * what it found in its exit status (ADR-029).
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
    long x;
    long y;
} POINT;

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    POINT pt;
} MSG;

typedef struct
{
    POINT ptReserved;
    POINT ptMaxSize;
    POINT ptMaxPosition;
    POINT ptMinTrackSize;
    POINT ptMaxTrackSize;
} MINMAXINFO;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize, void *lpStartAddress,
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall IsIconic(void *hWnd);
__declspec(dllimport) int __stdcall IsZoomed(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall EnumWindows(void *lpEnumFunc, long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) unsigned short __stdcall CascadeWindows(void *hwndParent, unsigned int wHow,
                                                              const RECT *lpRect,
                                                              unsigned int cKids,
                                                              void *const *lpKids);
__declspec(dllimport) unsigned short __stdcall TileWindows(void *hwndParent, unsigned int wHow,
                                                           const RECT *lpRect, unsigned int cKids,
                                                           void *const *lpKids);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CAPTION 0x00C00000UL
#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_EX_TOPMOST 0x00000008UL
#define WS_EX_TOOLWINDOW 0x00000080UL
#define SW_HIDE 0
#define SW_MAXIMIZE 3
#define SW_SHOWNOACTIVATE 4
#define SW_SHOW 5
#define SW_MINIMIZE 6
#define SW_RESTORE 9
#define WM_GETMINMAXINFO 0x0024U
#define WM_NCPAINT 0x0085U
#define PM_REMOVE 1U
#define LONG_ENOUGH 5000UL
#define LIMIT_WIDTH 400
#define LIMIT_HEIGHT 300
/* The step of a cascade, and the size of its windows on a screen of 640 by 480. */
#define STEP 22
#define WIDTH (640 - 7 * STEP)
#define HEIGHT (480 - 7 * STEP)

enum
{
    /* The first thread's. */
    OWN,
    OWN_MAXIMIZED,
    /* The second's: those an arrangement takes, then those it leaves. */
    LIMITED,
    PLAIN,
    FIXED,
    TOPMOST,
    TOOL,
    BARE,
    AWAY,
    WINDOWS
};

/* What the second thread does when it is let. */
typedef enum
{
    LookOnly,
    MinimizeFirst,
    End
} turn_t;

static const RECT places[WINDOWS] = {
    {40, 40, 280, 200},   {50, 60, 290, 220},   {60, 60, 300, 220},
    {70, 80, 310, 240},   {300, 60, 460, 160},  {400, 200, 560, 300},
    {420, 220, 580, 320}, {440, 240, 600, 340}, {700, 500, 900, 600},
};
static void *windows[WINDOWS];
/* The arranged windows, from the bottom of the stacking order. */
static int bottom_first[WINDOWS];
static int stacked;
static void *go;
static void *done;
static volatile turn_t turn;
/* Whether a message found the limited window larger than its program allows. */
static volatile int outgrown;
static volatile int asked;
/* Whether the topmost window was told to draw its frame. */
static volatile int framed;

static int which(void *window)
{
    int index;

    for (index = 0; index < WINDOWS; index++) {
        if (windows[index] == window) {
            return index;
        }
    }

    return -1;
}

static long __stdcall window_proc(void *window, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (which(window) == LIMITED) {
        RECT rect = {0, 0, 0, 0};

        GetWindowRect(window, &rect);
        if (rect.right - rect.left > LIMIT_WIDTH || rect.bottom - rect.top > LIMIT_HEIGHT) {
            outgrown = 1;
        }
        if (message == WM_GETMINMAXINFO) {
            MINMAXINFO *limits = (MINMAXINFO *) lparam;

            asked = 1;
            limits->ptMaxSize.x = LIMIT_WIDTH;
            limits->ptMaxSize.y = LIMIT_HEIGHT;
            limits->ptMaxTrackSize = limits->ptMaxSize;
            return 0;
        }
    }
    if (message == WM_NCPAINT && which(window) == TOPMOST) {
        framed = 1;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static void make(int index, unsigned long ex_style, unsigned long style)
{
    const RECT *place = &places[index];

    windows[index] =
        CreateWindowExA(ex_style, "ArrangeOwners", "window", style | WS_VISIBLE, place->left,
                        place->top, place->right - place->left, place->bottom - place->top, 0, 0,
                        GetModuleHandleA(0), 0);
}

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static unsigned long __stdcall owner(void *unused)
{
    int index;

    (void) unused;
    make(LIMITED, 0, WS_OVERLAPPEDWINDOW);
    make(PLAIN, 0, WS_OVERLAPPEDWINDOW);
    make(FIXED, 0, WS_CAPTION);
    make(TOPMOST, WS_EX_TOPMOST, WS_OVERLAPPEDWINDOW);
    make(TOOL, WS_EX_TOOLWINDOW, WS_OVERLAPPEDWINDOW);
    make(BARE, 0, WS_POPUP);
    make(AWAY, 0, WS_OVERLAPPEDWINDOW);
    pump();
    SetEvent(done);

    for (;;) {
        WaitForSingleObject(go, 0xFFFFFFFFUL);
        if (turn == End) {
            break;
        }
        if (turn == MinimizeFirst) {
            ShowWindow(windows[LIMITED], SW_MINIMIZE);
        }
        pump();
        SetEvent(done);
    }
    for (index = LIMITED; index < WINDOWS; index++) {
        DestroyWindow(windows[index]);
    }

    return 0;
}

static int let_look(turn_t how)
{
    turn = how;
    SetEvent(go);

    return WaitForSingleObject(done, LONG_ENOUGH) == 0;
}

static int rect_is(int window, long left, long top, long right, long bottom)
{
    RECT rect;

    return GetWindowRect(windows[window], &rect) && rect.left == left && rect.top == top &&
           rect.right == right && rect.bottom == bottom;
}

static int in_place(int window)
{
    const RECT *place = &places[window];

    return rect_is(window, place->left, place->top, place->right, place->bottom);
}

static int __stdcall note_window(void *window, long parameter)
{
    int index = which(window);

    (void) parameter;
    if (index >= 0 && index <= FIXED) {
        bottom_first[stacked++] = index;
    }

    return 1;
}

/* The arranged windows as they lie, from the bottom up. */
static void note_order(void)
{
    int index;

    stacked = 0;
    EnumWindows((void *) note_window, 0);
    for (index = 0; index < stacked / 2; index++) {
        int kept = bottom_first[index];

        bottom_first[index] = bottom_first[stacked - 1 - index];
        bottom_first[stacked - 1 - index] = kept;
    }
}

/* Whether a window is at its step of the cascade, as large as given. */
static int at_step(int window, long width, long height)
{
    int step = 0;

    while (step < stacked && bottom_first[step] != window) {
        step++;
    }

    return step < stacked && rect_is(window, STEP * step, STEP * step, STEP * step + width,
                                     STEP * step + height);
}

/* Maximized by the first thread: asked, and as large as it said once its thread looks. */
static int maximized(void)
{
    asked = 0;
    ShowWindow(windows[LIMITED], SW_MAXIMIZE);

    return in_place(LIMITED) && !asked && let_look(LookOnly) && asked &&
           IsZoomed(windows[LIMITED]) &&
           rect_is(LIMITED, -4, -4, LIMIT_WIDTH - 4, LIMIT_HEIGHT - 4);
}

/* An icon that was maximized, opened by the first thread as a taskbar opens one. */
static int opened(void)
{
    if (!let_look(MinimizeFirst) || !IsIconic(windows[LIMITED])) {
        return 0;
    }
    asked = 0;
    ShowWindow(windows[LIMITED], SW_RESTORE);

    return !asked && let_look(LookOnly) && asked && IsZoomed(windows[LIMITED]) &&
           rect_is(LIMITED, -4, -4, LIMIT_WIDTH - 4, LIMIT_HEIGHT - 4);
}

/* The window above all others hidden and shown by the first thread, active or not. */
static int drawn_again(int how)
{
    ShowWindow(windows[TOPMOST], SW_HIDE);
    if (!let_look(LookOnly)) {
        return 0;
    }
    framed = 0;
    ShowWindow(windows[TOPMOST], how);

    return !framed && let_look(LookOnly) && framed;
}

void mainCRTStartup(void)
{
    static WNDCLASSA window_class;
    unsigned long checks = 0;
    void *pair[2];
    void *thread;
    int taken;

    window_class.lpfnWndProc = (void *) window_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "ArrangeOwners";
    RegisterClassA(&window_class);
    make(OWN, 0, WS_OVERLAPPEDWINDOW);
    make(OWN_MAXIMIZED, 0, WS_OVERLAPPEDWINDOW);
    ShowWindow(windows[OWN_MAXIMIZED], SW_MAXIMIZE);
    pump();
    go = CreateEventA(0, 0, 0, 0);
    done = CreateEventA(0, 0, 0, 0);
    thread = CreateThread(0, 0, (void *) owner, 0, 0, 0);
    WaitForSingleObject(done, LONG_ENOUGH);

    if (maximized()) {
        checks |= APP_HANDED_MAXIMIZED;
    }
    if (opened()) {
        checks |= APP_HANDED_OPENED;
    }

    note_order();
    taken = CascadeWindows(0, 0, 0, 0, 0);
    if (taken == 5 && stacked == 5) {
        checks |= APP_HANDED_TAKEN;
    }
    if (at_step(OWN, WIDTH, HEIGHT) && in_place(OWN_MAXIMIZED)) {
        checks |= APP_HANDED_OWN;
    }
    if (rect_is(LIMITED, -4, -4, LIMIT_WIDTH - 4, LIMIT_HEIGHT - 4) && in_place(PLAIN) &&
        in_place(FIXED)) {
        checks |= APP_HANDED_LEFT;
    }
    if (let_look(LookOnly) && !IsZoomed(windows[LIMITED]) &&
        at_step(LIMITED, LIMIT_WIDTH, LIMIT_HEIGHT) && at_step(PLAIN, WIDTH, HEIGHT) &&
        at_step(FIXED, 160, 100)) {
        checks |= APP_HANDED_CASCADE;
    }
    if (in_place(TOPMOST) && in_place(TOOL) && in_place(BARE) && in_place(AWAY)) {
        checks |= APP_HANDED_KEPT_OUT;
    }

    pair[0] = windows[PLAIN];
    pair[1] = windows[LIMITED];
    if (TileWindows(0, 0, 0, 2, pair) == 2 && at_step(PLAIN, WIDTH, HEIGHT) &&
        let_look(LookOnly) && rect_is(PLAIN, 0, 0, 320, 480) &&
        rect_is(LIMITED, 320, 0, 640, LIMIT_HEIGHT)) {
        checks |= APP_HANDED_TILE;
    }
    if (!outgrown) {
        checks |= APP_HANDED_WITHIN;
    }

    /* The caller's own maximized window goes back with SW_SHOWNOACTIVATE as well. */
    ShowWindow(windows[OWN], SW_MAXIMIZE);
    ShowWindow(windows[OWN], SW_SHOWNOACTIVATE);
    if (!IsZoomed(windows[OWN]) && at_step(OWN, WIDTH, HEIGHT)) {
        checks |= APP_HANDED_NO_ACTIVATE;
    }
    if (drawn_again(SW_SHOW) && drawn_again(SW_SHOWNOACTIVATE)) {
        checks |= APP_HANDED_DRAWN;
    }

    turn = End;
    SetEvent(go);
    if (WaitForSingleObject(thread, LONG_ENOUGH) == 0) {
        checks |= APP_HANDED_ENDED;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
