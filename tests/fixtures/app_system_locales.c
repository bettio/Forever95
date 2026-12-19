/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The locale program: EnumSystemLocalesA hands its callback each locale of the
 * registry's lists as eight hex digits, the installed ones or all supported,
 * and refuses: a missing callback with 87, flags other than exactly one of the
 * two with 1004. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) int __stdcall EnumSystemLocalesA(int(__stdcall *lpLocaleEnumProc)(char *),
                                                       unsigned long dwFlags);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define LCID_INSTALLED 1UL
#define LCID_SUPPORTED 2UL
#define ERROR_INVALID_PARAMETER 87UL
#define ERROR_INVALID_FLAGS 1004UL
#define KEPT 0x20005A5AUL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int seen;
static int us_english_seen;
static int stop_after;

static int __stdcall each_locale(char *name)
{
    seen++;
    if (app_bytes_equal(name, "00000409", 9)) {
        us_english_seen++;
    }

    return seen < stop_after ? 1 : 0;
}

/* The registry's lists hold U.S. English alone (PROVISIONAL, as the kernel's defaults are). */
static int listed(unsigned long flags)
{
    int answer;

    seen = 0;
    us_english_seen = 0;
    stop_after = 1000;
    SetLastError(KEPT);
    CALL(answer = EnumSystemLocalesA(each_locale, flags));

    return answer == 1 && seen == 1 && us_english_seen == 1 && GetLastError() == KEPT;
}

/* A callback that answers 0 ends the walk; the call still answers TRUE. */
static int stopped(void)
{
    int answer;

    seen = 0;
    us_english_seen = 0;
    stop_after = 1;
    CALL(answer = EnumSystemLocalesA(each_locale, LCID_SUPPORTED));

    return answer == 1 && seen == 1;
}

static int refused(int (*call)(void), unsigned long error)
{
    int answer;

    SetLastError(KEPT);
    answer = call();

    return answer == 0 && GetLastError() == error;
}

static int no_callback(void)
{
    int answer;

    CALL(answer = EnumSystemLocalesA(0, LCID_INSTALLED));
    return answer;
}

static int no_flags(void)
{
    int answer;

    CALL(answer = EnumSystemLocalesA(each_locale, 0));
    return answer;
}

static int both_flags(void)
{
    int answer;

    CALL(answer = EnumSystemLocalesA(each_locale, LCID_INSTALLED | LCID_SUPPORTED));
    return answer;
}

static int other_flag(void)
{
    int answer;

    CALL(answer = EnumSystemLocalesA(each_locale, 4));
    return answer;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (listed(LCID_INSTALLED)) {
        checks |= APP_SYSLOCALES_INSTALLED;
    }
    if (listed(LCID_SUPPORTED)) {
        checks |= APP_SYSLOCALES_SUPPORTED;
    }
    if (stopped()) {
        checks |= APP_SYSLOCALES_STOPPED;
    }
    if (refused(no_callback, ERROR_INVALID_PARAMETER) && refused(no_flags, ERROR_INVALID_FLAGS) &&
        refused(both_flags, ERROR_INVALID_FLAGS) && refused(other_flag, ERROR_INVALID_FLAGS)) {
        checks |= APP_SYSLOCALES_REFUSED;
    }
    if (stack_balanced) {
        checks |= APP_SYSLOCALES_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
