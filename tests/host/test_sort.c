/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The word sort, held to every pair Q25NLS compared on Windows 95: lstrcmpiA's
 * answer (i), lstrcmpA's (c) and CompareStringA's with NORM_IGNORECASE (is),
 * read from the trace itself. Then which bytes weigh something, the flags
 * that change what counts, and a text that cannot be read.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sort.h"

#define STRINGIFY_VALUE(value) #value
#define STRINGIFY(value) STRINGIFY_VALUE(value)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q25NLS.TXT"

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

static bool read_memory(void *context, uint32_t offset, uint8_t *out, uint32_t count)
{
    memcpy(out, (const uint8_t *) context + offset, count);

    return true;
}

static bool read_nothing(void *context, uint32_t offset, uint8_t *out, uint32_t count)
{
    (void) context;
    (void) offset;
    (void) out;
    (void) count;

    return false;
}

static int compare(const char *first, const char *second, uint32_t flags)
{
    SortText left = {read_memory, (void *) first, (uint32_t) strlen(first)};
    SortText right = {read_memory, (void *) second, (uint32_t) strlen(second)};

    switch (sort_compare(&left, &right, flags)) {
    case SortLess:
        return -1;
    case SortEqual:
        return 0;
    case SortGreater:
        return 1;
    default:
        return 99;
    }
}

/* A field's value with Q25NLS's ~XX escapes undone. */
static bool field(const char *line, const char *key, char *out, size_t size)
{
    char tag[16];
    const char *end = strchr(line, '\n');
    const char *at;
    size_t used = 0;

    snprintf(tag, sizeof(tag), "|%s=", key);
    at = strstr(line, tag);
    if (at == NULL || (end != NULL && at > end)) {
        return false;
    }
    for (at += strlen(tag);
         *at != '\0' && *at != '|' && *at != '\n' && *at != '\r' && used + 1 < size; at++) {
        if (at[0] == '~' && at[1] != '\0' && at[2] != '\0') {
            char hex[3] = {at[1], at[2], '\0'};

            out[used++] = (char) strtol(hex, NULL, 16);
            at += 2;
        } else {
            out[used++] = *at;
        }
    }
    out[used] = '\0';

    return true;
}

static void test_pairs(void)
{
    uint32_t pairs = 0;

    for (const char *line = strstr(trace, "Q25NLS|cmp|"); line != NULL;
         line = strstr(line + 1, "Q25NLS|cmp|")) {
        char first[16];
        char second[16];
        char number[8];
        char what[64];

        host_expect("a pair", field(line, "a", first, sizeof(first)) &&
                                  field(line, "b", second, sizeof(second)));
        snprintf(what, sizeof(what), "\"%s\" against \"%s\"", first, second);
        field(line, "i", number, sizeof(number));
        host_expect_sign(what, compare(first, second, SORT_IGNORE_CASE), atoi(number));
        field(line, "c", number, sizeof(number));
        host_expect_sign(what, compare(first, second, 0), atoi(number));
        field(line, "is", number, sizeof(number));
        host_expect_sign(what, compare(first, second, SORT_IGNORE_CASE), atoi(number));
        pairs++;
    }
    host_expect_u32("pairs held", pairs, 28);
}

/* Everything but the controls and 1252's unassigned codes weighs something. */
static void test_bytes(void)
{
    static const uint8_t ignored[] = {0x7F, 0x80, 0x81, 0x8D, 0x8F, 0x90, 0x9D};

    for (uint32_t byte = 1; byte < 256; byte++) {
        char text[2] = {(char) byte, '\0'};
        bool expect_ignored = (byte < 0x20 && (byte < 0x09 || byte > 0x0D)) ||
                              memchr(ignored, (int) byte, sizeof(ignored)) != NULL;
        char what[32];

        snprintf(what, sizeof(what), "byte %02X", byte);
        host_expect_sign(what, compare(text, "", 0), expect_ignored ? 0 : 1);
    }
}

static void test_flags(void)
{
    host_expect_sign("accents count", compare("\xE9", "e", 0), 1);
    host_expect_sign("NORM_IGNORENONSPACE", compare("\xE9", "e", SORT_IGNORE_NONSPACE), 0);
    host_expect_sign("NORM_IGNORESYMBOLS", compare("a.b", "ab", SORT_IGNORE_SYMBOLS), 0);
    host_expect_sign("symbols count", compare("a.b", "ab", 0), -1);
    host_expect_sign("an earlier hyphen first", compare("c-oop", "co-op", 0), -1);
    host_expect_sign("SORT_STRINGSORT makes the hyphen a symbol",
                     compare("a-b", "ab", SORT_STRING_SORT), -1);
    host_expect_sign("a longer text after", compare("abc", "ab", 0), 1);
    host_expect_sign("equal", compare("Notepad", "Notepad", 0), 0);
    host_expect_sign("equal but for case", compare("Notepad", "NOTEPAD", SORT_IGNORE_CASE), 0);
}

static void test_unreadable(void)
{
    SortText readable = {read_memory, (void *) "abc", 3};
    SortText unreadable = {read_nothing, NULL, 3};
    SortText empty = {read_nothing, NULL, 0};

    host_expect("a text that cannot be read",
                sort_compare(&readable, &unreadable, 0) == SortUnreadable);
    host_expect("an empty one is never read", sort_compare(&empty, &empty, 0) == SortEqual);
}

/*
 * Q53GAME lcmap sortkey: "Abéz" needs 17 bytes, and the trace kept the first
 * eleven. The rest follows Windows' layout with acute as one non-plain
 * accent and capital A as the one non-plain case.
 */
static void test_key(void)
{
    static const uint8_t text[] = {'A', 'b', 0xE9, 'z'};
    static const uint8_t measured[] = {0x0E, 0x02, 0x0E, 0x09, 0x0E, 0x21,
                                       0x0E, 0xA9, 0x01, 0x02, 0x02};
    uint8_t key[SORT_KEY_MAX(4)];
    uint32_t length = sort_key(text, sizeof(text), key);

    host_expect_u32("Windows 95 needed 17 bytes", length, 17);
    host_expect("the bytes the trace kept", memcmp(key, measured, sizeof(measured)) == 0);
    host_expect_u32("the acute accent closes the accents", key[11], 0x0E);
    host_expect_u32("then a separator", key[12], 0x01);
    host_expect_u32("capital A's case", key[13], 0x12);
    host_expect_u32("ends in 00", key[16], 0x00);
}

void test_sort(void)
{
    host_expect("the Q25NLS trace can be read", load_trace());
    test_pairs();
    test_bytes();
    test_flags();
    test_unreadable();
    test_key();
}
