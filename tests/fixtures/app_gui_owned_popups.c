/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The windows a window owns go with it when it is minimized and come back
 * when it is restored, whichever thread does it (Q83ACT, Q95OWN, Q100USR). The
 * second thread has a window with a palette, another window the palette owns,
 * one that was never shown and one whose program keeps it on the screen, and
 * looks at its messages only when it is let. It minimizes and restores its
 * window itself; then the first thread does, as a taskbar's button would, and
 * does so twice before the second thread has looked. It reports what it found
 * in its exit status (ADR-029).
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
__declspec(dllimport) int __stdcall ShowOwnedPopups(void *hWnd, int fShow);
__declspec(dllimport) int __stdcall IsIconic(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CAPTION 0x00C00000UL
#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define SW_MINIMIZE 6
#define SW_RESTORE 9
#define SW_PARENTCLOSING 1
#define SW_PARENTOPENING 3
#define WM_SHOWWINDOW 0x0018U
#define PM_REMOVE 1U
#define LONG_ENOUGH 5000UL

enum
{
    OTHER,
    MAIN,
    PALETTE,
    INNER,
    UNSEEN,
    KEEPER,
    WINDOWS
};

/* What the second thread does when it is let: a command for its own window, a look, or its end. */
#define LOOK_ONLY 0
#define END (-1)

static void *windows[WINDOWS];
static void *go;
static void *done;
static volatile int turn;

/* The owned windows told that their owner closes or opens, in order. */
typedef struct
{
    int window;
    int opening;
} Told;

#define TOLD_MOST 16
static Told told[TOLD_MOST];
static volatile int told_count;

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

    if (message == WM_SHOWWINDOW && (lparam == SW_PARENTCLOSING || lparam == SW_PARENTOPENING)) {
        if (told_count < TOLD_MOST) {
            told[told_count].window = index;
            told[told_count].opening = wparam != 0 && lparam == SW_PARENTOPENING;
        }
        told_count++;
        if (index == KEEPER) {
            return 0;
        }
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static void make(int index, unsigned long style, int owner)
{
    windows[index] = CreateWindowExA(0, "OwnedPopups", "window", style, 40 * index, 40 * index, 200,
                                     120, owner >= 0 ? windows[owner] : 0, 0, GetModuleHandleA(0), 0);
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
    make(OTHER, WS_OVERLAPPEDWINDOW | WS_VISIBLE, -1);
    make(MAIN, WS_OVERLAPPEDWINDOW | WS_VISIBLE, -1);
    make(PALETTE, WS_POPUP | WS_CAPTION | WS_VISIBLE, MAIN);
    make(INNER, WS_POPUP | WS_CAPTION | WS_VISIBLE, PALETTE);
    make(UNSEEN, WS_POPUP | WS_CAPTION, MAIN);
    make(KEEPER, WS_POPUP | WS_CAPTION | WS_VISIBLE, MAIN);
    pump();
    SetEvent(done);

    for (;;) {
        WaitForSingleObject(go, 0xFFFFFFFFUL);
        if (turn == END) {
            break;
        }
        if (turn != LOOK_ONLY) {
            ShowWindow(windows[MAIN], turn);
        }
        pump();
        SetEvent(done);
    }
    for (index = WINDOWS - 1; index >= 0; index--) {
        DestroyWindow(windows[index]);
    }

    return 0;
}

static int let(int how)
{
    turn = how;
    SetEvent(go);

    return WaitForSingleObject(done, LONG_ENOUGH) == 0;
}

/* The palette and the window it owns are both as said; the others never change. */
static int palettes_shown(int shown)
{
    return (IsWindowVisible(windows[PALETTE]) != 0) == shown &&
           (IsWindowVisible(windows[INNER]) != 0) == shown && !IsWindowVisible(windows[UNSEEN]) &&
           IsWindowVisible(windows[KEEPER]) && IsWindowVisible(windows[OTHER]);
}

/* The next of those told, from the one at @p first: from the top down, or none of them. */
static int told_closing(int first)
{
    return told_count >= first + 3 && told[first].window == KEEPER && !told[first].opening &&
           told[first + 1].window == INNER && !told[first + 1].opening &&
           told[first + 2].window == PALETTE && !told[first + 2].opening;
}

static int told_opening(int first)
{
    return told_count >= first + 2 && told[first].window == INNER && told[first].opening &&
           told[first + 1].window == PALETTE && told[first + 1].opening;
}

/* Minimized and restored by its own thread. */
static int closed_by_itself(void)
{
    told_count = 0;

    return let(SW_MINIMIZE) && IsIconic(windows[MAIN]) && told_count == 3 && told_closing(0) &&
           palettes_shown(0);
}

static int opened_by_itself(void)
{
    told_count = 0;

    return let(SW_RESTORE) && !IsIconic(windows[MAIN]) && told_count == 2 && told_opening(0) &&
           palettes_shown(1);
}

/* By this thread: the window at once, those it owns as their thread looks. */
static int closed_from_here(void)
{
    told_count = 0;
    ShowWindow(windows[MAIN], SW_MINIMIZE);

    return IsIconic(windows[MAIN]) && told_count == 0 && let(LOOK_ONLY) && told_count == 3 &&
           told_closing(0) && palettes_shown(0);
}

static int opened_from_here(void)
{
    told_count = 0;
    ShowWindow(windows[MAIN], SW_RESTORE);

    return !IsIconic(windows[MAIN]) && told_count == 0 && let(LOOK_ONLY) && told_count == 2 &&
           told_opening(0) && palettes_shown(1);
}

/* Minimized and restored before their thread looks: they hear both, and show. */
static int opened_again(void)
{
    told_count = 0;
    ShowWindow(windows[MAIN], SW_MINIMIZE);
    ShowWindow(windows[MAIN], SW_RESTORE);

    return let(LOOK_ONLY) && told_closing(0) && palettes_shown(1) && !IsIconic(windows[MAIN]);
}

/* Left an icon before it looks, once shown and once not: none stays on the screen without it. */
static int closed_again(void)
{
    ShowWindow(windows[MAIN], SW_MINIMIZE);
    ShowWindow(windows[MAIN], SW_RESTORE);
    ShowWindow(windows[MAIN], SW_MINIMIZE);
    if (!let(LOOK_ONLY) || !palettes_shown(0)) {
        return 0;
    }
    ShowWindow(windows[MAIN], SW_RESTORE);
    ShowWindow(windows[MAIN], SW_MINIMIZE);

    return let(LOOK_ONLY) && palettes_shown(0) && IsIconic(windows[MAIN]);
}

/* ShowOwnedPopups on another thread's window. */
static int asked_from_here(void)
{
    ShowWindow(windows[MAIN], SW_RESTORE);
    if (!let(LOOK_ONLY) || !palettes_shown(1)) {
        return 0;
    }
    told_count = 0;
    if (!ShowOwnedPopups(windows[MAIN], 0) || !let(LOOK_ONLY) || told_count != 3 ||
        !told_closing(0) || !palettes_shown(0)) {
        return 0;
    }
    told_count = 0;

    return ShowOwnedPopups(windows[MAIN], 1) && let(LOOK_ONLY) && told_count == 2 &&
           told_opening(0) && palettes_shown(1);
}

void mainCRTStartup(void)
{
    static WNDCLASSA window_class;
    unsigned long checks = 0;
    void *thread;

    window_class.lpfnWndProc = (void *) window_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "OwnedPopups";
    RegisterClassA(&window_class);
    go = CreateEventA(0, 0, 0, 0);
    done = CreateEventA(0, 0, 0, 0);
    thread = CreateThread(0, 0, (void *) owner, 0, 0, 0);
    WaitForSingleObject(done, LONG_ENOUGH);

    if (closed_by_itself()) {
        checks |= APP_OWNED_CLOSED;
    }
    if (opened_by_itself()) {
        checks |= APP_OWNED_OPENED;
    }
    if (closed_from_here()) {
        checks |= APP_OWNED_CLOSED_FROM_HERE;
    }
    if (opened_from_here()) {
        checks |= APP_OWNED_OPENED_FROM_HERE;
    }
    if (opened_again()) {
        checks |= APP_OWNED_OPENED_AGAIN;
    }
    if (closed_again()) {
        checks |= APP_OWNED_CLOSED_AGAIN;
    }
    if (asked_from_here()) {
        checks |= APP_OWNED_ASKED_FROM_HERE;
    }

    turn = END;
    SetEvent(go);
    if (WaitForSingleObject(thread, LONG_ENOUGH) == 0) {
        checks |= APP_OWNED_ENDED;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
