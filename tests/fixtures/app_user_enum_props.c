/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * EnumPropsA and EnumPropsExA: a window's properties, each told by its name and
 * its value until the program answers FALSE. It reports through its exit
 * status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetDesktopWindow(void);
__declspec(dllimport) int __stdcall SetPropA(void *hWnd, const char *lpString, unsigned int hData);
__declspec(dllimport) unsigned int __stdcall GetPropA(void *hWnd, const char *lpString);
__declspec(dllimport) unsigned int __stdcall RemovePropA(void *hWnd, const char *lpString);
__declspec(dllimport) int __stdcall EnumPropsA(void *hWnd, void *lpEnumFunc);
__declspec(dllimport) int __stdcall EnumPropsExA(void *hWnd, void *lpEnumFunc, long lParam);

#define WS_POPUP 0x80000000UL
#define MARK 0x1234567L

static void *window;
static int told_first;
static int told_second;
static int told_other;
static int told;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    before_call = app_stack_pointer();                                                             \
    expression;                                                                                    \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int same(const char *a, const char *b)
{
    while (*a != 0 && *a == *b) {
        a++;
        b++;
    }

    return *a == *b;
}

static void take(void *hwnd, const char *name, unsigned int value)
{
    told++;
    if (hwnd == window && same(name, "F95First") && value == 1234) {
        told_first++;
    } else if (hwnd == window && same(name, "F95Second") && value == 0) {
        told_second++;
    } else {
        told_other++;
    }
}

static void forget(void)
{
    told = 0;
    told_first = 0;
    told_second = 0;
    told_other = 0;
}

static int __stdcall going_on(void *hwnd, const char *name, unsigned int value)
{
    take(hwnd, name, value);

    return 40 + told;
}

static int __stdcall stopping(void *hwnd, const char *name, unsigned int value, long lparam)
{
    take(hwnd, name, value);
    told_other += lparam != MARK;

    return 0;
}

static int __stdcall taking_off(void *hwnd, const char *name, unsigned int value, long lparam)
{
    take(hwnd, name, value);
    told_other += lparam != MARK || RemovePropA(hwnd, name) != value;

    return 1;
}

void mainCRTStartup(void)
{
    void *made;
    void *other = CreateWindowExA(0, "STATIC", "", WS_POPUP, 0, 0, 10, 10, 0, 0,
                                  GetModuleHandleA(0), 0);
    unsigned long checks = 0;
    unsigned long before_call;
    int answer;

    window = CreateWindowExA(0, "STATIC", "", WS_POPUP, 0, 0, 10, 10, 0, 0, GetModuleHandleA(0), 0);
    made = window;
    (void) SetPropA(other, "F95Other", 9);
    CALL(answer = EnumPropsA(window, (void *) going_on));
    if (window != 0 && other != 0 && answer == -1 && told == 0) {
        checks |= APP_USER_ENUM_PROPS_NONE;
    }

    (void) SetPropA(window, "F95First", 1234);
    (void) SetPropA(window, "F95Second", 0);
    CALL(answer = EnumPropsA(window, (void *) going_on));
    if (answer == 42 && told_first == 1 && told_second == 1 && told_other == 0) {
        checks |= APP_USER_ENUM_PROPS_EACH;
    }

    forget();
    CALL(answer = EnumPropsExA(window, (void *) stopping, MARK));
    if (answer == 0 && told == 1 && told_other == 0) {
        checks |= APP_USER_ENUM_PROPS_STOP;
    }

    forget();
    CALL(answer = EnumPropsExA(window, (void *) taking_off, MARK));
    if (answer == 1 && told_first == 1 && told_second == 1 && told_other == 0 &&
        GetPropA(window, "F95First") == 0 && EnumPropsA(window, (void *) going_on) == -1 &&
        GetPropA(other, "F95Other") == 9) {
        checks |= APP_USER_ENUM_PROPS_REMOVED;
    }

    forget();
    window = GetDesktopWindow();
    (void) SetPropA(window, "F95First", 1234);
    CALL(answer = EnumPropsA(window, (void *) going_on));
    if (answer != -1 && told_first == 1 && GetPropA(window, "F95First") == 1234 &&
        RemovePropA(window, "F95First") == 1234 && GetPropA(window, "F95First") == 0) {
        checks |= APP_USER_ENUM_PROPS_DESKTOP;
    }
    checks |= stack_balanced ? APP_USER_ENUM_PROPS_STACK_BALANCE : 0;
    (void) RemovePropA(other, "F95Other");
    (void) DestroyWindow(other);
    (void) DestroyWindow(made);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
