/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * How high a list box ends up. One whose rows are all alike is cut to whole
 * rows; one whose rows have heights of their own (LBS_OWNERDRAWVARIABLE)
 * keeps the height it is given, when it is made and when it is sized. A
 * procedure put in front of such a box, which at every WM_SIZE gives it the
 * height it wants, is done after once: there are lists that size
 * themselves so. It reports through its exit status (ADR-029).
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
    long left;
    long top;
    long right;
    long bottom;
} RECT;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall CallWindowProcA(void *lpPrevWndFunc, void *hWnd,
                                                    unsigned int Msg, unsigned int wParam,
                                                    long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) long __stdcall SetWindowLongA(void *hWnd, int nIndex, long dwNewLong);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_BORDER 0x00800000UL
#define LBS_OWNERDRAWVARIABLE 0x0020UL
#define LBS_NOINTEGRALHEIGHT 0x0100UL
#define LB_GETITEMHEIGHT 0x01A1
#define WM_SIZE 0x0005
#define GWL_WNDPROC (-4)
#define SWP_NOMOVE 0x0002
#define SWP_NOZORDER 0x0004

#define BORDERS 2
#define MADE 101
#define SIZED 77
#define WANTED 93
/* More rounds than one that ends takes, and few enough for the calls to nest. */
#define ROUNDS_MOST 3

static void *box_proc;
static int rounds;

static long __stdcall parent_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void size_to(void *window, int height)
{
    (void) SetWindowPos(window, 0, 0, 0, 120, height, SWP_NOMOVE | SWP_NOZORDER);
}

static long height_of(void *window)
{
    RECT rect = {0, 0, 0, 0};

    (void) GetWindowRect(window, &rect);

    return rect.bottom - rect.top;
}

/* In front of a box: at each WM_SIZE it gives the box the height it wants. */
static long __stdcall wanting_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                   long lparam)
{
    long answer = CallWindowProcA(box_proc, hwnd, message, wparam, lparam);

    if (message == WM_SIZE && height_of(hwnd) != WANTED && rounds < ROUNDS_MOST) {
        rounds++;
        size_to(hwnd, WANTED);
    }

    return answer;
}

static void *list(void *parent, unsigned long style, int x)
{
    return CreateWindowExA(0, "LISTBOX", "", WS_CHILD | WS_VISIBLE | WS_BORDER | style, x, 10, 120,
                           MADE, parent, 0, GetModuleHandleA(0), 0);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class = {0};
    unsigned long checks = 0;
    void *window;
    void *plain;
    void *exact;
    void *variable;
    long rows;
    long made;

    window_class.lpfnWndProc = (void *) parent_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "F95_LIST_HEIGHTS";
    (void) RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_LIST_HEIGHTS", "heights", WS_OVERLAPPEDWINDOW, 20, 20, 460,
                             200, 0, 0, GetModuleHandleA(0), 0);
    if (window == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    plain = list(window, 0, 10);
    exact = list(window, LBS_NOINTEGRALHEIGHT, 150);
    variable = list(window, LBS_OWNERDRAWVARIABLE, 290);

    rows = SendMessageA(plain, LB_GETITEMHEIGHT, 0, 0);
    if (rows > 1 && height_of(plain) < MADE && (height_of(plain) - BORDERS) % rows == 0 &&
        height_of(exact) == MADE) {
        checks |= APP_GUI_LIST_HEIGHTS_PLAIN;
    }

    made = height_of(variable);
    size_to(variable, SIZED);
    if (made == MADE && height_of(variable) == SIZED) {
        checks |= APP_GUI_LIST_HEIGHTS_VARIABLE;
    }

    box_proc = (void *) SetWindowLongA(variable, GWL_WNDPROC, (long) wanting_proc);
    size_to(variable, MADE);
    if (rounds == 1 && height_of(variable) == WANTED) {
        checks |= APP_GUI_LIST_HEIGHTS_WANTED;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
