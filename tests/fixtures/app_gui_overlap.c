/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * One of two processes whose windows overlap, placed where Q09EXPOS put its
 * two: the arguments are "x y hold rounds" for the lower one and
 * "x y close [fault]" for the upper one.
 *
 * The lower window waits until it is asked to close. Each round, another
 * process's window comes up over its corner and goes away again, and it
 * checks that it heard what Windows 95 tells a covered application: that it
 * lost the foreground, when the other came up, and that it has it back, when
 * the other was destroyed. A process that faults hands nothing back. It
 * checks that its corner was repainted then, from inside BeginPaint, as
 * Q09EXPOS's child_runs recorded, and that each upper window's post reached
 * it.
 *
 * The upper window uses the same class name in its own process, and tries
 * on the lower window what Q08SCOPE tried on another process's: it can find,
 * measure, post to and invalidate it, but not destroy it. What it
 * invalidates lies wholly under itself, so the lower window paints text
 * where none of it may show. It then closes itself on a timer, or faults in
 * its window procedure.
 *
 * One bit per rule that held, with the app_checks signature (ADR-029).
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
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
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
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void *__stdcall GetTopWindow(void *hWnd);
__declspec(dllimport) int __stdcall InvalidateRect(void *hWnd, const RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall TextOutA(void *hdc, int nXStart, int nYStart,
                                            const char *lpString, int cchString);

#define WM_DESTROY 0x0002U
#define WM_ACTIVATE 0x0006U
#define WM_SETFOCUS 0x0007U
#define WM_KILLFOCUS 0x0008U
#define WM_GETTEXT 0x000DU
#define WM_PAINT 0x000FU
#define WM_ERASEBKGND 0x0014U
#define WM_ACTIVATEAPP 0x001CU
#define WM_NCPAINT 0x0085U
#define WM_NCACTIVATE 0x0086U
#define WM_TIMER 0x0113U
#define WM_MARK 0x0501U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5

#define CLOSE_TIMER 1
#define CLOSE_AFTER_MS 300
#define MARK_VALUE 23
#define LOG_CAP 64
#define MAX_ROUNDS 4

/* Part of the lower window's client that the upper window covers entirely. */
#define UNDER_LEFT 160
#define UNDER_TOP 80
#define UNDER_RIGHT 300
#define UNDER_BOTTOM 200

/* An activation message as the check sees it: which, its state, and whether it names anyone. */
typedef struct
{
    unsigned int message;
    unsigned int state;
    char names;
} Heard;

static int upper;
static int fault;
static int rounds;
static void *own;
static int first_paint_whole;
static int paints;
static int repaints_right;
static int covered_paints_right;
static int in_paint;
static int inside_count;
static unsigned int inside[4];
static int marks;
static int app_named_other;
static Heard heard[LOG_CAP];
static int heard_count;

static const char *skip_spaces(const char *text)
{
    while (*text == ' ') {
        text++;
    }
    return text;
}

static const char *next_word(const char *text)
{
    while (*text != ' ' && *text != '\0') {
        text++;
    }
    return skip_spaces(text);
}

static int number(const char *text)
{
    int value = 0;

    while (*text >= '0' && *text <= '9') {
        value = value * 10 + (*text - '0');
        text++;
    }
    return value;
}

static int starts(const char *text, const char *word)
{
    while (*word != '\0') {
        if (*text != *word) {
            return 0;
        }
        text++;
        word++;
    }
    return *text == ' ' || *text == '\0';
}

static void hear(unsigned int message, unsigned int state, long named)
{
    if (heard_count < LOG_CAP) {
        heard[heard_count].message = message;
        heard[heard_count].state = state;
        heard[heard_count].names = named != 0 ? 'o' : '0';
    }
    heard_count++;
}

/*
 * The lower window's repaint of its corner: BeginPaint draws the frame and
 * erases before it returns, and hands out the corner's bounding box with
 * nothing left to erase (Q09EXPOS, child_runs 09-13).
 */
static void paint(void *hwnd)
{
    PAINTSTRUCT painted;

    in_paint = 1;
    inside_count = 0;
    BeginPaint(hwnd, &painted);
    in_paint = 0;

    if (paints == 0) {
        first_paint_whole = painted.rcPaint.left == 0 && painted.rcPaint.top == 0 &&
                            painted.rcPaint.right == 312 && painted.rcPaint.bottom == 213 &&
                            painted.fErase == 0;
    } else if (painted.rcPaint.left == 156 && painted.rcPaint.top == 57 &&
               painted.rcPaint.right == 312 && painted.rcPaint.bottom == 213 &&
               painted.fErase == 0 && inside_count == 3 && inside[0] == WM_NCPAINT &&
               inside[1] == WM_GETTEXT && inside[2] == WM_ERASEBKGND) {
        repaints_right++;
    } else if (painted.rcPaint.left == 0 && painted.rcPaint.top == 0 &&
               painted.rcPaint.right == 0 && painted.rcPaint.bottom == 0 &&
               painted.fErase == 0 && inside_count == 0) {
        /* What needs painting lies wholly under the other: none of it is handed out (Q19DRAW). */
        covered_paints_right++;
    }
    paints++;

    TextOutA(painted.hdc, 10, 10, upper ? "upper window" : "lower window", 12);
    if (!upper) {
        TextOutA(painted.hdc, UNDER_LEFT + 10, UNDER_TOP + 20, "under the other", 15);
    }
    EndPaint(hwnd, &painted);
}

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (in_paint && inside_count < 4) {
        inside[inside_count] = message;
        inside_count++;
        if (message == WM_NCPAINT && wparam == 1) {
            inside_count = 4;
        }
    }

    switch (message) {
    case WM_PAINT:
        paint(hwnd);
        return 0;

    case WM_NCACTIVATE:
    case WM_ACTIVATE:
        hear(message, wparam & 0xFFFFU, lparam);
        break;

    case WM_ACTIVATEAPP:
        hear(message, wparam, lparam);
        if (wparam != 0 && lparam != 0) {
            app_named_other = 1;
        }
        break;

    case WM_KILLFOCUS:
    case WM_SETFOCUS:
        hear(message, 0, (long) wparam);
        break;

    case WM_MARK:
        if (wparam == MARK_VALUE) {
            marks++;
        }
        return 0;

    case WM_TIMER:
        if (fault) {
            *(volatile int *) 0 = 1;
        }
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;

    default:
        break;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static int heard_is(int at, unsigned int message, unsigned int state, char names)
{
    return at < heard_count && at < LOG_CAP && heard[at].message == message &&
           heard[at].state == state && heard[at].names == names;
}

/*
 * First its own activation, then each round: told it lost the foreground,
 * the application and the focus when the upper window came up, and, unless
 * that process faulted, handed it all back when the window was destroyed.
 * Last, when it closes, it gives it up to nobody.
 */
static int activation_as_expected(void)
{
    int at = 0;
    int round;

    if (!heard_is(0, WM_ACTIVATEAPP, 1, '0') || !heard_is(1, WM_NCACTIVATE, 1, '0') ||
        !heard_is(2, WM_ACTIVATE, 1, '0') || !heard_is(3, WM_SETFOCUS, 0, '0')) {
        return 0;
    }
    at = 4;

    for (round = 0; round < rounds; round++) {
        if (!heard_is(at, WM_NCACTIVATE, 0, '0') || !heard_is(at + 1, WM_ACTIVATE, 0, '0') ||
            !heard_is(at + 2, WM_ACTIVATEAPP, 0, 'o') || !heard_is(at + 3, WM_KILLFOCUS, 0, '0')) {
            return 0;
        }
        at += 4;
        if (fault) {
            continue;
        }
        if (!heard_is(at, WM_ACTIVATEAPP, 1, 'o') || !heard_is(at + 1, WM_NCACTIVATE, 1, '0') ||
            !heard_is(at + 2, WM_ACTIVATE, 1, '0') || !heard_is(at + 3, WM_SETFOCUS, 0, '0')) {
            return 0;
        }
        at += 4;
    }

    if (!fault) {
        if (!heard_is(at, WM_NCACTIVATE, 0, '0') || !heard_is(at + 1, WM_ACTIVATE, 0, '0') ||
            !heard_is(at + 2, WM_ACTIVATEAPP, 0, '0') || !heard_is(at + 3, WM_KILLFOCUS, 0, '0')) {
            return 0;
        }
        at += 4;
    }

    return at == heard_count;
}

/*
 * Q08SCOPE, on another process's window: found, measured, posted to and
 * invalidated, never destroyed.
 */
static unsigned long try_the_other(void *other)
{
    unsigned long bits = 0;
    RECT rect;
    RECT under;

    if (other != 0 && IsWindow(other) && GetWindowRect(other, &rect) && rect.left == 40 &&
        rect.top == 40 && rect.right == 360 && rect.bottom == 280) {
        bits |= APP_GUI_OVERLAP_FOUND_OTHER;
    }
    if (other != 0 && PostMessageA(other, WM_MARK, MARK_VALUE, 0)) {
        bits |= APP_GUI_OVERLAP_POSTED_OTHER;
    }
    under.left = UNDER_LEFT;
    under.top = UNDER_TOP;
    under.right = UNDER_RIGHT;
    under.bottom = UNDER_BOTTOM;
    if (other != 0 && InvalidateRect(other, &under, 0)) {
        bits |= APP_GUI_OVERLAP_INVALIDATED_OTHER;
    }
    SetLastError(0);
    if (other != 0 && !DestroyWindow(other) && GetLastError() == 0 && IsWindow(other)) {
        bits |= APP_GUI_OVERLAP_OTHER_KEPT;
    }
    return bits;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    MSG message;
    unsigned long bits = 0;
    const char *arguments = next_word(skip_spaces(GetCommandLineA()));
    int x = number(arguments);
    int y;
    void *other;

    arguments = next_word(arguments);
    y = number(arguments);
    arguments = next_word(arguments);
    upper = starts(arguments, "close");
    arguments = next_word(arguments);
    if (upper) {
        fault = starts(arguments, "fault");
    } else {
        rounds = number(arguments);
        fault = starts(next_word(arguments), "fault");
    }

    /* Before this process's own window exists, the top one is the other process's. */
    other = upper ? GetTopWindow(0) : 0;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_OVERLAP";
    if (RegisterClassA(&window_class) != 0) {
        bits |= APP_GUI_OVERLAP_CLASS;
    }

    own = CreateWindowExA(0, "F95_OVERLAP", upper ? "F95 UPPER" : "F95 LOWER", WS_OVERLAPPEDWINDOW,
                          x, y, 320, 240, 0, 0, GetModuleHandleA(0), 0);
    if (own == 0) {
        ExitProcess(APP_CHECKS_STATUS(bits));
    }
    ShowWindow(own, SW_SHOW);
    UpdateWindow(own);

    if (upper) {
        bits |= try_the_other(other);
        if (GetTopWindow(0) == own && app_named_other) {
            bits |= APP_GUI_OVERLAP_ON_TOP;
        }
        SetTimer(own, CLOSE_TIMER, CLOSE_AFTER_MS, 0);
    }

    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }

    if (first_paint_whole) {
        bits |= APP_GUI_OVERLAP_PAINTED;
    }
    if (!upper && rounds <= MAX_ROUNDS && repaints_right == rounds &&
        covered_paints_right == rounds && paints == 2 * rounds + 1) {
        bits |= APP_GUI_OVERLAP_REPAINTED;
    }
    if (!upper && marks == rounds) {
        bits |= APP_GUI_OVERLAP_POSTS_ARRIVED;
    }
    if (!upper && activation_as_expected()) {
        bits |= APP_GUI_OVERLAP_ACTIVATION;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
