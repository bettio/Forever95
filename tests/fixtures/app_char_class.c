/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * IsCharLowerA and IsCharAlphaNumericA over the whole of code page 1252
 * (PROVISIONAL): accented letters have their case, a letter of neither case is
 * no letter here, and only the low byte of what is passed counts. It reports
 * what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) int __stdcall IsCharLowerA(unsigned int ch);
__declspec(dllimport) int __stdcall IsCharAlphaNumericA(unsigned int ch);
__declspec(dllimport) int __stdcall GetStringTypeA(unsigned long Locale, unsigned long dwInfoType,
                                                   const char *lpSrcStr, int cchSrc,
                                                   unsigned short *lpCharType);

#define CT_CTYPE1 1UL
#define C1_UPPER 0x0001U
#define C1_LOWER 0x0002U
#define C1_DIGIT 0x0004U

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* e acute, sharp s and y diaeresis; E acute; the division sign; the masculine ordinal. */
static unsigned long check_lower(void)
{
    static const unsigned char lower[] = {'a', 'z', 0xE9, 0xDF, 0xFF};
    static const unsigned char not_lower[] = {'A', 'Z', '0', ' ', '_', '`', '{', 0xC9, 0xF7, 0x00};
    int right = 1;
    int answer;
    unsigned int index;

    for (index = 0; index < sizeof(lower); index++) {
        CALL(answer = IsCharLowerA(lower[index]));
        right = right && answer == 1;
    }
    for (index = 0; index < sizeof(not_lower); index++) {
        CALL(answer = IsCharLowerA(not_lower[index]));
        right = right && answer == 0;
    }

    return right ? APP_CHAR_CLASS_LOWER : 0;
}

static unsigned long check_alphanumeric(void)
{
    static const unsigned char alphanumeric[] = {'a', 'Z', '0', '9', 0xE9, 0xC9, 0xDF};
    static const unsigned char others[] = {' ', '_', '/', ':', '@', '[', 0xD7, 0xF7, 0xA0, 0x00};
    int right = 1;
    int answer;
    unsigned int index;

    for (index = 0; index < sizeof(alphanumeric); index++) {
        CALL(answer = IsCharAlphaNumericA(alphanumeric[index]));
        right = right && answer == 1;
    }
    for (index = 0; index < sizeof(others); index++) {
        CALL(answer = IsCharAlphaNumericA(others[index]));
        right = right && answer == 0;
    }

    return right ? APP_CHAR_CLASS_ALPHANUMERIC : 0;
}

/* Every character is as GetStringTypeA has it, the superscripts 1, 2 and 3 digits with the rest. */
static unsigned long check_all(void)
{
    int right = 1;
    unsigned int character;

    for (character = 0; character < 256; character++) {
        char text = (char) character;
        unsigned short type = 0;

        if (!GetStringTypeA(0, CT_CTYPE1, &text, 1, &type) ||
            IsCharLowerA(character) != ((type & C1_LOWER) != 0) ||
            IsCharAlphaNumericA(character) != ((type & (C1_UPPER | C1_LOWER | C1_DIGIT)) != 0)) {
            right = 0;
        }
    }

    return right && IsCharAlphaNumericA(0xB2) ? APP_CHAR_CLASS_ALL : 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = check_lower();
    int low;
    int high;

    checks |= check_alphanumeric();
    checks |= check_all();

    CALL(low = IsCharLowerA(0xFFFFFF00U | 'a'));
    CALL(high = IsCharAlphaNumericA(0x4100U));
    if (low == 1 && high == 0) {
        checks |= APP_CHAR_CLASS_LOW_BYTE;
    }
    if (stack_balanced) {
        checks |= APP_CHAR_CLASS_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
