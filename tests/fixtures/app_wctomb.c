/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * WideCharToMultiByte, which the Visual C++ 2.0 printf program imports and
 * never calls on a clean run. Every output buffer is filled with 0xCC first,
 * so "wrote nothing" and "wrote exactly this far" are both things the program
 * can see.
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) int __stdcall WideCharToMultiByte(unsigned int CodePage,
                                                        unsigned long dwFlags,
                                                        const unsigned short *lpWideCharStr,
                                                        int cchWideChar, char *lpMultiByteStr,
                                                        int cbMultiByte, const char *lpDefaultChar,
                                                        int *lpUsedDefaultChar);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);

#define CP_ACP 0
#define CP_OEMCP 1
#define CODE_PAGE_ANSI 1252
#define CODE_PAGE_OEM 437
#define CODE_PAGE_UNSUPPORTED 932

#define WC_DEFAULTCHAR 0x00000040
#define WC_COMPOSITECHECK 0x00000200

/* WC_NO_BEST_FIT_CHARS, which Windows 95 predates. */
#define WC_UNKNOWN_FLAG 0x00000400

#define ERROR_INVALID_PARAMETER 87
#define ERROR_INSUFFICIENT_BUFFER 122
#define ERROR_INVALID_FLAGS 1004

#define FILL 0xCC

/* Larger than any result, so the bytes after one can be checked untouched. */
#define BUFFER_SIZE 16

static const unsigned short hello[] = {'H', 'E', 'L', 'L', 'O', 0};

#define HELLO_UNITS 5

static const unsigned short e_acute[] = {0x00E9};
static const unsigned short euro[] = {0x20AC};

/* WHITE SMILING FACE, which neither code page has a byte for. */
static const unsigned short smiley[] = {'A', 0x263A, 'B'};

static unsigned long checks;

static int stack_balanced = 1;

static unsigned long before_call;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int fails_with(int result, unsigned long expected_error)
{
    unsigned long error;

    CALL(error = GetLastError());

    return result == 0 && error == expected_error;
}

static int convert_one(unsigned int code_page, const unsigned short *unit, unsigned char *out)
{
    char buffer[BUFFER_SIZE];
    int length;

    app_fill(buffer, FILL, sizeof(buffer));
    CALL(length = WideCharToMultiByte(code_page, 0, unit, 1, buffer, sizeof(buffer), 0, 0));

    *out = (unsigned char) buffer[0];

    return length == 1 && app_all_bytes_are(buffer + 1, FILL, sizeof(buffer) - 1);
}

static int check_ascii(char converted[BUFFER_SIZE])
{
    int length;
    int used = 7;

    app_fill(converted, FILL, BUFFER_SIZE);
    CALL(length = WideCharToMultiByte(CP_ACP, 0, hello, HELLO_UNITS, converted, BUFFER_SIZE, 0,
                                      &used));

    /* An explicit count adds no terminator: the byte after it is still fill. */
    return length == HELLO_UNITS && app_bytes_equal(converted, "HELLO", HELLO_UNITS) &&
           app_all_bytes_are(converted + HELLO_UNITS, FILL, BUFFER_SIZE - HELLO_UNITS) &&
           used == 0;
}

static int check_size_query(void)
{
    char buffer[BUFFER_SIZE];
    int length;

    app_fill(buffer, FILL, sizeof(buffer));
    CALL(length = WideCharToMultiByte(CP_ACP, 0, hello, -1, buffer, 0, 0, 0));

    if (length != HELLO_UNITS + 1 || !app_all_bytes_are(buffer, FILL, sizeof(buffer))) {
        return 0;
    }

    /* The buffer may be absent altogether when only the size is asked for. */
    CALL(length = WideCharToMultiByte(CP_ACP, 0, hello, HELLO_UNITS, 0, 0, 0, 0));

    return length == HELLO_UNITS;
}

static int check_terminator(void)
{
    char buffer[BUFFER_SIZE];
    int length;

    app_fill(buffer, FILL, sizeof(buffer));
    CALL(length = WideCharToMultiByte(CP_ACP, 0, hello, -1, buffer, sizeof(buffer), 0, 0));

    return length == HELLO_UNITS + 1 && app_bytes_equal(buffer, "HELLO", HELLO_UNITS + 1) &&
           app_all_bytes_are(buffer + HELLO_UNITS + 1, FILL, sizeof(buffer) - HELLO_UNITS - 1);
}

/* Too small by one, and nothing may be written, not even what would have fit. */
static int check_insufficient(void)
{
    char buffer[BUFFER_SIZE];
    int length;

    app_fill(buffer, FILL, sizeof(buffer));
    CALL(length = WideCharToMultiByte(CP_ACP, 0, hello, HELLO_UNITS, buffer, HELLO_UNITS - 1, 0,
                                      0));

    return fails_with(length, ERROR_INSUFFICIENT_BUFFER) &&
           app_all_bytes_are(buffer, FILL, sizeof(buffer));
}

static int check_default_char(const char *default_char, char expected)
{
    char buffer[BUFFER_SIZE];
    int length;
    int used = 7;

    app_fill(buffer, FILL, sizeof(buffer));
    CALL(length = WideCharToMultiByte(CP_ACP, 0, smiley, 3, buffer, sizeof(buffer), default_char,
                                      &used));

    return length == 3 && buffer[0] == 'A' && buffer[1] == expected && buffer[2] == 'B' &&
           used == 1;
}

/*
 * The size query reports the default being needed too, and a call that needed
 * none says so rather than leaving the flag as it found it.
 */
static int check_used_default_reported(void)
{
    int used = 7;
    int length;

    CALL(length = WideCharToMultiByte(CP_OEMCP, 0, smiley, 3, 0, 0, 0, &used));

    if (length != 3 || used != 1) {
        return 0;
    }

    CALL(length = WideCharToMultiByte(CP_OEMCP, 0, e_acute, 1, 0, 0, 0, &used));

    return length == 1 && used == 0;
}

static int check_cp1252(void)
{
    unsigned char byte;

    return convert_one(CP_ACP, euro, &byte) && byte == 0x80 &&
           convert_one(CODE_PAGE_ANSI, euro, &byte) && byte == 0x80;
}

/*
 * The one place CP_OEMCP can be told from CP_ACP from outside, which GetCPInfo
 * could never show: the same character comes back as a different byte.
 */
static int check_cp437(unsigned char *oem, unsigned char *ansi)
{
    unsigned char direct;

    return convert_one(CP_OEMCP, e_acute, oem) && *oem == 0x82 &&
           convert_one(CODE_PAGE_OEM, e_acute, &direct) && direct == 0x82 &&
           convert_one(CP_ACP, e_acute, ansi) && *ansi == 0xE9;
}

static int check_bad_codepage(void)
{
    char buffer[BUFFER_SIZE];
    int length;

    app_fill(buffer, FILL, sizeof(buffer));
    CALL(length = WideCharToMultiByte(CODE_PAGE_UNSUPPORTED, 0, hello, HELLO_UNITS, buffer,
                                      sizeof(buffer), 0, 0));

    return fails_with(length, ERROR_INVALID_PARAMETER) &&
           app_all_bytes_are(buffer, FILL, sizeof(buffer));
}

static int check_bad_flags(void)
{
    char buffer[BUFFER_SIZE];
    int length;

    CALL(length = WideCharToMultiByte(CP_ACP, WC_UNKNOWN_FLAG, hello, HELLO_UNITS, buffer,
                                      sizeof(buffer), 0, 0));

    return fails_with(length, ERROR_INVALID_FLAGS);
}

static int check_accepted_flags(void)
{
    char buffer[BUFFER_SIZE];
    int length;

    app_fill(buffer, FILL, sizeof(buffer));
    CALL(length = WideCharToMultiByte(CP_ACP, WC_COMPOSITECHECK | WC_DEFAULTCHAR, hello,
                                      HELLO_UNITS, buffer, sizeof(buffer), 0, 0));

    return length == HELLO_UNITS && app_bytes_equal(buffer, "HELLO", HELLO_UNITS);
}

static int check_bad_buffers(void)
{
    char buffer[BUFFER_SIZE];
    int length;

    CALL(length = WideCharToMultiByte(CP_ACP, 0, 0, HELLO_UNITS, buffer, sizeof(buffer), 0, 0));

    if (!fails_with(length, ERROR_INVALID_PARAMETER)) {
        return 0;
    }

    CALL(length = WideCharToMultiByte(CP_ACP, 0, hello, 0, buffer, sizeof(buffer), 0, 0));

    if (!fails_with(length, ERROR_INVALID_PARAMETER)) {
        return 0;
    }

    CALL(length = WideCharToMultiByte(CP_ACP, 0, hello, -2, buffer, sizeof(buffer), 0, 0));

    if (!fails_with(length, ERROR_INVALID_PARAMETER)) {
        return 0;
    }

    CALL(length = WideCharToMultiByte(CP_ACP, 0, hello, HELLO_UNITS, 0, sizeof(buffer), 0, 0));

    if (!fails_with(length, ERROR_INVALID_PARAMETER)) {
        return 0;
    }

    CALL(length = WideCharToMultiByte(CP_ACP, 0, hello, HELLO_UNITS, buffer, -1, 0, 0));

    return fails_with(length, ERROR_INVALID_PARAMETER);
}

/* A conversion that works, including one that needed the default character. */
static int check_last_error_preserved(void)
{
    char buffer[BUFFER_SIZE];
    int length;
    int converted;
    unsigned long error;

    CALL(length = WideCharToMultiByte(CODE_PAGE_UNSUPPORTED, 0, hello, 1, buffer, 1, 0, 0));

    if (!fails_with(length, ERROR_INVALID_PARAMETER)) {
        return 0;
    }

    CALL(converted = WideCharToMultiByte(CP_ACP, 0, smiley, 3, buffer, sizeof(buffer), 0, 0));
    CALL(error = GetLastError());

    return converted == 3 && error == ERROR_INVALID_PARAMETER;
}

static void report_byte(void *out, const char *label, unsigned char byte)
{
    char text[9];

    app_hex8(byte, text);
    /* The last two digits are the byte. */
    app_report(out, label, text + 6);
}

void mainCRTStartup(void)
{
    void *out;
    char converted[BUFFER_SIZE];
    unsigned char oem = 0;
    unsigned char ansi = 0;

    CALL(out = GetStdHandle(STD_OUTPUT_HANDLE));

    if (check_ascii(converted)) {
        checks |= APP_WCTMB_ASCII;
    }

    if (check_size_query()) {
        checks |= APP_WCTMB_SIZE_QUERY;
    }

    if (check_terminator()) {
        checks |= APP_WCTMB_TERMINATOR;
    }

    if (check_insufficient()) {
        checks |= APP_WCTMB_INSUFFICIENT;
    }

    if (check_default_char(0, '?') && check_used_default_reported()) {
        checks |= APP_WCTMB_DEFAULT_CHAR;
    }

    if (check_default_char("*", '*')) {
        checks |= APP_WCTMB_CUSTOM_DEFAULT;
    }

    if (check_cp1252()) {
        checks |= APP_WCTMB_CP1252;
    }

    if (check_cp437(&oem, &ansi)) {
        checks |= APP_WCTMB_CP437;
    }

    if (check_bad_codepage()) {
        checks |= APP_WCTMB_BAD_CODEPAGE;
    }

    if (check_bad_flags()) {
        checks |= APP_WCTMB_BAD_FLAGS;
    }

    if (check_accepted_flags()) {
        checks |= APP_WCTMB_ACCEPTED_FLAGS;
    }

    if (check_bad_buffers()) {
        checks |= APP_WCTMB_BAD_BUFFERS;
    }

    if (check_last_error_preserved()) {
        checks |= APP_WCTMB_LAST_ERROR;
    }

    /* The first conversion's bytes as they came back, not a literal. */
    app_write_text(out, "WCTMB=");
    app_write(out, converted, HELLO_UNITS);
    app_write(out, "\n", 1);

    report_byte(out, "E-ACUTE-OEM=", oem);
    report_byte(out, "E-ACUTE-ANSI=", ansi);

    if (stack_balanced) {
        checks |= APP_WCTMB_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
