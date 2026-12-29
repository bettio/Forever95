/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "setup_ini.h"

#include <stdbool.h>
#include <stdint.h>

#include "setup_text.h"

static bool comment_or_blank(const char *text, SetupLine line)
{
    SetupSpan span = setup_text_trimmed(text, line.content);

    return span.start == span.end || text[span.start] == ';';
}

/* A section's header line, "[name]": its name, trimmed. */
static bool header(const char *text, SetupLine line, SetupSpan *name)
{
    SetupSpan span = setup_text_trimmed(text, line.content);
    uint32_t close = span.start;

    if (span.start == span.end || text[span.start] != '[') {
        return false;
    }
    while (close < span.end && text[close] != ']') {
        close++;
    }
    if (close == span.end) {
        return false;
    }
    name->start = span.start + 1;
    name->end = close;
    *name = setup_text_trimmed(text, *name);

    return true;
}

/* A key's line: the value after its '=', trimmed. */
static bool key_line(const char *text, SetupLine line, const char *key, SetupSpan *value)
{
    SetupSpan span = setup_text_trimmed(text, line.content);
    SetupSpan name = {span.start, span.start};

    if (comment_or_blank(text, line)) {
        return false;
    }
    while (name.end < span.end && text[name.end] != '=') {
        name.end++;
    }
    if (name.end == span.end || !setup_text_is(text, setup_text_trimmed(text, name), key)) {
        return false;
    }
    value->start = name.end + 1;
    value->end = span.end;
    *value = setup_text_trimmed(text, *value);

    return true;
}

/* Where a section's first line starts, past its header; false when there is no such section. */
static bool find_section(const char *text, uint32_t length, const char *section, uint32_t *first)
{
    uint32_t at = 0;

    while (at < length) {
        SetupLine line = setup_text_line(text, length, at);
        SetupSpan name;

        if (header(text, line, &name) && setup_text_is(text, name, section)) {
            *first = line.next;
            return true;
        }
        at = line.next;
    }

    return false;
}

bool setup_ini_get(const char *text, uint32_t length, const char *section, const char *key,
                   char *value, uint32_t size)
{
    uint32_t at;

    if (!find_section(text, length, section, &at)) {
        return false;
    }
    while (at < length) {
        SetupLine line = setup_text_line(text, length, at);
        SetupSpan name;
        SetupSpan found;

        if (header(text, line, &name)) {
            return false;
        }
        if (key_line(text, line, key, &found)) {
            return setup_text_copy(text, found, value, size);
        }
        at = line.next;
    }

    return false;
}

static void put_key(SetupOutput *output, const char *key, const char *value, const char *eol)
{
    setup_text_put_string(output, key);
    setup_text_put_string(output, "=");
    setup_text_put_string(output, value);
    setup_text_put_string(output, eol);
}

setup_ini_result_t setup_ini_set(const char *text, uint32_t length, const char *section,
                                 const char *key, const char *value, char *out, uint32_t out_size,
                                 uint32_t *out_length)
{
    SetupOutput output = {out, out_size, 0, false};
    const char *eol = setup_text_line_end(text, length);
    uint32_t at;

    if (find_section(text, length, section, &at)) {
        /* With no line of its own, a key goes straight after its section's header. */
        uint32_t insert = at;
        bool ended = at == 0 || text[at - 1] == '\n';

        while (at < length) {
            SetupLine line = setup_text_line(text, length, at);
            SetupSpan name;
            SetupSpan found;

            if (header(text, line, &name)) {
                break;
            }
            if (key_line(text, line, key, &found)) {
                setup_text_put(&output, text, found.start);
                setup_text_put_string(&output, value);
                setup_text_put(&output, text + found.end, length - found.end);
                *out_length = output.length;
                return output.overrun ? SetupIniTooLong : SetupIniOk;
            }
            /* A key added goes after the section's last line that is not blank, a comment's too. */
            SetupSpan content = setup_text_trimmed(text, line.content);

            if (content.start < content.end) {
                insert = line.next;
                ended = line.next > line.content.end;
            }
            at = line.next;
        }
        setup_text_put(&output, text, insert);
        if (!ended) {
            setup_text_put_string(&output, eol);
        }
        put_key(&output, key, value, eol);
        setup_text_put(&output, text + insert, length - insert);
    } else {
        setup_text_put(&output, text, length);
        if (length > 0 && text[length - 1] != '\n') {
            setup_text_put_string(&output, eol);
        }
        setup_text_put_string(&output, "[");
        setup_text_put_string(&output, section);
        setup_text_put_string(&output, "]");
        setup_text_put_string(&output, eol);
        put_key(&output, key, value, eol);
    }
    *out_length = output.length;

    return output.overrun ? SetupIniTooLong : SetupIniOk;
}

setup_ini_result_t setup_ini_to_add(const char *text, uint32_t length, const char *section,
                                    const char *ours, uint32_t ours_length, char *out,
                                    uint32_t out_size, uint32_t *out_length)
{
    SetupOutput output = {out, out_size, 0, false};
    const char *eol = setup_text_line_end(text, length);
    bool inside = false;
    uint32_t at = 0;

    if (find_section(text, length, section, &at)) {
        *out_length = 0;
        return SetupIniOk;
    }
    if (length > 0) {
        setup_text_put_string(&output, text[length - 1] != '\n' ? eol : "");
        setup_text_put_string(&output, eol);
    }
    for (at = 0; at < ours_length;) {
        SetupLine line = setup_text_line(ours, ours_length, at);
        SetupSpan name;

        if (header(ours, line, &name)) {
            inside = setup_text_is(ours, name, section);
        }
        if (inside) {
            setup_text_put(&output, ours + at, line.next - at);
        }
        at = line.next;
    }
    *out_length = output.length;

    return output.overrun ? SetupIniTooLong : SetupIniOk;
}

setup_ini_result_t setup_ini_line(const char *text, uint32_t length, const char *section,
                                  uint32_t *cursor, char *line_out, uint32_t size)
{
    uint32_t at = *cursor;

    if (at == 0 && !find_section(text, length, section, &at)) {
        return SetupIniEnd;
    }
    while (at < length) {
        SetupLine line = setup_text_line(text, length, at);
        SetupSpan name;

        if (header(text, line, &name)) {
            break;
        }
        at = line.next;
        if (!comment_or_blank(text, line)) {
            *cursor = at;
            return setup_text_copy(text, setup_text_trimmed(text, line.content), line_out, size)
                       ? SetupIniOk
                       : SetupIniTooLong;
        }
    }
    *cursor = length;

    return SetupIniEnd;
}

bool setup_ini_has_line(const char *text, uint32_t length, const char *section, const char *wanted)
{
    uint32_t at = 0;

    if (!find_section(text, length, section, &at)) {
        return false;
    }
    while (at < length) {
        SetupLine line = setup_text_line(text, length, at);
        SetupSpan name;

        if (header(text, line, &name)) {
            break;
        }
        if (setup_text_is(text, setup_text_trimmed(text, line.content), wanted)) {
            return true;
        }
        at = line.next;
    }

    return false;
}
