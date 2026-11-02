/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Q09EXPOS's own steps, in one process: window a at 40,40 and b over its
 * corner at 200,120. b is shown, destroyed, made again, moved away, moved
 * back, hidden and destroyed while hidden. Each step's messages, to both
 * windows, and the paints that follow it are held to the sequence Windows 95
 * produced for the same step, entry for entry. One bit per step that matched,
 * with the app_checks signature (ADR-029).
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
__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) void *__stdcall GetTopWindow(void *hWnd);
__declspec(dllimport) int __stdcall MoveWindow(void *hWnd, int X, int Y, int nWidth, int nHeight,
                                               int bRepaint);

#define WM_DESTROY 0x0002U
#define WM_MOVE 0x0003U
#define WM_SIZE 0x0005U
#define WM_ACTIVATE 0x0006U
#define WM_SETFOCUS 0x0007U
#define WM_KILLFOCUS 0x0008U
#define WM_GETTEXT 0x000DU
#define WM_PAINT 0x000FU
#define WM_ERASEBKGND 0x0014U
#define WM_SHOWWINDOW 0x0018U
#define WM_ACTIVATEAPP 0x001CU
#define WM_GETMINMAXINFO 0x0024U
#define WM_WINDOWPOSCHANGING 0x0046U
#define WM_WINDOWPOSCHANGED 0x0047U
#define WM_NCDESTROY 0x0082U
#define WM_NCCALCSIZE 0x0083U
#define WM_NCPAINT 0x0085U
#define WM_NCACTIVATE 0x0086U
#define WM_TIMER 0x0113U
#define WM_QUERYNEWPALETTE 0x030FU
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_HIDE 0
#define SW_SHOW 5
#define COLOR_WINDOW 5

#define PUMP_TIMER 1
#define PUMP_MS 10
#define RECORD_CAP 64
#define PAINT_CAP 8

/* One message as the check sees it: which window, what, and the one argument that matters. */
typedef struct
{
    char who;
    unsigned int message;
    unsigned long argument;
} Entry;

typedef struct
{
    char who;
    long left;
    long top;
    long right;
    long bottom;
    int erase;
} Painted;

/* NCPAINT's wParam: 1 for the whole frame, a region for part of it. */
#define WHOLE 1
#define PART 2

/* NCACTIVATE and ACTIVATE: the state, and which window lParam names. */
#define STATE(active, named) (((unsigned long) (active) << 8) | (unsigned long) (named))

static void *window_a;
static void *window_b;
static Entry records[RECORD_CAP];
static int record_count;
static Painted paints[PAINT_CAP];
static int paint_count;

static char who(void *hwnd)
{
    if (hwnd == 0) {
        return '0';
    }
    if (hwnd == window_a) {
        return 'a';
    }
    if (hwnd == window_b) {
        return 'b';
    }
    return 'o';
}

static unsigned long argument(unsigned int message, unsigned int wparam, long lparam)
{
    switch (message) {
    case WM_SHOWWINDOW:
    case WM_ACTIVATEAPP:
    case WM_NCCALCSIZE:
        return wparam;
    case WM_WINDOWPOSCHANGING:
    case WM_WINDOWPOSCHANGED:
        return ((const WINDOWPOS *) lparam)->flags;
    case WM_NCACTIVATE:
    case WM_ACTIVATE:
        return STATE(wparam & 0xFFFFU, who((void *) lparam));
    case WM_KILLFOCUS:
    case WM_SETFOCUS:
        return (unsigned long) who((void *) wparam);
    case WM_NCPAINT:
        return wparam == 1 ? WHOLE : PART;
    default:
        return 0;
    }
}

static void record(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (record_count < RECORD_CAP) {
        records[record_count].who = who(hwnd);
        records[record_count].message = message;
        records[record_count].argument = argument(message, wparam, lparam);
    }
    record_count++;
}

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_TIMER) {
        return 0;
    }

    record(hwnd, message, wparam, lparam);

    if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(hwnd, &paint);
        if (paint_count < PAINT_CAP) {
            paints[paint_count].who = who(hwnd);
            paints[paint_count].left = paint.rcPaint.left;
            paints[paint_count].top = paint.rcPaint.top;
            paints[paint_count].right = paint.rcPaint.right;
            paints[paint_count].bottom = paint.rcPaint.bottom;
            paints[paint_count].erase = paint.fErase;
        }
        paint_count++;
        EndPaint(hwnd, &paint);
        return 0;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* Everything the step left to deliver: a timer comes out only after every paint (Q05TIMER). */
static void pump(void)
{
    MSG message;

    SetTimer(window_a, PUMP_TIMER, PUMP_MS, 0);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        if (message.message == WM_TIMER && message.hwnd == window_a) {
            break;
        }
        DispatchMessageA(&message);
    }
    KillTimer(window_a, PUMP_TIMER);
}

static void begin(void)
{
    record_count = 0;
    paint_count = 0;
}

static int matches(const Entry *expected, int expected_count, const Painted *painted,
                   int painted_count)
{
    int index;

    if (record_count != expected_count || paint_count != painted_count) {
        return 0;
    }
    for (index = 0; index < expected_count; index++) {
        if (records[index].who != expected[index].who ||
            records[index].message != expected[index].message ||
            records[index].argument != expected[index].argument) {
            return 0;
        }
    }
    for (index = 0; index < painted_count; index++) {
        if (paints[index].who != painted[index].who ||
            paints[index].left != painted[index].left ||
            paints[index].top != painted[index].top ||
            paints[index].right != painted[index].right ||
            paints[index].bottom != painted[index].bottom ||
            paints[index].erase != painted[index].erase) {
            return 0;
        }
    }
    return 1;
}

#define COUNT(array) ((int) (sizeof(array) / sizeof((array)[0])))

/* The first window shown: every window of the application hears it is active (setup 08-24). */
static const Entry show_a[] = {
    {'a', WM_SHOWWINDOW, 1},
    {'a', WM_WINDOWPOSCHANGING, 0x43},
    {'a', WM_QUERYNEWPALETTE, 0},
    {'a', WM_WINDOWPOSCHANGING, 0x03},
    {'a', WM_ACTIVATEAPP, 1},
    {'b', WM_ACTIVATEAPP, 1},
    {'a', WM_NCACTIVATE, STATE(1, '0')},
    {'a', WM_GETTEXT, 0},
    {'a', WM_ACTIVATE, STATE(1, '0')},
    {'a', WM_SETFOCUS, '0'},
    {'a', WM_NCPAINT, WHOLE},
    {'a', WM_GETTEXT, 0},
    {'a', WM_ERASEBKGND, 0},
    /* Not 0x1847: b was made after a, so a was not on top (setup 21). */
    {'a', WM_WINDOWPOSCHANGED, 0x1843},
    {'a', WM_SIZE, 0},
    {'a', WM_MOVE, 0},
    {'a', WM_PAINT, 0},
};
static const Painted show_a_paints[] = {{'a', 0, 0, 312, 213, 0}};

/* The second: a gives way, naming b, before b's palette is asked for (setup 25-43). */
static const Entry show_b[] = {
    {'b', WM_SHOWWINDOW, 1},
    {'b', WM_WINDOWPOSCHANGING, 0x43},
    {'a', WM_NCACTIVATE, STATE(0, 'b')},
    {'a', WM_GETTEXT, 0},
    {'a', WM_ACTIVATE, STATE(0, 'b')},
    {'b', WM_QUERYNEWPALETTE, 0},
    {'b', WM_WINDOWPOSCHANGING, 0x03},
    {'b', WM_NCACTIVATE, STATE(1, 'a')},
    {'b', WM_GETTEXT, 0},
    {'b', WM_ACTIVATE, STATE(1, 'a')},
    {'a', WM_KILLFOCUS, 'b'},
    {'b', WM_SETFOCUS, 'a'},
    {'b', WM_NCPAINT, WHOLE},
    {'b', WM_GETTEXT, 0},
    {'b', WM_ERASEBKGND, 0},
    /* Nor was b, once a had been shown and raised (setup 40). */
    {'b', WM_WINDOWPOSCHANGED, 0x1843},
    {'b', WM_SIZE, 0},
    {'b', WM_MOVE, 0},
    {'b', WM_PAINT, 0},
};
static const Painted show_b_paints[] = {{'b', 0, 0, 312, 213, 0}};

/*
 * b destroyed: a is told at once what it shows again, is handed the
 * foreground and brought up, and paints the uncovered corner (destroy_b).
 */
static const Entry destroy_b[] = {
    {'b', WM_WINDOWPOSCHANGING, 0x97},
    {'a', WM_NCPAINT, PART},
    {'a', WM_GETTEXT, 0},
    {'a', WM_ERASEBKGND, 0},
    {'b', WM_WINDOWPOSCHANGED, 0x1897},
    {'b', WM_NCACTIVATE, STATE(0, 'a')},
    {'b', WM_ACTIVATE, STATE(0, 'a')},
    {'a', WM_QUERYNEWPALETTE, 0},
    {'a', WM_WINDOWPOSCHANGING, 0x03},
    {'a', WM_NCPAINT, WHOLE},
    {'a', WM_GETTEXT, 0},
    {'a', WM_ERASEBKGND, 0},
    {'a', WM_WINDOWPOSCHANGED, 0x1803},
    {'a', WM_NCACTIVATE, STATE(1, 'b')},
    {'a', WM_ACTIVATE, STATE(1, 'b')},
    {'b', WM_KILLFOCUS, 'a'},
    {'a', WM_SETFOCUS, 'b'},
    {'b', WM_DESTROY, 0},
    {'b', WM_NCDESTROY, 0},
    {'a', WM_PAINT, 0},
};
static const Painted corner[] = {{'a', 156, 57, 312, 213, 0}};

/* b moved off a: its own frame and background, then a's, then both paint, the top one first. */
static const Entry move_away[] = {
    {'b', WM_WINDOWPOSCHANGING, 0x14},
    {'b', WM_GETMINMAXINFO, 0},
    {'b', WM_NCCALCSIZE, 1},
    {'b', WM_NCPAINT, WHOLE},
    {'b', WM_GETTEXT, 0},
    {'b', WM_ERASEBKGND, 0},
    {'a', WM_NCPAINT, PART},
    {'a', WM_GETTEXT, 0},
    {'a', WM_ERASEBKGND, 0},
    {'b', WM_WINDOWPOSCHANGED, 0x14},
    {'b', WM_MOVE, 0},
    {'b', WM_SIZE, 0},
    {'b', WM_PAINT, 0},
    {'a', WM_PAINT, 0},
};
static const Painted move_away_paints[] = {{'b', 0, 0, 232, 133, 0}, {'a', 156, 57, 312, 213, 0}};

/* b moved back over a: a is told nothing (move_back). */
static const Entry move_back[] = {
    {'b', WM_WINDOWPOSCHANGING, 0x14},
    {'b', WM_GETMINMAXINFO, 0},
    {'b', WM_NCCALCSIZE, 1},
    {'b', WM_NCPAINT, WHOLE},
    {'b', WM_GETTEXT, 0},
    {'b', WM_ERASEBKGND, 0},
    {'b', WM_WINDOWPOSCHANGED, 0x14},
    {'b', WM_MOVE, 0},
    {'b', WM_SIZE, 0},
    {'b', WM_PAINT, 0},
};
static const Painted whole_b[] = {{'b', 0, 0, 312, 213, 0}};

/* b hidden: as destroyed, less the destruction (hide_b). */
static const Entry hide_b[] = {
    {'b', WM_SHOWWINDOW, 0},
    {'b', WM_WINDOWPOSCHANGING, 0x83},
    {'a', WM_NCPAINT, PART},
    {'a', WM_GETTEXT, 0},
    {'a', WM_ERASEBKGND, 0},
    {'b', WM_WINDOWPOSCHANGED, 0x1887},
    {'b', WM_NCACTIVATE, STATE(0, 'a')},
    {'b', WM_ACTIVATE, STATE(0, 'a')},
    {'a', WM_QUERYNEWPALETTE, 0},
    {'a', WM_WINDOWPOSCHANGING, 0x03},
    {'a', WM_NCPAINT, WHOLE},
    {'a', WM_GETTEXT, 0},
    {'a', WM_ERASEBKGND, 0},
    {'a', WM_WINDOWPOSCHANGED, 0x1803},
    {'a', WM_NCACTIVATE, STATE(1, 'b')},
    {'a', WM_ACTIVATE, STATE(1, 'b')},
    {'b', WM_KILLFOCUS, 'a'},
    {'a', WM_SETFOCUS, 'b'},
    {'a', WM_PAINT, 0},
};

/* A hidden window uncovers nothing when it goes (destroy_hidden_b). */
static const Entry destroy_hidden_b[] = {
    {'b', WM_DESTROY, 0},
    {'b', WM_NCDESTROY, 0},
};

static void *create(const char *title, int x, int y)
{
    return CreateWindowExA(0, "F95_UNCOVER", title, WS_OVERLAPPEDWINDOW, x, y, 320, 240, 0, 0,
                           GetModuleHandleA(0), 0);
}

static void show(void *window)
{
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long bits = 0;

    /* Q09EXPOS's class redraws on a change of either size (CS_HREDRAW | CS_VREDRAW). */
    window_class.style = 0x0002 | 0x0001;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_UNCOVER";
    RegisterClassA(&window_class);

    window_a = create("Q09A", 40, 40);
    window_b = create("Q09B", 200, 120);
    if (window_a == 0 || window_b == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    begin();
    show(window_a);
    pump();
    if (matches(show_a, COUNT(show_a), show_a_paints, COUNT(show_a_paints))) {
        bits |= APP_GUI_UNCOVER_SHOW_FIRST;
    }

    begin();
    show(window_b);
    pump();
    if (matches(show_b, COUNT(show_b), show_b_paints, COUNT(show_b_paints)) &&
        GetTopWindow(0) == window_b) {
        bits |= APP_GUI_UNCOVER_SHOW_SECOND;
    }

    begin();
    DestroyWindow(window_b);
    pump();
    if (matches(destroy_b, COUNT(destroy_b), corner, COUNT(corner)) &&
        GetTopWindow(0) == window_a) {
        bits |= APP_GUI_UNCOVER_DESTROYED;
    }

    window_b = create("Q09B", 200, 120);
    show(window_b);
    pump();

    begin();
    MoveWindow(window_b, 320, 240, 240, 160, 1);
    pump();
    if (matches(move_away, COUNT(move_away), move_away_paints, COUNT(move_away_paints))) {
        bits |= APP_GUI_UNCOVER_MOVED_AWAY;
    }

    begin();
    MoveWindow(window_b, 200, 120, 320, 240, 1);
    pump();
    if (matches(move_back, COUNT(move_back), whole_b, COUNT(whole_b))) {
        bits |= APP_GUI_UNCOVER_MOVED_BACK;
    }

    begin();
    ShowWindow(window_b, SW_HIDE);
    pump();
    if (matches(hide_b, COUNT(hide_b), corner, COUNT(corner)) && GetTopWindow(0) == window_a) {
        bits |= APP_GUI_UNCOVER_HIDDEN;
    }

    begin();
    DestroyWindow(window_b);
    pump();
    if (matches(destroy_hidden_b, COUNT(destroy_hidden_b), 0, 0)) {
        bits |= APP_GUI_UNCOVER_HIDDEN_GONE;
    }

    DestroyWindow(window_a);
    ExitProcess(APP_CHECKS_STATUS(bits));
}
