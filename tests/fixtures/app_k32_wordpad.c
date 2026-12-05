/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The KERNEL32 calls WordPad, RICHED32 and Windows 95's OLEDLG ask that no
 * program asked before: GetVersionExA, the date and time formats WordPad's
 * Date and Time box lists, in Windows 95's order, and GetNumberFormatA. It
 * reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef int(__stdcall *FormatProc)(char *format);

__declspec(dllimport) int __stdcall GetVersionExA(void *lpVersionInformation);
__declspec(dllimport) int __stdcall EnumDateFormatsA(FormatProc lpDateFmtEnumProc,
                                                     unsigned long Locale, unsigned long dwFlags);
__declspec(dllimport) int __stdcall EnumTimeFormatsA(FormatProc lpTimeFmtEnumProc,
                                                     unsigned long Locale, unsigned long dwFlags);
__declspec(dllimport) int __stdcall GetNumberFormatA(unsigned long Locale, unsigned long dwFlags,
                                                     const char *lpValue, const void *lpFormat,
                                                     char *lpNumberStr, int cchNumber);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define DATE_SHORTDATE 1
#define DATE_LONGDATE 2
#define LOCALE_USE_CP_ACP 0x40000000UL
#define ERROR_INVALID_PARAMETER 87
#define ERROR_INSUFFICIENT_BUFFER 122
#define ERROR_INVALID_FLAGS 1004
#define UNTOUCHED_ERROR 4321
#define FORMATS_MOST 8

typedef struct
{
    unsigned long dwOSVersionInfoSize;
    unsigned long dwMajorVersion;
    unsigned long dwMinorVersion;
    unsigned long dwBuildNumber;
    unsigned long dwPlatformId;
    char szCSDVersion[128];
} OSVERSIONINFOA;

typedef struct
{
    unsigned int NumDigits;
    unsigned int LeadingZero;
    unsigned int Grouping;
    char *lpDecimalSep;
    char *lpThousandSep;
    unsigned int NegativeOrder;
} NUMBERFMTA;

static unsigned long before_call;
static int stack_balanced = 1;
static OSVERSIONINFOA version;
static char seen[FORMATS_MOST][32];
static int seen_count;
static int answer_with = 1;
static char out[64];

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int __stdcall on_format(char *format)
{
    if (seen_count < FORMATS_MOST && app_strlen(format) < sizeof(seen[0])) {
        unsigned long length = app_strlen(format);
        unsigned long at;

        for (at = 0; at <= length; at++) {
            seen[seen_count][at] = format[at];
        }
    }
    seen_count++;

    return answer_with;
}

/* Windows 95's own: 4.0, 4.00.1111, its platform, and the registry's " C" with the bytes after it left. */
static int version_right(void)
{
    int answer;
    int right;

    app_fill(&version, 0xAA, sizeof(version));
    version.dwOSVersionInfoSize = sizeof(version);
    CALL(answer = GetVersionExA(&version));
    right = answer && version.dwMajorVersion == 4 && version.dwMinorVersion == 0 &&
            version.dwBuildNumber == 0x04000457UL && version.dwPlatformId == 1 &&
            app_bytes_equal(version.szCSDVersion, " C", 3) &&
            app_all_bytes_are(version.szCSDVersion + 3, 0xAA, sizeof(version.szCSDVersion) - 3);

    app_fill(&version, 0xAA, sizeof(version));
    version.dwOSVersionInfoSize = sizeof(version) - 1;
    SetLastError(UNTOUCHED_ERROR);
    CALL(answer = GetVersionExA(&version));

    return right && !answer && GetLastError() == UNTOUCHED_ERROR &&
           app_all_bytes_are(&version.dwMajorVersion, 0xAA, sizeof(version) - 4);
}

static int seen_are(const char *const *expected, int count)
{
    int index;

    if (seen_count != count) {
        return 0;
    }
    for (index = 0; index < count; index++) {
        if (!app_text_equal(seen[index], expected[index])) {
            return 0;
        }
    }

    return 1;
}

static int refused(int answer, unsigned long error)
{
    return !answer && GetLastError() == error;
}

/* The user's format, then the list's others; the walk stops at any answer but 1. */
static int dates_right(void)
{
    static const char *const short_dates[6] = {"M/d/yy",     "M/d/yyyy", "MM/dd/yy",
                                               "MM/dd/yyyy", "yy/MM/dd", "dd-MMM-yy"};
    static const char *const long_dates[4] = {"dddd, MMMM dd, yyyy", "MMMM dd, yyyy",
                                              "dddd, dd MMMM, yyyy", "dd MMMM, yyyy"};
    int answer;
    int right;

    seen_count = 0;
    CALL(answer = EnumDateFormatsA(on_format, 0x409, DATE_SHORTDATE));
    right = answer && seen_are(short_dates, 6);
    seen_count = 0;
    CALL(answer = EnumDateFormatsA(on_format, 0x400, DATE_LONGDATE | LOCALE_USE_CP_ACP));
    right = right && answer && seen_are(long_dates, 4);
    seen_count = 0;
    answer_with = 2;
    CALL(answer = EnumDateFormatsA(on_format, 0, DATE_SHORTDATE));
    answer_with = 1;
    right = right && answer && seen_are(short_dates, 1);

    seen_count = 0;
    CALL(answer = EnumDateFormatsA(on_format, 0x409, DATE_SHORTDATE | DATE_LONGDATE));
    right = right && refused(answer, ERROR_INVALID_FLAGS);
    CALL(answer = EnumDateFormatsA(0, 0x409, DATE_SHORTDATE));
    right = right && refused(answer, ERROR_INVALID_PARAMETER);
    CALL(answer = EnumDateFormatsA(0, 0x409, 0));
    right = right && refused(answer, ERROR_INVALID_PARAMETER);
    CALL(answer = EnumDateFormatsA(on_format, 0x1234, DATE_SHORTDATE));

    return right && refused(answer, ERROR_INVALID_PARAMETER) && seen_count == 0;
}

static int times_right(void)
{
    static const char *const times[4] = {"h:mm:ss tt", "hh:mm:ss tt", "H:mm:ss", "HH:mm:ss"};
    int answer;
    int right;

    seen_count = 0;
    CALL(answer = EnumTimeFormatsA(on_format, 0x409, 0));
    right = answer && seen_are(times, 4);
    seen_count = 0;
    CALL(answer = EnumTimeFormatsA(on_format, 0x800, LOCALE_USE_CP_ACP));
    right = right && answer && seen_are(times, 4);
    seen_count = 0;
    CALL(answer = EnumTimeFormatsA(on_format, 0x409, 1));

    return right && refused(answer, ERROR_INVALID_FLAGS) && seen_count == 0;
}

static int numbers_right(void)
{
    NUMBERFMTA format;
    int answer;
    int right;

    CALL(answer = GetNumberFormatA(0x409, 0, "1234.5", 0, out, sizeof(out)));
    right = answer == 9 && app_text_equal(out, "1,234.50");
    CALL(answer = GetNumberFormatA(0x409, 0, "-1234.567", 0, 0, 0));
    right = right && answer == 10;

    format.NumDigits = 0;
    format.LeadingZero = 0;
    format.Grouping = 0;
    format.lpDecimalSep = ".";
    format.lpThousandSep = ",";
    format.NegativeOrder = 0;
    CALL(answer = GetNumberFormatA(0x409, 0, "-12.5", &format, out, sizeof(out)));
    right = right && answer == 5 && app_text_equal(out, "(13)");
    CALL(answer = GetNumberFormatA(0x409, 0x80000000UL, "1", &format, out, sizeof(out)));
    right = right && refused(answer, ERROR_INVALID_FLAGS);
    CALL(answer = GetNumberFormatA(0x409, 0, "12a", 0, out, sizeof(out)));
    right = right && refused(answer, ERROR_INVALID_PARAMETER);
    CALL(answer = GetNumberFormatA(0x409, 0, "1234.5", 0, out, 8));

    return right && refused(answer, ERROR_INSUFFICIENT_BUFFER);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (version_right()) {
        checks |= APP_K32_WORDPAD_VERSION;
    }
    if (dates_right()) {
        checks |= APP_K32_WORDPAD_DATES;
    }
    if (times_right()) {
        checks |= APP_K32_WORDPAD_TIMES;
    }
    if (numbers_right()) {
        checks |= APP_K32_WORDPAD_NUMBERS;
    }
    if (stack_balanced) {
        checks |= APP_K32_WORDPAD_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
