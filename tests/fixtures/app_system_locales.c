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

__declspec(dllimport) long __stdcall RegCreateKeyA(void *hKey, const char *lpSubKey,
                                                  void **phkResult);
__declspec(dllimport) long __stdcall RegSetValueExA(void *hKey, const char *lpValueName,
                                                   unsigned long Reserved, unsigned long dwType,
                                                   const void *lpData, unsigned long cbData);
__declspec(dllimport) long __stdcall RegDeleteKeyA(void *hKey, const char *lpSubKey);
__declspec(dllimport) long __stdcall RegCloseKey(void *hKey);

#define HKEY_LOCAL_MACHINE ((void *) 0x80000002UL)
#define REG_SZ 1UL
#define LCID_INSTALLED 1UL
#define LCID_SUPPORTED 2UL
#define ERROR_INVALID_PARAMETER 87UL
#define ERROR_INVALID_FLAGS 1004UL
#define ERROR_BADDB 1009UL
#define KEPT 0x20005A5AUL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int seen;
static int us_english_seen;
static int french_seen;
static int stop_after;
static int stop_answer;

static int __stdcall each_locale(char *name)
{
    seen++;
    if (app_bytes_equal(name, "00000409", 9)) {
        us_english_seen++;
    }
    if (app_bytes_equal(name, "0000040c", 9)) {
        french_seen++;
    }

    return seen < stop_after ? 1 : stop_answer;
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

#define FIRST_LIST "System\\CurrentControlSet\\control\\Nls\\Locale"
#define SECOND_LIST "System\\CurrentControlSet\\control\\Nls\\AddLocales"

static int put_in(const char *list, const char *locale)
{
    void *key;
    int done;

    if (RegCreateKeyA(HKEY_LOCAL_MACHINE, list, &key) != 0) {
        return 0;
    }
    done = RegSetValueExA(key, locale, 0, REG_SZ, "1", 2) == 0;
    RegCloseKey(key);

    return done;
}

/* How many locales the callback is handed when it answers so from its given call on. */
static int handed(int calls, int then)
{
    int answer;

    seen = 0;
    us_english_seen = 0;
    french_seen = 0;
    stop_after = calls;
    stop_answer = then;
    CALL(answer = EnumSystemLocalesA(each_locale, LCID_SUPPORTED));

    return answer == 1 && us_english_seen == 1 && french_seen == 1 ? seen : 0;
}

/*
 * With two locales in the first list and one in the second, any answer but 1
 * ends the list it is given in, and the other list is walked all the same
 * (PROVISIONAL). Without the second list the call fails before it hands out
 * anything. Last, as the other checks hold the defaults' one locale.
 */
static int stopped_in_a_list(void)
{
    int answer;
    int right;

    if (!put_in(FIRST_LIST, "00000407") || !put_in(SECOND_LIST, "0000040c")) {
        return 0;
    }
    right = handed(1000, 0) == 3 && handed(1, 0) == 2 && handed(1, 2) == 2;

    if (RegDeleteKeyA(HKEY_LOCAL_MACHINE, SECOND_LIST) != 0) {
        return 0;
    }
    seen = 0;
    CALL(answer = EnumSystemLocalesA(each_locale, LCID_SUPPORTED));

    return right && answer == 0 && GetLastError() == ERROR_BADDB && seen == 0;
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
    if (stopped_in_a_list()) {
        checks |= APP_SYSLOCALES_STOPPED_IN_KEY;
    }
    if (stack_balanced) {
        checks |= APP_SYSLOCALES_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
