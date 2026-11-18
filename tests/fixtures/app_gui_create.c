/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Creates and destroys windows the ways Windows 95 was measured doing it
 * (Q01CREAT, Q02CFAIL, Q07HANDL) and reports one bit per rule that held, with
 * the app_checks signature, since a program cannot print a verdict
 * (ADR-029). Its window procedure records every message, so the order of what
 * the window system sent is checked here, where it arrives.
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
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall LoadCursorA(void *hInstance, const char *lpCursorName);

#define WM_CREATE 0x0001U
#define WM_DESTROY 0x0002U
#define WM_SIZE 0x0005U
#define WM_SETTEXT 0x000CU
#define WM_GETTEXT 0x000DU
#define WM_GETTEXTLENGTH 0x000EU
#define WM_CLOSE 0x0010U
#define WM_QUERYOPEN 0x0013U
#define WM_SHOWWINDOW 0x0018U
#define WM_GETMINMAXINFO 0x0024U
#define WM_NCCREATE 0x0081U
#define WM_NCDESTROY 0x0082U
#define WM_NCCALCSIZE 0x0083U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define IDC_ARROW ((const char *) 32512)
#define IDC_IBEAM ((const char *) 32513)

#define MODE_NORMAL 0
#define MODE_REFUSE_NCCREATE 1
#define MODE_FAIL_CREATE 2
#define MODE_DESTROY_IN_CREATE 3

#define RECORD_CAP 64
#define TITLE "Forever95 window"
#define TITLE_LENGTH 16

static unsigned int record[RECORD_CAP];
static int recorded;
static int mode;
static const CREATESTRUCTA *first_create;
static int same_create;
static int params_passed;
static int destroyed_inside;
static unsigned long size_seen;
static char params_marker;

static void clear(void)
{
    recorded = 0;
}

static int recorded_as(const unsigned int *expected, int count)
{
    int index;

    if (recorded != count) {
        return 0;
    }
    for (index = 0; index < count; index++) {
        if (record[index] != expected[index]) {
            return 0;
        }
    }
    return 1;
}

/* Whether a message was received, anywhere in the record. */
static int received(unsigned int message)
{
    int index;

    for (index = 0; index < recorded; index++) {
        if (record[index] == message) {
            return 1;
        }
    }
    return 0;
}

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (recorded < RECORD_CAP) {
        record[recorded++] = message;
    }

    if (message == WM_NCCREATE || message == WM_CREATE) {
        const CREATESTRUCTA *create = (const CREATESTRUCTA *) lparam;

        if (message == WM_NCCREATE) {
            first_create = create;
        } else {
            same_create = create == first_create;
        }
        params_passed = create->lpCreateParams == &params_marker && create->x == 40 &&
                        create->y == 40 && create->cx == 320 && create->cy == 240 &&
                        create->hwndParent == 0 && create->style == (long) WS_OVERLAPPEDWINDOW;
    }
    if (message == WM_NCCREATE && mode == MODE_REFUSE_NCCREATE) {
        return 0;
    }
    if (message == WM_CREATE && mode == MODE_FAIL_CREATE) {
        return -1;
    }
    if (message == WM_CREATE && mode == MODE_DESTROY_IN_CREATE) {
        destroyed_inside = DestroyWindow(hwnd);
        return 0;
    }
    if (message == WM_SIZE) {
        size_seen = (unsigned long) lparam;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void *create(const char *class_name)
{
    return CreateWindowExA(0, class_name, TITLE, WS_OVERLAPPEDWINDOW, 40, 40, 320, 240, 0, 0,
                           GetModuleHandleA(0), &params_marker);
}

static unsigned long check_creation(void)
{
    static const unsigned int created[] = {WM_GETMINMAXINFO, WM_NCCREATE, WM_NCCALCSIZE,
                                           WM_CREATE};
    static const unsigned int refused[] = {WM_GETMINMAXINFO, WM_NCCREATE, WM_NCDESTROY};
    static const unsigned int failed[] = {WM_GETMINMAXINFO, WM_NCCREATE, WM_NCCALCSIZE, WM_CREATE,
                                          WM_DESTROY, WM_NCDESTROY};
    unsigned long bits = 0;
    void *window;

    clear();
    mode = MODE_NORMAL;
    window = create("F95_CREATE");
    if (window != 0 && recorded_as(created, 4)) {
        bits |= APP_GUI_CREATE_ORDER;
    }
    if (same_create && params_passed) {
        bits |= APP_GUI_CREATE_STRUCT;
    }
    DestroyWindow(window);

    clear();
    mode = MODE_REFUSE_NCCREATE;
    if (create("F95_CREATE") == 0 && recorded_as(refused, 3)) {
        bits |= APP_GUI_NCCREATE_REFUSED;
    }

    clear();
    mode = MODE_FAIL_CREATE;
    if (create("F95_CREATE") == 0 && recorded_as(failed, 6)) {
        bits |= APP_GUI_CREATE_FAILED;
    }

    clear();
    mode = MODE_DESTROY_IN_CREATE;
    if (create("F95_CREATE") == 0 && destroyed_inside && received(WM_NCDESTROY)) {
        bits |= APP_GUI_DESTROY_IN_CREATE;
    }

    mode = MODE_NORMAL;
    return bits;
}

static unsigned long check_classes(WNDCLASSA *window_class)
{
    void *lower;

    if (RegisterClassA(window_class) != 0 || create("F95_NONE") != 0) {
        return 0;
    }
    lower = create("f95_create");
    if (lower == 0) {
        return 0;
    }
    DestroyWindow(lower);
    return APP_GUI_CLASS_RULES;
}

static unsigned long check_lifetime(void)
{
    unsigned long bits = 0;
    void *window = create("F95_CREATE");
    void *again;
    char title[32];
    int first_show;
    int second_show;
    int index;

    clear();
    first_show = ShowWindow(window, SW_SHOW);
    second_show = ShowWindow(window, SW_SHOW);
    if (first_show == 0 && second_show == 0x10 && received(WM_SHOWWINDOW) &&
        size_seen == ((213UL << 16) | 312UL)) {
        bits |= APP_GUI_SHOW;
    }

    for (index = 0; index < 32; index++) {
        title[index] = 'x';
    }
    if (DefWindowProcA(window, WM_GETTEXTLENGTH, 0, 0) == TITLE_LENGTH &&
        DefWindowProcA(window, WM_GETTEXT, sizeof(title), (long) title) == TITLE_LENGTH &&
        title[0] == 'F' && title[TITLE_LENGTH - 1] == 'w' && title[TITLE_LENGTH] == '\0' &&
        DefWindowProcA(window, WM_GETTEXT, 4, (long) title) == 3 && title[3] == '\0') {
        bits |= APP_GUI_TITLE;
    }

    /* WM_SETTEXT keeps the text and answers 0, as Windows 95's did (Q10CHILD). */
    if (DefWindowProcA(window, WM_QUERYOPEN, 0, 0) == 1 &&
        DefWindowProcA(window, WM_CREATE, 0, 0) == 0 &&
        DefWindowProcA(window, 0x0400U, 1, 2) == 0 &&
        DefWindowProcA(window, WM_SETTEXT, 0, (long) "F95") == 0 &&
        DefWindowProcA(window, WM_GETTEXTLENGTH, 0, 0) == 3 &&
        DefWindowProcA(window, WM_SETTEXT, 0, (long) TITLE) == 0) {
        bits |= APP_GUI_DEFAULTS;
    }

    clear();
    if (DestroyWindow(window) && recorded >= 2 && record[recorded - 2] == WM_DESTROY &&
        record[recorded - 1] == WM_NCDESTROY) {
        bits |= APP_GUI_DESTROY;
    }

    again = create("F95_CREATE");
    if (!DestroyWindow(window) && ShowWindow(window, SW_SHOW) == 0 &&
        DefWindowProcA(window, WM_QUERYOPEN, 0, 0) == 0 && again != 0 && again != window) {
        bits |= APP_GUI_STALE;
    }

    clear();
    if (DefWindowProcA(again, WM_CLOSE, 0, 0) == 0 && received(WM_DESTROY) &&
        !DestroyWindow(again)) {
        bits |= APP_GUI_CLOSE_DESTROYS;
    }

    return bits;
}

static unsigned long check_cursors(void)
{
    void *arrow = LoadCursorA(0, IDC_ARROW);

    if (arrow != 0 && LoadCursorA(0, IDC_ARROW) == arrow && LoadCursorA(0, IDC_IBEAM) != 0 &&
        LoadCursorA(0, IDC_IBEAM) != arrow && LoadCursorA(0, (const char *) 12345) == 0) {
        return APP_GUI_CURSORS;
    }
    return 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long bits = 0;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = LoadCursorA(0, IDC_ARROW);
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_CREATE";

    if (RegisterClassA(&window_class) != 0) {
        bits |= check_creation();
        bits |= check_classes(&window_class);
        bits |= check_lifetime();
    }
    bits |= check_cursors();

    ExitProcess(APP_CHECKS_STATUS(bits));
}
