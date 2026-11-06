/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The locale program: the NLS calls a C runtime makes, asked as Q53GAME
 * asked Windows 95, held to its answers. GetStringTypeA's three kinds for A,
 * a, space and e-acute, LCMapStringA's cases, sort key and refusals,
 * IsValidCodePage, IsValidLocale and GetUserDefaultLCID. It reports what it
 * found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) int __stdcall GetStringTypeA(unsigned long Locale, unsigned long dwInfoType,
                                                   const char *lpSrcStr, int cchSrc,
                                                   unsigned short *lpCharType);
__declspec(dllimport) int __stdcall LCMapStringA(unsigned long Locale, unsigned long dwMapFlags,
                                                 const char *lpSrcStr, int cchSrc,
                                                 char *lpDestStr, int cchDest);
__declspec(dllimport) int __stdcall IsValidCodePage(unsigned int CodePage);
__declspec(dllimport) int __stdcall IsValidLocale(unsigned long Locale, unsigned long dwFlags);
__declspec(dllimport) unsigned long __stdcall GetUserDefaultLCID(void);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define CT_CTYPE1 1
#define CT_CTYPE2 2
#define CT_CTYPE3 4
#define LCMAP_LOWERCASE 0x100
#define LCMAP_UPPERCASE 0x200
#define LCMAP_SORTKEY 0x400
#define LCID_INSTALLED 1
#define LCID_SUPPORTED 2
#define ERROR_INSUFFICIENT_BUFFER 122
#define ERROR_INVALID_FLAGS 1004

static unsigned long before_call;
static int stack_balanced = 1;
static unsigned short types[8];
static char out[64];

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* Q53GAME ctype's A, a, space and e-acute, kind by kind. */
static int types_right(void)
{
    static const unsigned long kinds[3] = {CT_CTYPE1, CT_CTYPE2, CT_CTYPE3};
    static const unsigned short expected[3][4] = {
        {0x0181, 0x0182, 0x0048, 0x0102},
        {0x0001, 0x0001, 0x000A, 0x0001},
        {0x8040, 0x8040, 0x0048, 0x8003},
    };
    int k;
    int right = 1;

    for (k = 0; k < 3; k++) {
        int answer;
        int i;

        CALL(answer = GetStringTypeA(0x409, kinds[k], "Aa \xE9", 4, types));
        right = right && answer;
        for (i = 0; i < 4; i++) {
            right = right && types[i] == expected[k][i];
        }
    }

    return right;
}

static int same(const char *a, const char *b, int count)
{
    int i;

    for (i = 0; i < count; i++) {
        if (a[i] != b[i]) {
            return 0;
        }
    }

    return 1;
}

/* Q53GAME lcmap: upper, lower, sort key, both cases and a short buffer. */
static int map_right(void)
{
    static const char key[11] = {0x0E, 0x02, 0x0E, 0x09, 0x0E, 0x21,
                                 0x0E, (char) 0xA9, 0x01, 0x02, 0x02};
    int need;
    int answer;
    int right;

    CALL(need = LCMapStringA(0x409, LCMAP_UPPERCASE, "Ab\xE9z", -1, 0, 0));
    CALL(answer = LCMapStringA(0x409, LCMAP_UPPERCASE, "Ab\xE9z", -1, out, sizeof(out)));
    right = need == 5 && answer == 5 && same(out, "AB\xC9Z", 5);
    CALL(answer = LCMapStringA(0x409, LCMAP_LOWERCASE, "Ab\xE9z", -1, out, sizeof(out)));
    right = right && answer == 5 && same(out, "ab\xE9z", 5);
    CALL(need = LCMapStringA(0x409, LCMAP_SORTKEY, "Ab\xE9z", -1, 0, 0));
    CALL(answer = LCMapStringA(0x409, LCMAP_SORTKEY, "Ab\xE9z", -1, out, sizeof(out)));
    right = right && need == 17 && answer == 17 && same(out, key, 11);
    SetLastError(0);
    CALL(answer = LCMapStringA(0x409, LCMAP_UPPERCASE | LCMAP_LOWERCASE, "Ab\xE9z", -1, out,
                               sizeof(out)));
    right = right && answer == 0 && GetLastError() == ERROR_INVALID_FLAGS;
    SetLastError(0);
    CALL(answer = LCMapStringA(0x409, LCMAP_UPPERCASE, "abcdef", -1, out, 3));
    right = right && answer == 0 && GetLastError() == ERROR_INSUFFICIENT_BUFFER;
    SetLastError(0);
    CALL(answer = LCMapStringA(0x409, LCMAP_UPPERCASE, "abcdef", -1, out, 6));
    right = right && answer == 0 && GetLastError() == ERROR_INSUFFICIENT_BUFFER;
    CALL(answer = LCMapStringA(0x409, LCMAP_UPPERCASE, "abcdef", -1, out, 7));

    return right && answer == 7 && same(out, "ABCDEF", 7);
}

static int valid_right(void)
{
    int pages = 1;
    int locales = 1;
    unsigned long user;

    CALL(pages = IsValidCodePage(1252) && IsValidCodePage(437) && IsValidCodePage(850) &&
                 !IsValidCodePage(932) && !IsValidCodePage(65001) && !IsValidCodePage(0));
    CALL(locales = IsValidLocale(0x409, LCID_INSTALLED) && IsValidLocale(0x407, LCID_INSTALLED) &&
                   !IsValidLocale(0x411, LCID_INSTALLED) && !IsValidLocale(0x1234, LCID_INSTALLED) &&
                   IsValidLocale(0x411, LCID_SUPPORTED) && !IsValidLocale(0x1234, LCID_SUPPORTED));
    CALL(user = GetUserDefaultLCID());

    return pages && locales && user == 0x409;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (types_right()) {
        checks |= APP_NLSMORE_TYPES;
    }
    if (map_right()) {
        checks |= APP_NLSMORE_MAP;
    }
    if (valid_right()) {
        checks |= APP_NLSMORE_VALID;
    }
    if (stack_balanced) {
        checks |= APP_NLSMORE_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
