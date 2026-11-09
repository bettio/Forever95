/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The console window program, a windowed program that makes itself a
 * console, as Q57CON does: the console's window, of class tty, is reported
 * as its own, can be moved and brought to the front from here, loses 28
 * rows with its toolbar and gets them back, and stays after FreeConsole
 * while the program runs (Q57CON `after`). It reports what it found in its
 * exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall AllocConsole(void);
__declspec(dllimport) int __stdcall FreeConsole(void);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) unsigned long __stdcall GetWindowThreadProcessId(void *hWnd,
                                                                       unsigned long *lpdwProcessId);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall GetClassNameA(void *hWnd, char *lpClassName, int nMaxCount);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                long lParam);

#define WM_SYSCOMMAND 0x0112U
/* The console window's Toolbar item (WINOA386's string 0xE00E). */
#define COMMAND_TOOLBAR 0xE00EU
#define BAND_HEIGHT 28

#define SWP_NOSIZE 0x0001
#define SWP_NOZORDER 0x0004

/* Two seconds for the view to show its window. */
#define VIEW_TRIES 200
#define VIEW_TRY_MS 10

/* Where Q57CON put its console's window, which kept Windows 95's size (Q57CON `window`). */
#define PLACED_LEFT 40
#define PLACED_TOP 40
#define PLACED_WIDTH 492
#define PLACED_HEIGHT 359

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* The console's title is the program's name, so the window is found by it. */
static void *find_view(void)
{
    void *window = 0;
    int shown = 0;
    int tries;

    for (tries = 0; !shown && tries < VIEW_TRIES; tries++) {
        CALL(window = FindWindowA(0, "APP"));
        if (window != 0) {
            CALL(shown = IsWindowVisible(window));
        }
        if (!shown) {
            CALL(Sleep(VIEW_TRY_MS));
        }
    }

    return shown ? window : 0;
}

static int owner_right(void *window)
{
    unsigned long pid = 0;

    CALL(GetWindowThreadProcessId(window, &pid));

    return pid == GetCurrentProcessId();
}

static int class_right(void *window)
{
    char name[8];
    int length;

    CALL(length = GetClassNameA(window, name, sizeof(name)));

    return length == 3 && name[0] == 't' && name[1] == 't' && name[2] == 'y' && name[3] == '\0';
}

static int placed(void *window)
{
    RECT rect = {0, 0, 0, 0};
    int ok;

    CALL(ok = SetWindowPos(window, 0, PLACED_LEFT, PLACED_TOP, 0, 0, SWP_NOZORDER | SWP_NOSIZE));
    if (!ok) {
        return 0;
    }
    CALL(ok = GetWindowRect(window, &rect));

    return ok && rect.left == PLACED_LEFT && rect.top == PLACED_TOP &&
           rect.right == PLACED_LEFT + PLACED_WIDTH && rect.bottom == PLACED_TOP + PLACED_HEIGHT;
}

static int in_front(void *window)
{
    int ok;
    void *front;

    CALL(ok = SetForegroundWindow(window));
    CALL(front = GetForegroundWindow());

    return ok && front == window;
}

/* The window, which another process sizes, comes to @p height within two seconds. */
static int comes_to_height(void *window, long height)
{
    RECT rect = {0, 0, 0, 0};
    int tries;
    int ok = 0;

    for (tries = 0; tries < VIEW_TRIES; tries++) {
        CALL(ok = GetWindowRect(window, &rect));
        if (ok && rect.bottom - rect.top == height) {
            return 1;
        }
        CALL(Sleep(VIEW_TRY_MS));
    }

    return 0;
}

/* Toolbar, chosen from the window's menu, hides the band, and chosen again shows it. */
static int toolbar_toggles(void *window)
{
    int ok;
    int hidden;

    CALL(ok = PostMessageA(window, WM_SYSCOMMAND, COMMAND_TOOLBAR, 0));
    hidden = ok && comes_to_height(window, PLACED_HEIGHT - BAND_HEIGHT);
    CALL(ok = PostMessageA(window, WM_SYSCOMMAND, COMMAND_TOOLBAR, 0));

    return hidden && ok && comes_to_height(window, PLACED_HEIGHT);
}

/* The console goes with FreeConsole; its window stays while the program runs. */
static int lingers(void *window)
{
    int ok;
    int there;

    CALL(ok = FreeConsole());
    CALL(Sleep(VIEW_TRY_MS));
    CALL(there = IsWindow(window));

    return ok && there;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    int ok;
    void *window;

    CALL(ok = AllocConsole());
    if (ok) {
        checks |= APP_WINDOW_ALLOC;
    }
    window = find_view();
    if (window != 0) {
        checks |= APP_WINDOW_FOUND;
        if (owner_right(window)) {
            checks |= APP_WINDOW_OWNER;
        }
        if (class_right(window)) {
            checks |= APP_WINDOW_CLASS;
        }
        if (placed(window)) {
            checks |= APP_WINDOW_PLACED;
        }
        if (in_front(window)) {
            checks |= APP_WINDOW_FOREGROUND;
        }
        if (toolbar_toggles(window)) {
            checks |= APP_WINDOW_TOOLBAR;
        }
        if (lingers(window)) {
            checks |= APP_WINDOW_LINGERS;
        }
    }
    if (stack_balanced) {
        checks |= APP_WINDOW_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
