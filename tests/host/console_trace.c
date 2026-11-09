/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "console_trace.h"

#include <stdio.h>
#include <string.h>

#include "host_test.h"

#define STRINGIFY_INNER(x) #x
#define STRINGIFY(x) STRINGIFY_INNER(x)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q57CON.TXT"

/* Q57CON.C's q57_chars shows at most this many characters of a row. */
#define SHOWN_CHARS 22U

static char trace[16384];
static bool loaded;

bool console_trace_load(void)
{
    if (loaded) {
        return true;
    }

    FILE *file = fopen(TRACE_PATH, "rb");

    if (file == NULL) {
        return false;
    }

    size_t length = fread(trace, 1, sizeof(trace) - 1, file);

    fclose(file);
    trace[length] = '\0';
    loaded = length != 0;

    return loaded;
}

/* The trace's line that starts with @p prefix, without its line end. */
static const char *trace_line(const char *prefix, char *out)
{
    size_t prefix_length = strlen(prefix);

    for (const char *line = trace; *line != '\0';) {
        const char *end = strchr(line, '\n');
        size_t length = end != NULL ? (size_t) (end - line) : strlen(line);

        if (length >= prefix_length && memcmp(line, prefix, prefix_length) == 0) {
            while (length > 0 && line[length - 1] == '\r') {
                length--;
            }
            if (length >= CONSOLE_TRACE_LINE) {
                return NULL;
            }
            memcpy(out, line, length);
            out[length] = '\0';

            return out;
        }
        if (end == NULL) {
            break;
        }
        line = end + 1;
    }

    return NULL;
}

void console_trace_expect(const char *what, const char *prefix, const char *made)
{
    char line[CONSOLE_TRACE_LINE];
    const char *found = trace_line(prefix, line);

    host_expect(what, found != NULL);
    if (found != NULL) {
        host_expect_string(what, made, found);
    }
}

uint32_t console_trace_crc32(uint32_t crc, const uint8_t *bytes, uint32_t count)
{
    crc = ~crc;
    for (uint32_t i = 0; i < count; i++) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc >> 1) ^ (0xEDB88320U & (0U - (crc & 1U)));
        }
    }

    return ~crc;
}

void console_trace_chars(const uint8_t *text, uint32_t count, char *out)
{
    uint32_t i;

    for (i = 0; i < count && i < SHOWN_CHARS; i++) {
        out[i] = (char) (text[i] < 32 ? '~' : text[i]);
    }
    out[i] = '\0';
    if (i == 0) {
        strcpy(out, "-");
    }
}

void console_trace_expect_row(const ConsoleScreen *screen, const char *tag, int32_t y,
                              uint32_t width)
{
    uint8_t text[128];
    uint16_t attrs[80];
    uint8_t attr_bytes[160];
    char shown[SHOWN_CHARS + 1];
    char prefix[64];
    char made[CONSOLE_TRACE_LINE];

    memset(text, 0, sizeof(text));
    memset(attrs, 0, sizeof(attrs));

    uint32_t count = console_screen_read_chars(screen, text, width, 0, y);
    uint32_t attr_count = console_screen_read_attrs(screen, attrs, width, 0, y);

    console_trace_chars(text, count, shown);
    for (uint32_t a = 0; a < attr_count; a++) {
        attr_bytes[2 * a] = (uint8_t) attrs[a];
        attr_bytes[2 * a + 1] = (uint8_t) (attrs[a] >> 8);
    }
    snprintf(prefix, sizeof(prefix), "Q57CON|row|t=%s|y=%d|", tag, (int) y);
    snprintf(made, sizeof(made), "Q57CON|row|t=%s|y=%d|n=%u|c=%s|a0=0x%08X|acrc=0x%08X|err=kept",
             tag, (int) y, (unsigned) count, shown, (unsigned) attrs[0],
             (unsigned) console_trace_crc32(0, attr_bytes, attr_count * 2U));
    console_trace_expect(tag, prefix, made);
}

void console_trace_expect_cursor(const ConsoleScreen *screen, const char *tag)
{
    char prefix[64];
    char made[CONSOLE_TRACE_LINE];

    snprintf(prefix, sizeof(prefix), "Q57CON|cursor|after=%s|", tag);
    snprintf(made, sizeof(made), "Q57CON|cursor|after=%s|at=%u,%u", tag,
             (unsigned) screen->cursor_x, (unsigned) screen->cursor_y);
    console_trace_expect(tag, prefix, made);
}
