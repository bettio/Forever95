/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What a window that clips its children, and its children, are told of their
 * frames and backgrounds inside the calls that place or destroy them, as
 * Q48CCA saw Windows 95 tell its controls' parent and its controls. A child
 * resized and left owing any of itself has its parent erased first: one
 * moved as well is drawn whole, one grown in place by part, and one that
 * never painted owes its whole frame again. One with no frame that only
 * shrank, owing nothing, is told nothing. It reports what it found in its
 * exit status (ADR-029).
 */

#include "app_checks.h"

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
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd,
                                                unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax,
                                                unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CLIPCHILDREN 0x02000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WM_NCPAINT 0x0085U
#define WM_ERASEBKGND 0x0014U
#define GWL_ID (-12)
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define PM_REMOVE 0x0001U
#define COLOR_WINDOW 5

#define TOLD_MAX 16
/* NCPAINT for the whole window, by its wParam of 1, and by a region. */
#define NC_WHOLE 1
#define NC_PART 2
#define ERASED 3

/* What one window was told: which window (0 the parent, a child by its id), and what. */
typedef struct
{
    long id;
    int what;
} Told;

static void *parent;
static int telling;
static Told told[TOLD_MAX];
static unsigned int told_count;

static void note(void *hwnd, unsigned int message, unsigned int wparam)
{
    if (!telling || told_count >= TOLD_MAX) {
        return;
    }
    if (message == WM_NCPAINT) {
        told[told_count].what = wparam == 1 ? NC_WHOLE : NC_PART;
    } else if (message == WM_ERASEBKGND) {
        told[told_count].what = ERASED;
    } else {
        return;
    }
    told[told_count].id = hwnd == parent ? 0 : GetWindowLongA(hwnd, GWL_ID);
    told_count++;
}

static long __stdcall told_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    note(hwnd, message, wparam);
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void register_class(const char *name)
{
    WNDCLASSA wc;

    wc.style = 0;
    wc.lpfnWndProc = (void *) told_proc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = GetModuleHandleA(0);
    wc.hIcon = 0;
    wc.hCursor = 0;
    wc.hbrBackground = (void *) (COLOR_WINDOW + 1);
    wc.lpszMenuName = 0;
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static void *child(long id, int x, int y, int cx, int cy)
{
    return CreateWindowExA(0, "F95_CLIP_K", "", WS_CHILD | WS_VISIBLE, x, y, cx, cy, parent,
                           (void *) id, GetModuleHandleA(0), 0);
}

/* Every paint owed, painted, so that nothing is owed before a step. */
static void pump(void)
{
    MSG message;
    int rounds = 0;

    while (rounds++ < 64 && PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static void listen(void)
{
    told_count = 0;
    telling = 1;
}

/* What was told while listening, exactly: pairs of a window and what it was told. */
static int told_exactly(const long *expected, unsigned int pairs)
{
    telling = 0;
    if (told_count != pairs) {
        return 0;
    }
    for (unsigned int index = 0; index < pairs; index++) {
        if (told[index].id != expected[2 * index] || told[index].what != expected[2 * index + 1]) {
            return 0;
        }
    }
    return 1;
}

/* Moved and narrowed: the parent erased first, then the child drawn whole. */
static unsigned long check_moved(void *k1)
{
    static const long expected[] = {0, ERASED, 1, NC_WHOLE, 1, ERASED};

    pump();
    listen();
    SetWindowPos(k1, 0, 20, 15, 80, 20, SWP_NOZORDER | SWP_NOACTIVATE);

    return told_exactly(expected, 3) ? APP_GUI_CLIP_MOVED : 0;
}

/* Grown in place, of a class that does not redraw: the parent first, then the child by part. */
static unsigned long check_grown(void *k2)
{
    static const long expected[] = {0, ERASED, 2, NC_PART, 2, ERASED};

    pump();
    listen();
    SetWindowPos(k2, 0, 0, 0, 140, 20, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);

    return told_exactly(expected, 3) ? APP_GUI_CLIP_GROWN : 0;
}

/* Narrowed in place, owing nothing: only the parent, for the strip it left. */
static unsigned long check_shrunk(void *k2)
{
    static const long expected[] = {0, ERASED};

    pump();
    listen();
    SetWindowPos(k2, 0, 0, 0, 100, 20, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);

    return told_exactly(expected, 1) ? APP_GUI_CLIP_SHRUNK : 0;
}

/* Narrowed before it ever painted: it owes all of itself again, frame and all. */
static unsigned long check_never_painted(void)
{
    static const long expected[] = {0, ERASED, 3, NC_WHOLE, 3, ERASED};
    void *k3;

    pump();
    k3 = child(3, 10, 90, 100, 20);
    listen();
    SetWindowPos(k3, 0, 0, 0, 80, 20, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);

    return k3 != 0 && told_exactly(expected, 3) ? APP_GUI_CLIP_NEVER_PAINTED : 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *k1;
    void *k2;

    register_class("F95_CLIP_P");
    register_class("F95_CLIP_K");
    parent = CreateWindowExA(0, "F95_CLIP_P", "clip",
                             WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VISIBLE, 40, 40, 400, 300,
                             0, 0, GetModuleHandleA(0), 0);
    k1 = parent != 0 ? child(1, 10, 10, 100, 20) : 0;
    k2 = parent != 0 ? child(2, 10, 50, 100, 20) : 0;
    if (parent == 0 || k1 == 0 || k2 == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    checks |= check_moved(k1);
    checks |= check_grown(k2);
    checks |= check_shrunk(k2);
    checks |= check_never_painted();

    DestroyWindow(parent);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
