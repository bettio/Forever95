/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What goes along with a child placed in a window that clips its children,
 * where app_gui_clip_paint.c holds what the windows are told: the child's own
 * children, what it owes of itself, and its pixels, which one placed before
 * it in the same batch may have drawn over. What it changes under a popup
 * that keeps the pixels it covers is drawn again when that goes, and a child
 * of another thread uncovered by it is woken to paint. Then the focus: a
 * child destroyed whose parent gives it back every time has it to its end,
 * and leaves it with nobody (Q40MDI, destroywin). It reports what it found in
 * its exit status (ADR-029).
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

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    void *hdc;
    int fErase;
    RECT rcPaint;
    int fRestore;
    int fIncUpdate;
    unsigned char rgbReserved[32];
} PAINTSTRUCT;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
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
__declspec(dllimport) void *__stdcall BeginDeferWindowPos(int nNumWindows);
__declspec(dllimport) void *__stdcall DeferWindowPos(void *hWinPosInfo, void *hWnd,
                                                     void *hWndInsertAfter, int x, int y, int cx,
                                                     int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall EndDeferWindowPos(void *hWinPosInfo);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall InvalidateRect(void *hWnd, const RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall GetUpdateRect(void *hWnd, RECT *lpRect, int bErase);
__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) void *__stdcall GetFocus(void);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd,
                                                unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax,
                                                unsigned int wRemoveMsg);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                               unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                long lParam);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_POPUP 0x80000000UL
#define WS_CLIPCHILDREN 0x02000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define CS_SAVEBITS 0x0800UL
#define WM_DESTROY 0x0002U
#define WM_NCDESTROY 0x0082U
#define WM_SETFOCUS 0x0007U
#define WM_PAINT 0x000FU
#define WM_CLOSE 0x0010U
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define SWP_SHOWWINDOW 0x0040U
#define PLACED (SWP_NOZORDER | SWP_NOACTIVATE)
#define PM_REMOVE 0x0001U
#define SW_HIDE 0

#define GRAY 0x00C0C0C0UL
#define RED 0x000000FFUL
#define BLUE 0x00FF0000UL

static void *parent;
/* The child the parent hands the focus back to, whenever it is handed it. */
static void *hands_back;
static void *across;
static void *across_parent;
static void *made;
static void *painted;
/* Who has the focus as a child of the last class goes. */
static void *focus_at_end;

static long __stdcall parent_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_SETFOCUS && hands_back != 0) {
        SetFocus(hands_back);
        return 0;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* The other thread's child: it tells of each of its paints, and its thread ends with it. */
static long __stdcall across_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    PAINTSTRUCT paint;

    if (message == WM_PAINT) {
        BeginPaint(hwnd, &paint);
        EndPaint(hwnd, &paint);
        SetEvent(painted);
        return 0;
    }
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static long __stdcall last_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_NCDESTROY) {
        focus_at_end = GetFocus();
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void register_class(const char *name, void *proc, unsigned long style, void *brush)
{
    WNDCLASSA wc;

    wc.style = style;
    wc.lpfnWndProc = proc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = GetModuleHandleA(0);
    wc.hIcon = 0;
    wc.hCursor = 0;
    wc.hbrBackground = brush;
    wc.lpszMenuName = 0;
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static void *child_in(void *of, const char *name, int x, int y, int cx, int cy)
{
    return CreateWindowExA(0, name, "", WS_CHILD | WS_VISIBLE, x, y, cx, cy, of, 0,
                           GetModuleHandleA(0), 0);
}

static void pump(void)
{
    MSG message;
    int rounds = 0;

    while (rounds++ < 64 && PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

/* Whether @p object is signaled within three seconds, what is sent here meanwhile served. */
static int signaled(void *object)
{
    for (int round = 0; round < 300; round++) {
        pump();
        if (WaitForSingleObject(object, 10) == 0) {
            return 1;
        }
    }
    return 0;
}

/* The screen's pixel @p x and @p y into a window's place. */
static unsigned long pixel_at(RECT place, int x, int y)
{
    void *dc = GetDC(0);
    unsigned long color = GetPixel(dc, place.left + x, place.top + y);

    ReleaseDC(0, dc);
    return color;
}

static unsigned long check_carried(void)
{
    void *outer = child_in(parent, "F95_CARRY_RED", 10, 10, 100, 50);
    void *inner = child_in(outer, "F95_CARRY_BLUE", 20, 10, 30, 20);
    RECT before;
    RECT after;

    pump();
    GetWindowRect(inner, &before);
    SetWindowPos(outer, 0, 40, 30, 0, 0, SWP_NOSIZE | PLACED);
    GetWindowRect(inner, &after);

    int held = inner != 0 && after.left == before.left + 30 && after.top == before.top + 20 &&
               after.right == before.right + 30 && pixel_at(after, 15, 10) == BLUE;

    DestroyWindow(outer);
    return held ? APP_CLIP_CARRY_CHILDREN : 0;
}

/* What it owed past its new edge is gone, and what is left it still owes. */
static unsigned long check_owed_clipped(void)
{
    void *red = child_in(parent, "F95_CARRY_RED", 10, 10, 100, 20);
    RECT owed = {60, 0, 100, 20};
    RECT update = {0, 0, 0, 0};

    pump();
    InvalidateRect(red, &owed, 0);
    SetWindowPos(red, 0, 0, 0, 80, 20, SWP_NOMOVE | PLACED);

    int held = GetUpdateRect(red, &update, 0) && update.left == 60 && update.top == 0 &&
               update.right == 80 && update.bottom == 20;

    DestroyWindow(red);
    return held ? APP_CLIP_CARRY_OWED : 0;
}

/* Two children side by side go right by their width: the second's old place has the first's pixels.
 */
static unsigned long check_taken(void)
{
    void *red = child_in(parent, "F95_CARRY_RED", 10, 10, 50, 20);
    void *blue = child_in(parent, "F95_CARRY_BLUE", 60, 10, 50, 20);
    RECT at;
    void *batch;

    pump();
    GetWindowRect(red, &at);
    batch = BeginDeferWindowPos(2);
    batch = DeferWindowPos(batch, red, 0, 60, 10, 0, 0, SWP_NOSIZE | PLACED);
    batch = DeferWindowPos(batch, blue, 0, 110, 10, 0, 0, SWP_NOSIZE | PLACED);
    EndDeferWindowPos(batch);

    int held = blue != 0 && pixel_at(at, 25, 10) == GRAY && pixel_at(at, 75, 10) == RED &&
               pixel_at(at, 125, 10) == BLUE;

    DestroyWindow(red);
    DestroyWindow(blue);
    return held ? APP_CLIP_CARRY_TAKEN : 0;
}

/*
 * A popup that keeps what it covers, and a child moved under it: gone, it
 * must not put the child back where it was.
 */
static unsigned long check_under_popup(void)
{
    void *red = child_in(parent, "F95_CARRY_RED", 20, 20, 60, 20);
    RECT at;
    void *popup;

    pump();
    GetWindowRect(red, &at);
    popup = CreateWindowExA(0, "F95_CARRY_KEEPS", "", WS_POPUP, at.left - 10, at.top - 10, 100, 90,
                            parent, 0, GetModuleHandleA(0), 0);
    SetWindowPos(popup, 0, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_SHOWWINDOW | PLACED);
    pump();

    int covered = pixel_at(at, 30, 10) == BLUE;

    SetWindowPos(red, 0, 20, 60, 0, 0, SWP_NOSIZE | PLACED);
    ShowWindow(popup, SW_HIDE);
    pump();

    int held = covered && pixel_at(at, 30, 10) == GRAY && pixel_at(at, 30, 50) == RED;

    DestroyWindow(popup);
    DestroyWindow(red);
    return held ? APP_CLIP_CARRY_KEPT_BITS : 0;
}

static unsigned long __stdcall across_thread(void *parameter)
{
    MSG message;

    (void) parameter;
    across = child_in(across_parent, "F95_CARRY_ACROSS", 40, 10, 60, 20);
    SetEvent(made);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    return 0;
}

/*
 * The window they are all in owes a strip of itself and does not clip its
 * children, so nothing in it is drawn from inside the call: the other
 * thread's child is only told it owes what the one above it left.
 */
static unsigned long check_across(void)
{
    void *owing = child_in(parent, "F95_CARRY_BLUE", 10, 10, 200, 100);
    RECT strip = {0, 0, 200, 10};
    void *cover;
    unsigned long id;
    void *thread;

    across_parent = CreateWindowExA(0, "F95_CARRY_RED", "",
                                    WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 20, 200, 80, owing,
                                    0, GetModuleHandleA(0), 0);
    cover = child_in(across_parent, "F95_CARRY_BLUE", 10, 10, 60, 20);
    made = CreateEventA(0, 0, 0, 0);
    painted = CreateEventA(0, 0, 0, 0);
    pump();
    thread = CreateThread(0, 0, across_thread, 0, 0, &id);

    /* Painted, and then asleep in its loop: nothing but being woken has it paint again. */
    int held = signaled(made) && signaled(painted) && WaitForSingleObject(painted, 100) != 0;

    InvalidateRect(owing, &strip, 1);
    SetWindowPos(cover, 0, 10, 50, 0, 0, SWP_NOSIZE | PLACED);
    held = held && WaitForSingleObject(painted, 3000) == 0;

    PostMessageA(across, WM_CLOSE, 0, 0);
    held = signaled(thread) && held;

    DestroyWindow(owing);
    CloseHandle(thread);
    CloseHandle(made);
    CloseHandle(painted);
    return held ? APP_CLIP_CARRY_ACROSS : 0;
}

static unsigned long check_focus(void)
{
    void *last = child_in(parent, "F95_CARRY_LAST", 10, 10, 50, 20);

    SetFocus(last);

    int had = last != 0 && GetFocus() == last;

    hands_back = last;
    DestroyWindow(last);
    hands_back = 0;

    return had && focus_at_end == last && GetFocus() == 0 ? APP_CLIP_CARRY_FOCUS : 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *gray = CreateSolidBrush(GRAY);
    void *red = CreateSolidBrush(RED);
    void *blue = CreateSolidBrush(BLUE);

    register_class("F95_CARRY_P", (void *) parent_proc, 0, gray);
    register_class("F95_CARRY_RED", (void *) DefWindowProcA, 0, red);
    register_class("F95_CARRY_BLUE", (void *) DefWindowProcA, 0, blue);
    register_class("F95_CARRY_KEEPS", (void *) DefWindowProcA, CS_SAVEBITS, blue);
    register_class("F95_CARRY_ACROSS", (void *) across_proc, 0, blue);
    register_class("F95_CARRY_LAST", (void *) last_proc, 0, red);
    parent = CreateWindowExA(0, "F95_CARRY_P", "carry",
                             WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VISIBLE, 40, 40, 300, 200,
                             0, 0, GetModuleHandleA(0), 0);
    if (parent == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    checks |= check_carried();
    checks |= check_owed_clipped();
    checks |= check_taken();
    checks |= check_under_popup();
    checks |= check_across();
    checks |= check_focus();

    DestroyWindow(parent);
    DeleteObject(gray);
    DeleteObject(red);
    DeleteObject(blue);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
