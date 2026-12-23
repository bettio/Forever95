/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A change of the screen's size with another thread's windows on it (ADR-728).
 * The first thread changes the size; a second owns every window, and looks at
 * its messages only when it is let. Until it looks its windows are where they
 * were; then it is asked how large each maximized one may be before any is
 * placed, so a window its program keeps small is never larger, and each is
 * told of its own placement and then of the screen. A thread that waits for
 * messages alone is woken for either. It reports what it found in its exit
 * status (ADR-029).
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

typedef struct
{
    unsigned int length;
    unsigned int flags;
    unsigned int showCmd;
    POINT ptMinPosition;
    POINT ptMaxPosition;
    RECT rcNormalPosition;
} WINDOWPLACEMENT;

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
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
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
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall GetWindowPlacement(void *hWnd, WINDOWPLACEMENT *lpwndpl);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) unsigned long __stdcall MsgWaitForMultipleObjects(unsigned long nCount,
                                                                        void *const *pHandles,
                                                                        int fWaitAll,
                                                                        unsigned long dwMilliseconds,
                                                                        unsigned long dwWakeMask);
__declspec(dllimport) int __stdcall GetSystemMetrics(int nIndex);
__declspec(dllimport) long __stdcall ChangeDisplaySettingsA(void *lpDevMode, unsigned long dwFlags);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WS_EX_TOOLWINDOW 0x00000080UL
#define SW_MAXIMIZE 3
#define SW_MINIMIZE 6
#define SW_RESTORE 9
#define WM_MOVE 0x0003U
#define WM_SIZE 0x0005U
#define WM_GETMINMAXINFO 0x0024U
#define WM_WINDOWPOSCHANGING 0x0046U
#define WM_DISPLAYCHANGE 0x007EU
#define SIZE_MAXIMIZED 2U
#define PM_REMOVE 1U
#define QS_SENDMESSAGE 0x0040UL
#define SM_CXSCREEN 0
#define CDS_FULLSCREEN 0x00000004UL
#define DM_BITSPERPEL 0x00040000UL
#define DM_PELSWIDTH 0x00080000UL
#define DM_PELSHEIGHT 0x00100000UL
#define DEVMODE_BYTES 148
#define INFINITE 0xFFFFFFFFUL
#define LONG_ENOUGH 5000UL

/* The second thread's windows; those it answers WM_GETMINMAXINFO for come first. */
enum
{
    /* No larger than the screen the program started on, which it drew a buffer for. */
    LIMITED,
    /* As large as 800 by 600 needs, whatever the screen. */
    WIDE,
    /* Maximized, and never as large as the work area. */
    SMALL,
    FILLS,
    PLAIN,
    TOOL,
    AWAY,
    WINDOWS
};

static const POINT limits[SMALL + 1] = {{648, 488}, {808, 608}, {400, 300}};

typedef struct
{
    int window;
    unsigned int message;
    unsigned int wparam;
    /* How large the window was when it was told. */
    long width;
    long height;
} Heard;

static void *windows[WINDOWS];
static Heard heard[256];
static int heard_count;
static void *go;
static void *done;
static unsigned long woken;
static unsigned long told;
static unsigned char mode[DEVMODE_BYTES];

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
    int index = which(window);

    if (index >= 0 && heard_count < (int) (sizeof(heard) / sizeof(heard[0])) &&
        (message == WM_GETMINMAXINFO || message == WM_WINDOWPOSCHANGING || message == WM_MOVE ||
         message == WM_SIZE || message == WM_DISPLAYCHANGE)) {
        RECT rect = {0, 0, 0, 0};
        Heard *one = &heard[heard_count++];

        GetWindowRect(window, &rect);
        one->window = index;
        one->message = message;
        one->wparam = wparam;
        one->width = rect.right - rect.left;
        one->height = rect.bottom - rect.top;
    }
    if (message == WM_GETMINMAXINFO && index >= 0 && index <= SMALL) {
        MINMAXINFO *asked = (MINMAXINFO *) lparam;

        asked->ptMaxSize = limits[index];
        asked->ptMaxTrackSize = limits[index];
        return 0;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

/* The place in what was heard of a window's first @p message, or -1. */
static int first(int window, unsigned int message)
{
    int index;

    for (index = 0; index < heard_count; index++) {
        if (heard[index].window == window && heard[index].message == message) {
            return index;
        }
    }

    return -1;
}

static int rect_is(int window, long left, long top, long right, long bottom)
{
    RECT rect;

    return GetWindowRect(windows[window], &rect) && rect.left == left && rect.top == top &&
           rect.right == right && rect.bottom == bottom;
}

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static void *make(const char *title, unsigned long ex_style, int x, int y)
{
    return CreateWindowExA(ex_style, "DisplayOwners", title, WS_OVERLAPPEDWINDOW | WS_VISIBLE, x, y,
                           240, 160, 0, 0, GetModuleHandleA(0), 0);
}

static unsigned long __stdcall owner(void *unused)
{
    int index;
    int turn;

    (void) unused;
    for (index = LIMITED; index <= FILLS; index++) {
        windows[index] = make("maximized", 0, 60, 60);
        ShowWindow(windows[index], SW_MAXIMIZE);
    }
    windows[PLAIN] = make("plain", 0, 40, 40);
    windows[TOOL] = make("tool", WS_EX_TOOLWINDOW, 100, 100);
    windows[AWAY] = make("away", 0, 3000, 3000);
    pump();
    SetEvent(done);

    /* The first change comes while this thread waits for something else. */
    WaitForSingleObject(go, INFINITE);
    pump();
    SetEvent(done);

    /* The second while it waits for a send, as a loop with MsgWaitForMultipleObjects does. */
    woken = MsgWaitForMultipleObjects(0, 0, 0, LONG_ENOUGH, QS_SENDMESSAGE);
    pump();
    SetEvent(done);

    /* Then one full-screen program's change, which places nothing, and its end. */
    for (turn = 0; turn < 2; turn++) {
        told |= MsgWaitForMultipleObjects(0, 0, 0, LONG_ENOUGH, QS_SENDMESSAGE);
        pump();
        SetEvent(done);
    }

    /* A change after which this thread maximizes its window before it looks. */
    WaitForSingleObject(go, INFINITE);
    ShowWindow(windows[PLAIN], SW_MAXIMIZE);
    pump();
    SetEvent(done);

    /* The window put back, once as an icon too, and then a last change. */
    WaitForSingleObject(go, INFINITE);
    ShowWindow(windows[PLAIN], SW_RESTORE);
    ShowWindow(windows[PLAIN], SW_MINIMIZE);
    ShowWindow(windows[PLAIN], SW_RESTORE);
    pump();
    SetEvent(done);
    WaitForSingleObject(go, INFINITE);
    pump();
    SetEvent(done);

    WaitForSingleObject(go, INFINITE);
    for (index = 0; index < WINDOWS; index++) {
        DestroyWindow(windows[index]);
    }

    return 0;
}

static void put32(unsigned char *at, unsigned long value)
{
    at[0] = (unsigned char) value;
    at[1] = (unsigned char) (value >> 8);
    at[2] = (unsigned char) (value >> 16);
    at[3] = (unsigned char) (value >> 24);
}

static int change(unsigned long width, unsigned long height, unsigned long flags)
{
    app_fill(mode, 0, sizeof(mode));
    mode[36] = DEVMODE_BYTES;
    put32(mode + 40, DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT);
    put32(mode + 104, 32);
    put32(mode + 108, width);
    put32(mode + 112, height);
    heard_count = 0;

    return ChangeDisplaySettingsA(mode, flags) == 0 &&
           GetSystemMetrics(SM_CXSCREEN) == (int) width;
}

/* Whether the second thread has looked at its messages, woken by them. */
static int looked(void)
{
    return WaitForSingleObject(done, 2 * LONG_ENOUGH) == 0;
}

/* The second thread is let look at its messages, and this one waits until it has. */
static int let_look(void)
{
    SetEvent(go);

    return looked();
}

/* Where the plain window was last minimized and maximized, as GetWindowPlacement tells it. */
static int kept_places(POINT *minimized, POINT *maximized)
{
    WINDOWPLACEMENT placement;

    app_fill((unsigned char *) &placement, 0, sizeof(placement));
    placement.length = sizeof(placement);
    if (!GetWindowPlacement(windows[PLAIN], &placement)) {
        return 0;
    }
    *minimized = placement.ptMinPosition;
    *maximized = placement.ptMaxPosition;

    return 1;
}

/* Where everything is on the first screen, before a change and until its thread looks. */
static int at_start(void)
{
    return rect_is(LIMITED, -4, -4, 644, 484) && rect_is(WIDE, -4, -4, 804, 604) &&
           rect_is(SMALL, -4, -4, 396, 296) && rect_is(FILLS, -4, -4, 644, 484) &&
           rect_is(PLAIN, 40, 40, 280, 200) && rect_is(TOOL, 100, 100, 340, 260) &&
           rect_is(AWAY, 3000, 3000, 3240, 3160);
}

/* Asked before it is placed, and at no message larger than it answered. */
static int asked_first(void)
{
    int asked = first(LIMITED, WM_GETMINMAXINFO);
    int index;

    if (asked < 0 || asked > first(LIMITED, WM_WINDOWPOSCHANGING)) {
        return 0;
    }
    for (index = 0; index < heard_count; index++) {
        if (heard[index].window == LIMITED &&
            (heard[index].width > limits[LIMITED].x || heard[index].height > limits[LIMITED].y)) {
            return 0;
        }
    }

    return rect_is(LIMITED, -4, -4, 644, 484);
}

/* The one that fills the screen: asked as it was, told it is maximized, then of the screen. */
static int told_in_order(void)
{
    int asked = first(FILLS, WM_GETMINMAXINFO);
    int size = first(FILLS, WM_SIZE);
    int moved = first(PLAIN, WM_MOVE);

    return asked >= 0 && heard[asked].width == 648 && size > asked &&
           heard[size].wparam == SIZE_MAXIMIZED && first(FILLS, WM_DISPLAYCHANGE) > size &&
           moved > first(PLAIN, WM_WINDOWPOSCHANGING) && first(PLAIN, WM_DISPLAYCHANGE) > moved;
}

/* A tool window and one off the work area are told of the screen and not placed. */
static int left_alone(void)
{
    return first(TOOL, WM_WINDOWPOSCHANGING) < 0 && first(TOOL, WM_DISPLAYCHANGE) >= 0 &&
           first(AWAY, WM_WINDOWPOSCHANGING) < 0 && first(AWAY, WM_DISPLAYCHANGE) >= 0 &&
           rect_is(TOOL, 100, 100, 340, 260) && rect_is(AWAY, 3000, 3000, 3240, 3160);
}

void mainCRTStartup(void)
{
    static WNDCLASSA window_class;
    unsigned long checks = 0;
    POINT minimized;
    POINT maximized;
    void *thread;

    window_class.lpfnWndProc = (void *) window_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "DisplayOwners";
    RegisterClassA(&window_class);
    go = CreateEventA(0, 0, 0, 0);
    done = CreateEventA(0, 0, 0, 0);
    thread = CreateThread(0, 0, (void *) owner, 0, 0, 0);
    WaitForSingleObject(done, LONG_ENOUGH);

    if (at_start() && change(800, 600, 0) && at_start()) {
        checks |= APP_OWNERS_LEFT;
    }
    if (let_look()) {
        if (asked_first()) {
            checks |= APP_OWNERS_ASKED;
        }
        if (told_in_order()) {
            checks |= APP_OWNERS_ORDER;
        }
        if (left_alone()) {
            checks |= APP_OWNERS_ALONE;
        }
        if (rect_is(FILLS, -4, -4, 804, 604) && rect_is(WIDE, -4, -4, 804, 604) &&
            rect_is(SMALL, 0, 0, 400, 300) && rect_is(PLAIN, 50, 50, 290, 210)) {
            checks |= APP_OWNERS_PLACED;
        }
    }

    /*
     * The way back, the second thread waiting: the window that fills more than
     * the screen now is cut to it, and one that no longer filled the screen
     * goes as one that is not maximized does.
     */
    Sleep(50);
    if (change(640, 480, 0) && looked()) {
        if (woken == 0) {
            checks |= APP_OWNERS_WOKEN;
        }
        if (rect_is(LIMITED, 0, 0, 640, 480) && rect_is(WIDE, -4, -4, 644, 484) &&
            rect_is(FILLS, -4, -4, 644, 484) && rect_is(PLAIN, 41, 41, 281, 201)) {
            checks |= APP_OWNERS_BACK;
        }
    }

    /* Nothing is placed, and yet the waiting thread is woken to hear of the screen. */
    Sleep(50);
    if (change(800, 600, CDS_FULLSCREEN) && looked() && rect_is(FILLS, -4, -4, 644, 484) &&
        rect_is(PLAIN, 41, 41, 281, 201) && first(PLAIN, WM_DISPLAYCHANGE) >= 0 &&
        first(PLAIN, WM_WINDOWPOSCHANGING) < 0 && change(640, 480, CDS_FULLSCREEN) && looked() &&
        rect_is(PLAIN, 41, 41, 281, 201)) {
        checks |= APP_OWNERS_FULLSCREEN;
        if (told == 0) {
            checks |= APP_OWNERS_TOLD;
        }
    }

    if (change(800, 600, 0) && let_look() && rect_is(PLAIN, -4, -4, 804, 604)) {
        checks |= APP_OWNERS_SHOWN;
    }
    if (let_look() && kept_places(&minimized, &maximized) && minimized.x == 0 &&
        maximized.x == -4 && maximized.y == -4 && change(640, 480, 0) && let_look() &&
        kept_places(&minimized, &maximized) && minimized.x == -1 && minimized.y == -1 &&
        maximized.x == -1 && maximized.y == -1) {
        checks |= APP_OWNERS_FORGOTTEN;
    }

    SetEvent(go);
    if (WaitForSingleObject(thread, LONG_ENOUGH) == 0) {
        checks |= APP_OWNERS_ENDED;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
