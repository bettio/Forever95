/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * wvsprintfA's formatting, held to every wsprintfA call Q25NLS made on
 * Windows 95: the formats and arguments are Q25NLS's own, and the answers
 * and texts are read from its trace. Then the edges the trace does not show:
 * an argument that cannot be read, a format that stops being readable, and
 * a NULL string.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wsprintf.h"

#define STRINGIFY_VALUE(value) #value
#define STRINGIFY(value) STRINGIFY_VALUE(value)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q25NLS.TXT"

/* Where the fake program's memory starts, so that no string is at 0. */
#define MEMORY_BASE 0x10000U
#define MEMORY_SIZE 4096U

typedef struct
{
    const char *name;
    const char *format;
    uint32_t arguments[5];
} FormatCase;

static char trace[32768];
static uint8_t memory[MEMORY_SIZE];
static uint32_t memory_used;
static uint32_t argument_slots[8];
static uint32_t readable_arguments;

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

/* Puts bytes into the fake memory and gives their address. */
static uint32_t place(const void *bytes, uint32_t size)
{
    uint32_t address = MEMORY_BASE + memory_used;

    memcpy(&memory[memory_used], bytes, size);
    memory_used += size;

    return address;
}

static uint32_t place_text(const char *text)
{
    return place(text, (uint32_t) strlen(text) + 1);
}

static bool read_argument(void *context, uint32_t index, uint32_t *value_out)
{
    (void) context;
    if (index >= readable_arguments) {
        return false;
    }
    *value_out = argument_slots[index];

    return true;
}

static bool read_byte(void *context, uint32_t address, uint8_t *byte_out)
{
    (void) context;
    if (address < MEMORY_BASE || address >= MEMORY_BASE + memory_used) {
        return false;
    }
    *byte_out = memory[address - MEMORY_BASE];

    return true;
}

static const WsprintfSource source = {read_argument, read_byte, NULL};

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

/* v0 to v2 joined, with Q25NLS's ~XX escapes undone. */
static void value_of(const char *line, char *out, size_t size)
{
    static const char *const keys[] = {"v0", "v1", "v2"};
    char joined[128] = "";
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

static void run_case(const FormatCase *item)
{
    char prefix[48];
    char expected[128];
    char out[WSPRINTF_LIMIT + 1];
    char shown[73];
    uint32_t length = 0;
    const char *line;

    snprintf(prefix, sizeof(prefix), "Q25NLS|fmt|n=%s|", item->name);
    line = strstr(trace, prefix);
    host_expect(prefix, line != NULL);
    if (line == NULL) {
        return;
    }

    memcpy(argument_slots, item->arguments, sizeof(item->arguments));
    readable_arguments = 5;
    host_expect(prefix, wsprintf_format(&source, place_text(item->format), out, &length));
    host_expect_u32(prefix, length, (uint32_t) strtoul(strstr(line, "|r=") + 3, NULL, 10));

    /* Q25NLS printed at most 72 characters, up to the first NUL. */
    size_t shown_length = 0;

    while (shown_length < sizeof(shown) - 1 && out[shown_length] != '\0') {
        shown_length++;
    }

    memcpy(shown, out, shown_length);
    shown[shown_length] = '\0';
    value_of(line, expected, sizeof(expected));
    host_expect_string(prefix, shown, expected);
}

static void test_trace_cases(void)
{
    static const uint16_t wide[] = {'w', 'i', 'd', 'e', 0};
    uint32_t abc = place_text("abc");
    uint32_t wide_text = place(wide, sizeof(wide));
    uint32_t narrow = place_text("narrow");
    FormatCase cases[] = {
        {"dIU", "%d|%i|%u", {(uint32_t) -5, (uint32_t) -5, (uint32_t) -5}},
        {"hex", "%x|%X|%lx|%lX", {255, 255, 0xDEADBEEFU, 0xDEADBEEFU}},
        {"char", "%c|%c|%c", {'A', 0x141, 0}},
        {"str", "%s|%.2s|%5s|%-5s|%5.1s", {abc, abc, abc, abc, abc}},
        {"width", "%5d|%-5d|%05d|%-05d|%5u", {42, 42, 42, 42, 42}},
        {"zero_neg", "%05d|%5d|%.3d|%.0d|", {(uint32_t) -42, (uint32_t) -42, 7, 0}},
        {"alt", "%#x|%#X|%#d", {255, 255, 3}},
        {"long", "%ld|%lu|%li|%hd|%hu", {0xFFFFFFFFU, 4294967295U, (uint32_t) -2, 70000, 70000}},
        {"percent", "100%%|%|", {0}},
        {"unknown", "%e|%p|%o|%q", {1, 2, 3, 4}},
        {"flags", "%+d|% d|%*d", {5, 5, 3, 7}},
        {"wide", "%S|%ls|%hs", {wide_text, wide_text, narrow}},
        {"big", "%1100d", {1}},
    };

    for (size_t index = 0; index < sizeof(cases) / sizeof(cases[0]); index++) {
        run_case(&cases[index]);
    }
}

static void test_edges(void)
{
    char out[WSPRINTF_LIMIT + 1];
    uint32_t length = 0;
    uint32_t format = place_text("%d %d");
    uint32_t cut = MEMORY_BASE + memory_used;

    /* A list one argument short. */
    argument_slots[0] = 7;
    readable_arguments = 1;
    host_expect("an argument that cannot be read", !wsprintf_format(&source, format, out, &length));

    /* A format whose last bytes nobody can read ends there. */
    memcpy(&memory[memory_used], "ab%", 3);
    memory_used += 3;
    host_expect("a format that stops being readable", wsprintf_format(&source, cut, out, &length));
    host_expect_string("what was read", out, "ab");

    argument_slots[0] = 0;
    readable_arguments = 1;
    host_expect("a NULL string", wsprintf_format(&source, place_text("[%s]"), out, &length));
    host_expect_string("a NULL string", out, "[(null)]");

    argument_slots[0] = 1;
    argument_slots[1] = 2;
    readable_arguments = 2;
    host_expect("the arguments in order", wsprintf_format(&source, format, out, &length));
    host_expect_string("the arguments in order", out, "1 2");
}

void test_wsprintf(void)
{
    memory_used = 0;
    host_expect("the Q25NLS trace can be read", load_trace());
    test_trace_cases();
    test_edges();
}
