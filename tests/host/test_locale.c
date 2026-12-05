/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The locale, held to what Windows 95 answered in Q25NLS: every GetLocaleInfoA
 * line of the trace, and every GetDateFormatA and GetTimeFormatA case, whose
 * inputs are Q25NLS's own. What a buffer of a given size gets back is worked
 * out here as the KERNEL32 bodies do it, so the trace's sizes and errors are
 * held too. The German lines are left out: this kernel has one locale.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "locale.h"

#define STRINGIFY_VALUE(value) #value
#define STRINGIFY(value) STRINGIFY_VALUE(value)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q25NLS.TXT"

#define Q25_BUFFER 1100
#define ERROR_INVALID_PARAMETER 87U
#define ERROR_INSUFFICIENT_BUFFER 122U
#define ERROR_INVALID_FLAGS 1004U
#define LOCALE_GERMAN 0x0407U

typedef struct
{
    const char *name;
    uint32_t flags;
    const char *picture;
    uint16_t month;
    uint16_t day;
    uint16_t hour;
    uint16_t minute;
    uint16_t second;
    int size;
} FormatCase;

static char trace[32768];

static bool load_trace(void)
{
    FILE *file = fopen(TRACE_PATH, "rb");
    size_t length;

    if (file == NULL) {
        return false;
    }
    length = fread(trace, 1, sizeof(trace) - 1, file);
    fclose(file);
    trace[length] = '\0';

    return length != 0 && length < sizeof(trace) - 1;
}

/* The trace line that starts with the prefix, which ends at a field's '|'. */
static const char *find_line(const char *prefix)
{
    size_t length = strlen(prefix);

    for (const char *line = trace; *line != '\0';) {
        if (strncmp(line, prefix, length) == 0) {
            return line;
        }
        line = strchr(line, '\n');
        if (line == NULL) {
            break;
        }
        line++;
    }

    return NULL;
}

/* A field's text, up to the next field or the end of the line. */
static bool field(const char *line, const char *key, char *out, size_t size)
{
    char tag[16];
    const char *end = strchr(line, '\n');
    const char *at;
    size_t length = 0;

    snprintf(tag, sizeof(tag), "|%s=", key);
    at = strstr(line, tag);
    if (at == NULL || (end != NULL && at > end)) {
        return false;
    }
    for (at += strlen(tag); at[length] != '\0' && at[length] != '|' && at[length] != '\n' &&
                            at[length] != '\r' && length + 1 < size;
         length++) {
        out[length] = at[length];
    }
    out[length] = '\0';

    return true;
}

static uint32_t number(const char *line, const char *key)
{
    char text[16];

    return field(line, key, text, sizeof(text)) ? (uint32_t) strtol(text, NULL, 0) : 0xFFFFFFFFU;
}

/* v0, v1 and v2 joined, with Q25NLS's ~XX escapes undone. */
static void value_of(const char *line, char *out, size_t size)
{
    static const char *const keys[] = {"v0", "v1", "v2"};
    char joined[96] = "";
    size_t used = 0;

    for (size_t part = 0; part < 3; part++) {
        char piece[32];

        if (field(line, keys[part], piece, sizeof(piece))) {
            strncat(joined, piece, sizeof(joined) - strlen(joined) - 1);
        }
    }
    for (size_t index = 0; joined[index] != '\0' && used + 1 < size; index++) {
        if (joined[index] == '~' && joined[index + 1] != '\0' && joined[index + 2] != '\0') {
            char hex[3] = {joined[index + 1], joined[index + 2], '\0'};

            out[used++] = (char) strtol(hex, NULL, 16);
            index += 2;
        } else {
            out[used++] = joined[index];
        }
    }
    out[used] = '\0';
}

/* Holds a line's r, err and value to what a body gives for an answer of this many bytes. */
static void expect_bytes(const char *what, const char *line, const char *text, uint32_t needed,
                         int size)
{
    uint32_t answer = number(line, "r");
    uint32_t error = number(line, "err");
    char value[96];

    if (size == 0) {
        host_expect_u32(what, answer, needed);
    } else if ((uint32_t) size < needed) {
        host_expect_u32(what, answer, 0);
        host_expect_u32(what, error, ERROR_INSUFFICIENT_BUFFER);
    } else {
        host_expect_u32(what, answer, needed);
        host_expect_u32(what, error, 0);
        value_of(line, value, sizeof(value));
        host_expect_string(what, text, value);
    }
}

static void expect_answer(const char *what, const char *line, const char *text, int size)
{
    expect_bytes(what, line, text, (uint32_t) strlen(text) + 1, size);
}

static void expect_refused(const char *what, const char *line, locale_format_t result)
{
    uint32_t error = number(line, "err");

    host_expect_u32(what, number(line, "r"), 0);
    if (result == LocaleFormatBadFlags) {
        host_expect_u32(what, error, ERROR_INVALID_FLAGS);
    } else {
        host_expect("a time Windows 95 refused is refused", result == LocaleFormatBadTime);
        host_expect_u32(what, error, ERROR_INVALID_PARAMETER);
    }
}

static void test_values(void)
{
    uint32_t lines = 0;

    for (const char *line = strstr(trace, "Q25NLS|loc|"); line != NULL;
         line = strstr(line + 1, "Q25NLS|loc|")) {
        char name[32];
        uint32_t lcid = number(line, "lcid");
        uint32_t lctype = number(line, "t") & ~LOCALE_NOUSEROVERRIDE;
        int size = (int) number(line, "size");
        const char *value;

        field(line, "n", name, sizeof(name));
        if (lcid == LOCALE_GERMAN) {
            host_expect("only one locale", !locale_known(lcid));
            continue;
        }
        lines++;
        host_expect(name, locale_known(lcid));
        uint32_t bytes = 0;

        value = locale_value(lctype, &bytes);
        if (number(line, "r") == 0 && number(line, "err") == ERROR_INVALID_FLAGS) {
            host_expect(name, value == NULL);
        } else {
            host_expect(name, value != NULL);
            if (value != NULL) {
                expect_bytes(name, line, value, bytes, size);
            }
        }
    }
    host_expect_u32("locale lines held", lines, 43);
}

static void run_format(const char *kind, const FormatCase *cases, size_t count, bool date)
{
    for (size_t index = 0; index < count; index++) {
        const FormatCase *item = &cases[index];
        LocaleTime time = {1995, item->month, item->day, item->hour, item->minute, item->second};
        char prefix[48];
        char out[256];
        uint32_t length = 0;
        locale_format_t result;
        const char *line;

        snprintf(prefix, sizeof(prefix), "Q25NLS|%s|n=%s|", kind, item->name);
        line = find_line(prefix);
        host_expect(prefix, line != NULL);
        if (line == NULL) {
            continue;
        }
        memset(out, 'x', sizeof(out));
        result =
            date ? locale_format_date(&time, item->flags, item->picture, out, sizeof(out), &length)
                 : locale_format_time(&time, item->flags, item->picture, out, sizeof(out), &length);
        if (result == LocaleFormatOk) {
            host_expect_u32(prefix, (uint32_t) strlen(out), length);
            expect_answer(prefix, line, out, item->size);
        } else {
            expect_refused(prefix, line, result);
        }
    }
}

static void test_dates(void)
{
    static const FormatCase cases[] = {
        {"short", DATE_SHORTDATE, NULL, 8, 24, 13, 5, 9, Q25_BUFFER},
        {"long", DATE_LONGDATE, NULL, 8, 24, 13, 5, 9, Q25_BUFFER},
        {"none", 0, NULL, 8, 24, 13, 5, 9, Q25_BUFFER},
        {"pic_long", 0, "dddd, MMMM dd, yyyy", 8, 24, 13, 5, 9, Q25_BUFFER},
        {"pic_short", 0, "ddd MMM d yy", 8, 24, 13, 5, 9, Q25_BUFFER},
        {"pic_bare", 0, "d/M/y", 8, 24, 13, 5, 9, Q25_BUFFER},
        {"pic_yyy", 0, "yyy MMMMM", 8, 24, 13, 5, 9, Q25_BUFFER},
        {"pic_quote", 0, "'Day' d, dd'th' ''", 8, 24, 13, 5, 9, Q25_BUFFER},
        {"pic_era", 0, "gg yyyy", 8, 24, 13, 5, 9, Q25_BUFFER},
        {"flags_and_pic", DATE_SHORTDATE, "d", 8, 24, 13, 5, 9, Q25_BUFFER},
        {"size_zero", DATE_SHORTDATE, NULL, 8, 24, 13, 5, 9, 0},
        {"size_short", DATE_SHORTDATE, NULL, 8, 24, 13, 5, 9, 3},
        {"month13", DATE_SHORTDATE, NULL, 13, 24, 13, 5, 9, Q25_BUFFER},
        {"feb31", DATE_SHORTDATE, NULL, 2, 31, 13, 5, 9, Q25_BUFFER},
        {"weekday_wrong", DATE_LONGDATE, NULL, 8, 24, 13, 5, 9, Q25_BUFFER},
        {"midnight", DATE_SHORTDATE, NULL, 8, 24, 0, 0, 0, Q25_BUFFER},
    };

    run_format("date", cases, sizeof(cases) / sizeof(cases[0]), true);
}

static void test_times(void)
{
    static const FormatCase cases[] = {
        {"none", 0, NULL, 8, 24, 13, 5, 9, Q25_BUFFER},
        {"noseconds", TIME_NOSECONDS, NULL, 8, 24, 13, 5, 9, Q25_BUFFER},
        {"nominutes", TIME_NOMINUTESORSECONDS, NULL, 8, 24, 13, 5, 9, Q25_BUFFER},
        {"nomarker", TIME_NOTIMEMARKER, NULL, 8, 24, 13, 5, 9, Q25_BUFFER},
        {"force24", TIME_FORCE24HOURFORMAT, NULL, 8, 24, 13, 5, 9, Q25_BUFFER},
        {"noseconds24", TIME_NOSECONDS | TIME_FORCE24HOURFORMAT, NULL, 8, 24, 13, 5, 9, Q25_BUFFER},
        {"midnight", 0, NULL, 8, 24, 0, 0, 0, Q25_BUFFER},
        {"midnight_ns", TIME_NOSECONDS, NULL, 8, 24, 0, 0, 0, Q25_BUFFER},
        {"noon", 0, NULL, 8, 24, 12, 0, 0, Q25_BUFFER},
        {"pic_full", 0, "hh':'mm':'ss tt", 8, 24, 13, 5, 9, Q25_BUFFER},
        {"pic_bare", 0, "H:m:s t", 8, 24, 13, 5, 9, Q25_BUFFER},
        {"pic_word", 0, "hh 'o''clock' tt", 8, 24, 13, 5, 9, Q25_BUFFER},
        {"flags_and_pic", TIME_NOSECONDS, "H", 8, 24, 13, 5, 9, Q25_BUFFER},
        {"size_zero", TIME_NOSECONDS, NULL, 8, 24, 13, 5, 9, 0},
        {"size_short", TIME_NOSECONDS, NULL, 8, 24, 13, 5, 9, 3},
        {"hour24", 0, NULL, 8, 24, 24, 5, 9, Q25_BUFFER},
    };

    run_format("time", cases, sizeof(cases) / sizeof(cases[0]), false);
}

/* A buffer too small for the text still gets a terminated start, never more. */
static void test_capacity(void)
{
    LocaleTime time = {1995, 8, 24, 13, 5, 9};
    char out[8];
    uint32_t length = 0;

    memset(out, 'x', sizeof(out));
    host_expect("long date into eight bytes",
                locale_format_date(&time, DATE_LONGDATE, NULL, out, 5, &length) == LocaleFormatOk);
    host_expect_u32("the whole length all the same", length, 25);
    host_expect_string("what fits", out, "Thur");
    host_expect("nothing past the capacity", out[5] == 'x');
}

/*
 * Windows 95's lists for U.S. English, each starting with the user's format:
 * what EnumDateFormatsA and EnumTimeFormatsA give first.
 */
static void test_lists(void)
{
    static const char *const short_dates[] = {"M/d/yy",     "M/d/yyyy", "MM/dd/yy",
                                              "MM/dd/yyyy", "yy/MM/dd", "dd-MMM-yy"};
    static const char *const long_dates[] = {"dddd, MMMM dd, yyyy", "MMMM dd, yyyy",
                                             "dddd, dd MMMM, yyyy", "dd MMMM, yyyy"};
    static const char *const times[] = {"h:mm:ss tt", "hh:mm:ss tt", "H:mm:ss", "HH:mm:ss"};
    static const struct
    {
        locale_list_t list;
        uint32_t lctype;
        const char *const *formats;
        uint32_t count;
    } lists[] = {
        {LocaleListShortDate, 0x001F, short_dates, 6},
        {LocaleListLongDate, 0x0020, long_dates, 4},
        {LocaleListTime, 0x1003, times, 4},
    };

    for (uint32_t which = 0; which < sizeof(lists) / sizeof(lists[0]); which++) {
        char name[64];

        for (uint32_t index = 0; index < lists[which].count; index++) {
            const char *format = locale_list_format(lists[which].list, index);

            snprintf(name, sizeof(name), "list %u format %u", which, index);
            host_expect_string(name, format != NULL ? format : "(none)",
                               lists[which].formats[index]);
        }
        snprintf(name, sizeof(name), "list %u ends", which);
        host_expect(name, locale_list_format(lists[which].list, lists[which].count) == NULL);
        snprintf(name, sizeof(name), "list %u starts with the user's format", which);
        host_expect_string(name, locale_value(lists[which].lctype, NULL), lists[which].formats[0]);
    }
}

typedef struct
{
    const char *value;
    const char *expected;
} NumberCase;

static void expect_numbers(const char *what, const LocaleNumberFormat *format,
                           const NumberCase *cases, uint32_t count)
{
    for (uint32_t index = 0; index < count; index++) {
        char out[64];
        char name[96];
        uint32_t length = 0;
        locale_format_t answer =
            locale_format_number(cases[index].value, format, out, sizeof(out), &length);

        snprintf(name, sizeof(name), "%s \"%s\"", what, cases[index].value);
        if (cases[index].expected == NULL) {
            host_expect(name, answer == LocaleFormatBadNumber);
            continue;
        }
        host_expect(name, answer == LocaleFormatOk);
        host_expect_string(name, out, cases[index].expected);
        host_expect_u32(name, length, (uint32_t) strlen(cases[index].expected));
    }
}

/*
 * GetNumberFormatA's text: the locale's own format (two digits, a leading
 * zero, groups of three, "-1.1"), rounding half up, a value that rounds to
 * nothing losing its sign, and the values it refuses (PROVISIONAL: Q100NLS).
 */
static void test_numbers(void)
{
    static const NumberCase own[] = {
        {"1234.5", "1,234.50"},
        {"-1234.567", "-1,234.57"},
        {"0.5", "0.50"},
        {"999.999", "1,000.00"},
        {"-0.001", "0.00"},
        {"5", "5.00"},
        {"0012", "12.00"},
        {".125", "0.13"},
        {"1234567", "1,234,567.00"},
        {"", NULL},
        {"-", NULL},
        {".", NULL},
        {"1.2.3", NULL},
        {"12a", NULL},
        {"--1", NULL},
        {" 1", NULL},
    };
    static const NumberCase plain[] = {
        {"-12.5", "(13)"},
        {"0.4", "0"},
        {"1234567", "1234567"},
        {"-0.4", "0"},
    };
    static const NumberCase spaced[] = {
        {".5", ".500"},
        {"-1", "1.000 -"},
        {"1234567", "1 23 45 67.000"},
    };
    static const NumberCase order2[] = {{"-1", "- 1.0"}};
    static const NumberCase order3[] = {{"-1", "1.0-"}};
    LocaleNumberFormat format;

    locale_number_format(&format);
    host_expect_u32("the locale's digits", format.digits, 2);
    host_expect_u32("the locale's leading zero", format.leading_zero, 1);
    host_expect_u32("the locale's grouping", format.grouping, 3);
    host_expect_string("the locale's decimal", format.decimal, ".");
    host_expect_string("the locale's thousand", format.thousand, ",");
    expect_numbers("own", &format, own, sizeof(own) / sizeof(own[0]));

    format = (LocaleNumberFormat) {0, 0, 0, ".", ",", 0};
    expect_numbers("plain", &format, plain, sizeof(plain) / sizeof(plain[0]));
    format = (LocaleNumberFormat) {3, 0, 2, ".", " ", 4};
    expect_numbers("spaced", &format, spaced, sizeof(spaced) / sizeof(spaced[0]));
    format = (LocaleNumberFormat) {1, 1, 3, ".", ",", 2};
    expect_numbers("order 2", &format, order2, 1);
    format.negative_order = 3;
    expect_numbers("order 3", &format, order3, 1);

    {
        static const NumberCase refused[] = {{"1", NULL}};
        static const LocaleNumberFormat bad[] = {
            {2, 1, 10, ".", ",", 1},   {2, 1, 3, ".", ",", 5},    {10, 1, 3, ".", ",", 1},
            {2, 1, 3, "abcd", ",", 1}, {2, 1, 3, ".", "wxyz", 1},
        };

        for (uint32_t index = 0; index < sizeof(bad) / sizeof(bad[0]); index++) {
            expect_numbers("a format refused", &bad[index], refused, 1);
        }
    }
    {
        char out[8];
        uint32_t length = 0;

        memset(out, 'x', sizeof(out));
        locale_number_format(&format);
        host_expect("a long number into five bytes",
                    locale_format_number("1234567", &format, out, 5, &length) == LocaleFormatOk);
        host_expect_u32("its whole length all the same", length, 12);
        host_expect_string("what fits", out, "1,23");
        host_expect("nothing past the capacity", out[5] == 'x');
    }
}

void test_locale(void)
{
    host_expect("the Q25NLS trace can be read", load_trace());
    test_values();
    test_dates();
    test_times();
    test_capacity();
    test_lists();
    test_numbers();
}
