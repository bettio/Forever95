/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The locale program: GetLocaleInfoA, GetDateFormatA and GetTimeFormatA as
 * Notepad's Time/Date and Q25NLS call them, with buffers too small, sizes of
 * 0, refused flags and times, and pointers that are not the program's. The
 * harness starts the clock at 2026-10-31 13:05:09, which "now" reads. It
 * reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned short wYear;
    unsigned short wMonth;
    unsigned short wDayOfWeek;
    unsigned short wDay;
    unsigned short wHour;
    unsigned short wMinute;
    unsigned short wSecond;
    unsigned short wMilliseconds;
} SYSTEMTIME;

__declspec(dllimport) int __stdcall GetLocaleInfoA(unsigned long Locale, unsigned long LCType,
                                                   char *lpLCData, int cchData);
__declspec(dllimport) int __stdcall GetDateFormatA(unsigned long Locale, unsigned long dwFlags,
                                                   const SYSTEMTIME *lpDate, const char *lpFormat,
                                                   char *lpDateStr, int cchDate);
__declspec(dllimport) int __stdcall GetTimeFormatA(unsigned long Locale, unsigned long dwFlags,
                                                   const SYSTEMTIME *lpTime, const char *lpFormat,
                                                   char *lpTimeStr, int cchTime);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define LOCALE_USER_DEFAULT 0x0400UL
#define LOCALE_SCOUNTRY 0x0006UL
#define LOCALE_IMEASURE 0x000DUL
#define LOCALE_SSHORTDATE 0x001FUL
#define DATE_SHORTDATE 0x0001UL
#define DATE_LONGDATE 0x0002UL
#define TIME_NOSECONDS 0x0002UL

#define ERROR_INVALID_PARAMETER 87UL
#define ERROR_INSUFFICIENT_BUFFER 122UL
#define ERROR_NOACCESS 998UL
#define ERROR_INVALID_FLAGS 1004UL

/* A code no entry point sets, so an error that was set shows. */
#define UNTOUCHED_ERROR 0x20005A5AUL

/* Nothing is mapped in the first 4 MiB of a program's view. */
#define BAD_POINTER ((void *) 0x00001000)

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static char buffer[96];

/* 1995-08-24 13:05:09, the moment Q25NLS formats. */
static SYSTEMTIME moment = {1995, 8, 4, 24, 13, 5, 9, 7};

/* An answer of @p answer with the error left alone, and @p text in the buffer. */
static int answered(int answer, const char *text)
{
    unsigned long length = 0;

    while (text[length] != '\0') {
        length++;
    }
    return answer == (int) length + 1 && app_text_equal(buffer, text) &&
           GetLastError() == UNTOUCHED_ERROR;
}

/* A refusal: 0 and that error, with the buffer as it was. */
static int refused(int answer, unsigned long error)
{
    int untouched = buffer[0] == 'X';
    unsigned long got = GetLastError();

    SetLastError(UNTOUCHED_ERROR);
    return answer == 0 && got == error && untouched;
}

static int check_info(void)
{
    int answer[2];

    app_fill(buffer, 'X', sizeof(buffer));
    CALL(answer[0] = GetLocaleInfoA(LOCALE_USER_DEFAULT, LOCALE_SSHORTDATE, buffer, 64));
    int short_date = answered(answer[0], "M/d/yy");

    app_fill(buffer, 'X', sizeof(buffer));
    CALL(answer[1] = GetLocaleInfoA(0x0409UL, LOCALE_IMEASURE | 0x80000000UL, buffer, 64));
    return short_date && answered(answer[1], "1");
}

static int check_info_sizes(void)
{
    int answer[3];

    app_fill(buffer, 'X', sizeof(buffer));
    CALL(answer[0] = GetLocaleInfoA(LOCALE_USER_DEFAULT, LOCALE_SSHORTDATE, 0, 0));
    CALL(answer[1] = GetLocaleInfoA(LOCALE_USER_DEFAULT, LOCALE_SSHORTDATE, buffer, 2));
    int short_buffer = refused(answer[1], ERROR_INSUFFICIENT_BUFFER);

    /* Windows 95 answered 15 for these 13 characters: one NUL more. */
    app_fill(buffer, 'X', sizeof(buffer));
    CALL(answer[2] = GetLocaleInfoA(LOCALE_USER_DEFAULT, LOCALE_SCOUNTRY, buffer, 64));
    return answer[0] == 7 && short_buffer && answer[2] == 15 &&
           app_text_equal(buffer, "United States") && buffer[14] == '\0' && buffer[15] == 'X';
}

static int check_info_refusals(void)
{
    int answer[3];

    app_fill(buffer, 'X', sizeof(buffer));
    CALL(answer[0] = GetLocaleInfoA(LOCALE_USER_DEFAULT, 0x9999UL, buffer, 64));
    int unknown_type = refused(answer[0], ERROR_INVALID_FLAGS);
    CALL(answer[1] = GetLocaleInfoA(0x0407UL, LOCALE_SSHORTDATE, buffer, 64));
    int other_locale = refused(answer[1], ERROR_INVALID_PARAMETER);
    CALL(answer[2] = GetLocaleInfoA(LOCALE_USER_DEFAULT, LOCALE_SSHORTDATE, BAD_POINTER, 64));
    return unknown_type && other_locale && refused(answer[2], ERROR_NOACCESS);
}

static int check_dates(void)
{
    int answer[3];

    app_fill(buffer, 'X', sizeof(buffer));
    CALL(answer[0] = GetDateFormatA(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &moment, 0, buffer, 96));
    int short_date = answered(answer[0], "8/24/95");
    CALL(answer[1] = GetDateFormatA(LOCALE_USER_DEFAULT, DATE_LONGDATE, &moment, 0, buffer, 96));
    int long_date = answered(answer[1], "Thursday, August 24, 1995");
    CALL(answer[2] = GetDateFormatA(LOCALE_USER_DEFAULT, 0, &moment, "ddd MMM d yy, 'y'y", buffer,
                                    96));
    return short_date && long_date && answered(answer[2], "Thu Aug 24 95, y5");
}

static int check_date_refusals(void)
{
    SYSTEMTIME wrong = moment;
    int answer[4];

    wrong.wMonth = 13;
    app_fill(buffer, 'X', sizeof(buffer));
    CALL(answer[0] = GetDateFormatA(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &moment, "d", buffer, 96));
    int flags_and_picture = refused(answer[0], ERROR_INVALID_FLAGS);
    CALL(answer[1] = GetDateFormatA(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &wrong, 0, buffer, 96));
    int month13 = refused(answer[1], ERROR_INVALID_PARAMETER);
    CALL(answer[2] = GetDateFormatA(LOCALE_USER_DEFAULT, 0, &moment, BAD_POINTER, buffer, 96));
    int bad_picture = refused(answer[2], ERROR_NOACCESS);
    CALL(answer[3] = GetDateFormatA(LOCALE_USER_DEFAULT, DATE_SHORTDATE, BAD_POINTER, 0, buffer,
                                    96));
    return flags_and_picture && month13 && bad_picture && refused(answer[3], ERROR_NOACCESS);
}

static int check_times(void)
{
    int answer[3];

    app_fill(buffer, 'X', sizeof(buffer));
    CALL(answer[0] = GetTimeFormatA(LOCALE_USER_DEFAULT, 0, &moment, 0, buffer, 96));
    int full = answered(answer[0], "1:05:09 PM");
    CALL(answer[1] = GetTimeFormatA(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &moment, 0, buffer, 96));
    int no_seconds = answered(answer[1], "1:05 PM");
    CALL(answer[2] = GetTimeFormatA(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &moment, 0, 0, 0));
    return full && no_seconds && answer[2] == 8;
}

static int check_time_now(void)
{
    int answer;

    app_fill(buffer, 'X', sizeof(buffer));
    CALL(answer = GetTimeFormatA(LOCALE_USER_DEFAULT, TIME_NOSECONDS, 0, 0, buffer, 96));
    return answered(answer, "1:05 PM");
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long error;

    SetLastError(UNTOUCHED_ERROR);

    if (check_info()) {
        checks |= APP_LOCALE_INFO;
    }
    if (check_info_sizes()) {
        checks |= APP_LOCALE_INFO_SIZES;
    }
    if (check_info_refusals()) {
        checks |= APP_LOCALE_INFO_REFUSALS;
    }
    if (check_dates()) {
        checks |= APP_LOCALE_DATES;
    }
    if (check_date_refusals()) {
        checks |= APP_LOCALE_DATE_REFUSALS;
    }
    if (check_times()) {
        checks |= APP_LOCALE_TIMES;
    }
    if (check_time_now()) {
        checks |= APP_LOCALE_TIME_NOW;
    }

    CALL(error = GetLastError());
    if (error == UNTOUCHED_ERROR) {
        checks |= APP_LOCALE_LAST_ERROR;
    }
    if (stack_balanced) {
        checks |= APP_LOCALE_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
