/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * FormatMessageA's text: Q80SHL's escapes and inserts (80:476-484), the
 * widths, a message table laid out as MESSAGE_RESOURCE_DATA, and the
 * system's texts Windows 95 gave (80:485-488). Inserts here are their
 * number and format written out, so each shows what it was asked for.
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "kernel32/format_message.h"

static bool echo(void *context, uint32_t number, const char *format, char *out, uint32_t size,
                 uint32_t *length_out)
{
    int written;

    (void) context;
    written = snprintf(out, size, "<%u:%s>", (unsigned) number, format);
    if (written < 0 || (uint32_t) written >= size) {
        return false;
    }
    *length_out = (uint32_t) written;

    return true;
}

static bool refuse(void *context, uint32_t number, const char *format, char *out, uint32_t size,
                   uint32_t *length_out)
{
    (void) context;
    (void) number;
    (void) format;
    (void) out;
    (void) size;
    (void) length_out;

    return false;
}

static const FormatMessageInserts echoed = {echo, NULL};

static void expect(const char *what, const char *text, const FormatMessageInserts *inserts,
                   uint32_t width, const char *want)
{
    char out[256];
    uint32_t length = 0xFFFFFFFFU;

    memset(out, 'Z', sizeof(out));
    host_expect(what, format_message(text, inserts, width, out, sizeof(out), &length));
    host_expect_string(what, out, want);
    host_expect_u32(what, length, (uint32_t) strlen(want));
}

static void escapes(void)
{
    expect("an insert with its format", "A%1!08x!B", &echoed, 0, "A<1:08x>B");
    expect("an insert's format is s by default", "<%1>", &echoed, 0, "<<1:s>>");
    expect("two digits make one insert", "%12%3", &echoed, 0, "<12:s><3:s>");
    expect("a third digit is text", "%123", &echoed, 0, "<12:s>3");
    expect("%% is %", "100%% sure", &echoed, 0, "100% sure");
    expect("%n breaks the line", "x%ny", &echoed, 0, "x\r\ny");
    expect("%0 ends the text", "abc%0def", &echoed, 0, "abc");
    expect("other characters stand for themselves", "a% b%.c%!d", &echoed, 0, "a b.c!d");
    expect("a lone % at the end is nothing", "end%", &echoed, 0, "end");
    expect("an unclosed format is text", "%1!x", &echoed, 0, "<1:s>!x");
    expect("inserts passed through", "<%1!s!%2%%>", NULL, 0, "<%1!s!%2%>");
    expect("the text's own breaks kept", "a\r\nb", &echoed, 0, "a\r\nb");

    char out[8];
    uint32_t length;
    FormatMessageInserts refused = {refuse, NULL};

    host_expect("an insert that cannot be read fails",
                !format_message("%1", &refused, 0, out, sizeof(out), &length));
    host_expect("a text that does not fit fails",
                !format_message("12345678", NULL, 0, out, sizeof(out), &length));
    host_expect("one that just fits is made",
                format_message("1234567", NULL, 0, out, sizeof(out), &length) && length == 7);
}

static void widths(void)
{
    expect("joined: the text's breaks go", "one\r\ntwo%nthree", &echoed, 0xFF, "onetwo\r\nthree");
    expect("wrapped at the last space", "aaa bbb ccc", &echoed, 7, "aaa bbb\r\nccc");
    expect("wrapped where it is without a space", "abcdefghij", &echoed, 4, "abcd\r\nefgh\r\nij");
}

/* A table as app_k32_format_message.rc lays one out. */
static const uint8_t table_bytes[] = {
    2,   0, 0, 0, 100, 0,   0,   0,   101, 0,   0,   0,   28,  0,   0,   0,   200, 0,   0, 0,
    200, 0, 0, 0, 60,  0,   0,   0,   12,  0,   0,   0,   'H', 'i', ' ', '%', '1', '.', 0, 0,
    20,  0, 1, 0, 'W', 0,   'i', 0,   'd', 0,   'e', 0,   ' ', 0,   '%', 0,   '1', 0,   0, 0,
    20,  0, 0, 0, 'T', 'w', 'o', ' ', 'h', 'u', 'n', 'd', 'r', 'e', 'd', 's', 0,   0,   0, 0,
};

static bool table_read(void *context, uint32_t offset, void *out, uint32_t size)
{
    (void) context;
    memcpy(out, &table_bytes[offset], size);

    return true;
}

static void tables(void)
{
    FormatMessageTable table = {table_read, sizeof(table_bytes), NULL};
    FormatMessageTable short_table = {table_read, 30, NULL};
    char out[32];

    host_expect("the first block's first",
                format_message_table_find(&table, 100, out, sizeof(out)) &&
                    strcmp(out, "Hi %1.") == 0);
    host_expect("a Unicode entry", format_message_table_find(&table, 101, out, sizeof(out)) &&
                                       strcmp(out, "Wide %1") == 0);
    host_expect("the second block", format_message_table_find(&table, 200, out, sizeof(out)) &&
                                        strcmp(out, "Two hundreds") == 0);
    host_expect("between the blocks", !format_message_table_find(&table, 150, out, sizeof(out)));
    host_expect("past them", !format_message_table_find(&table, 201, out, sizeof(out)));
    host_expect("a table cut short",
                !format_message_table_find(&short_table, 101, out, sizeof(out)));
    host_expect("a text too long for the buffer", !format_message_table_find(&table, 200, out, 8));
}

static void system_texts(void)
{
    host_expect_string("2", format_message_system(2),
                       "The system cannot find the file specified.\r\n");
    host_expect_string("5", format_message_system(5), "Access is denied.\r\n");
    host_expect_string("87", format_message_system(87), "The parameter is incorrect.\r\n");
    host_expect_string("1400", format_message_system(1400), "Invalid window handle.\r\n");
    host_expect_string("a break inside", format_message_system(32),
                       "The process cannot access the file because\r\n"
                       "it is being used by another process.\r\n");
    host_expect_string("a break before the last word", format_message_system(122),
                       "The data area passed to a system call is too\r\nsmall.\r\n");
    host_expect_string("an insert", format_message_system(193),
                       "%1 is not a valid Win32 application.\r\n");
    host_expect_string("267", format_message_system(267), "The directory name is invalid.\r\n");
    host_expect("an error with no text", format_message_system(0x12345) == NULL);
}

void test_format_message(void)
{
    escapes();
    widths();
    tables();
    system_texts();
}
