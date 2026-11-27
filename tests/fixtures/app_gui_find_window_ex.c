/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * FindWindowExA, as a program looks for another's windows and their children:
 * top-level windows from the top, NULL or the desktop window as the parent,
 * each found after the last; a parent's children by class name or atom and
 * by title, a NULL class matching any, the search going on after the child
 * given; nothing for a class no window has, for a child at the top level, for
 * a parent with no children and for a handle that is no window. It reports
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
__declspec(dllimport) void *__stdcall GetDesktopWindow(void);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hwndParent, void *hwndChildAfter,
                                                   const char *lpszClass,
                                                   const char *lpszWindow);

#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL

static long __stdcall window_proc(void *hwnd, unsigned int msg, unsigned int wparam, long lparam)
{
    return DefWindowProcA(hwnd, msg, wparam, lparam);
}

static unsigned short registered(const char *name)
{
    WNDCLASSA wc = {0};

    wc.lpfnWndProc = window_proc;
    wc.hInstance = GetModuleHandleA(0);
    wc.lpszClassName = name;

    return RegisterClassA(&wc);
}

static void *made(const char *class_name, const char *title, void *parent)
{
    return CreateWindowExA(0, class_name, title, parent != 0 ? WS_CHILD : WS_POPUP, 0, 0, 10, 10,
                           parent, 0, GetModuleHandleA(0), 0);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned short child_atom;
    void *alpha;
    void *beta;
    void *one;
    void *two;
    void *again;

    registered("F95_FINDEX");
    child_atom = registered("F95_FINDEX_CHILD");
    alpha = made("F95_FINDEX", "Alpha", 0);
    beta = made("F95_FINDEX", "Beta", 0);
    one = made("F95_FINDEX_CHILD", "One", alpha);
    two = made("F95_FINDEX_CHILD", "Two", alpha);
    again = made("F95_FINDEX_CHILD", "One", alpha);

    /* The top level: each of the class found once, from the top; by title too. */
    void *first = FindWindowExA(0, 0, "F95_FINDEX", 0);
    void *second = first != 0 ? FindWindowExA(0, first, "F95_FINDEX", 0) : 0;

    if (alpha != 0 && beta != 0 && first == beta && second == alpha &&
        FindWindowExA(0, second, "F95_FINDEX", 0) == 0 &&
        FindWindowExA(0, 0, "F95_FINDEX", "Alpha") == alpha &&
        FindWindowExA(GetDesktopWindow(), 0, "f95_findex", "beta") == beta) {
        checks |= APP_FIND_WINDOW_EX_TOP;
    }

    /* Children by title, by the class's atom, and the second of a title after the first. */
    void *first_one = FindWindowExA(alpha, 0, "F95_FINDEX_CHILD", "One");
    void *second_one = first_one != 0 ? FindWindowExA(alpha, first_one, "F95_FINDEX_CHILD", "One")
                                      : 0;

    if (one != 0 && two != 0 && again != 0 &&
        FindWindowExA(alpha, 0, "F95_FINDEX_CHILD", "Two") == two &&
        FindWindowExA(alpha, 0, (const char *) (unsigned long) child_atom, "Two") == two &&
        (first_one == one || first_one == again) &&
        (second_one == one || second_one == again) && second_one != first_one &&
        FindWindowExA(alpha, second_one, "F95_FINDEX_CHILD", "One") == 0 &&
        FindWindowExA(alpha, 0, 0, 0) != 0) {
        checks |= APP_FIND_WINDOW_EX_CHILDREN;
    }

    /* Nothing where there is none. */
    if (FindWindowExA(alpha, 0, "F95_NO_SUCH", 0) == 0 &&
        FindWindowExA(0, 0, "F95_FINDEX_CHILD", 0) == 0 &&
        FindWindowExA(beta, 0, 0, 0) == 0 &&
        FindWindowExA((void *) 0x7FFF1234UL, 0, 0, 0) == 0) {
        checks |= APP_FIND_WINDOW_EX_NONE;
    }

    DestroyWindow(beta);
    DestroyWindow(alpha);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
