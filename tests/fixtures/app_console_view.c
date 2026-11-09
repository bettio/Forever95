/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The console view program: started on a console it shows, with CONSOLE.EXE
 * in the boot, it finds its console's window, which another process draws,
 * and which Windows 95 reported as the console program's own (Q57CON `own`).
 * The window takes a title the program sets before SetConsoleTitleA
 * returns. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall SetConsoleTitleA(const char *lpConsoleTitle);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) unsigned long __stdcall GetWindowThreadProcessId(void *hWnd,
                                                                       unsigned long *lpdwProcessId);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);

/* Two seconds for the view to show its window. */
#define VIEW_TRIES 200
#define VIEW_TRY_MS 10

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int same_text(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }

    return *a == *b;
}

static void *find_view(void)
{
    void *window = 0;
    int shown = 0;
    int tries;

    for (tries = 0; !shown && tries < VIEW_TRIES; tries++) {
        CALL(window = FindWindowA("tty", 0));
        if (window != 0) {
            CALL(shown = IsWindowVisible(window));
        }
        if (!shown) {
            CALL(Sleep(VIEW_TRY_MS));
        }
    }

    return shown ? window : 0;
}

/* The view's thread draws the window, but the process reported is ours. */
static int owner_right(void *window)
{
    unsigned long pid = 0;
    unsigned long tid;

    CALL(tid = GetWindowThreadProcessId(window, &pid));

    return pid == GetCurrentProcessId() && tid != 0 && tid != GetCurrentThreadId();
}

static int title_is(void *window, const char *wanted)
{
    char title[32];
    int length;

    CALL(length = GetWindowTextA(window, title, sizeof(title)));

    return length > 0 && same_text(title, wanted);
}

/* The window answers to its new title as soon as the console has it. */
static int retitled(void *window)
{
    int ok;
    void *found;

    CALL(ok = SetConsoleTitleA("VIEWED"));
    CALL(found = FindWindowA(0, "VIEWED"));

    return ok && found == window && title_is(window, "VIEWED");
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *window = find_view();

    if (window != 0) {
        checks |= APP_VIEW_WINDOW;
        if (owner_right(window)) {
            checks |= APP_VIEW_OWNER;
        }
        if (title_is(window, "APP")) {
            checks |= APP_VIEW_TITLE;
        }
        if (retitled(window)) {
            checks |= APP_VIEW_RETITLED;
        }
    }
    if (stack_balanced) {
        checks |= APP_VIEW_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
