/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "setup_text.h"

uint32_t setup_text_length(const char *text)
{
    uint32_t length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

bool setup_text_blank(char c)
{
    return c == ' ' || c == '\t';
}

char setup_text_small(char c)
{
    return c >= 'A' && c <= 'Z' ? (char) (c - 'A' + 'a') : c;
}

SetupLine setup_text_line(const char *text, uint32_t length, uint32_t at)
{
    SetupLine line = {{at, at}, at};

    while (line.content.end < length && text[line.content.end] != '\n') {
        line.content.end++;
    }
    line.next = line.content.end < length ? line.content.end + 1 : length;
    if (line.content.end > line.content.start && text[line.content.end - 1] == '\r') {
        line.content.end--;
    }

    return line;
}

SetupSpan setup_text_trimmed(const char *text, SetupSpan span)
{
    while (span.start < span.end && setup_text_blank(text[span.start])) {
        span.start++;
    }
    while (span.end > span.start && setup_text_blank(text[span.end - 1])) {
        span.end--;
    }

    return span;
}

bool setup_text_is(const char *text, SetupSpan span, const char *name)
{
    uint32_t at = span.start;

    while (*name != '\0') {
        if (at == span.end || setup_text_small(text[at]) != setup_text_small(*name)) {
            return false;
        }
        at++;
        name++;
    }

    return at == span.end;
}

bool setup_text_same(const char *first, const char *second)
{
    while (*first != '\0' && setup_text_small(*first) == setup_text_small(*second)) {
        first++;
        second++;
    }

    return setup_text_small(*first) == setup_text_small(*second);
}

bool setup_text_copy(const char *text, SetupSpan span, char *out, uint32_t size)
{
    if (span.end - span.start + 1 > size) {
        return false;
    }
    for (uint32_t i = span.start; i < span.end; i++) {
        out[i - span.start] = text[i];
    }
    out[span.end - span.start] = '\0';

    return true;
}

const char *setup_text_line_end(const char *text, uint32_t length)
{
    for (uint32_t i = 0; i < length; i++) {
        if (text[i] == '\n') {
            return i > 0 && text[i - 1] == '\r' ? "\r\n" : "\n";
        }
    }

    return "\r\n";
}

void setup_text_put(SetupOutput *output, const char *text, uint32_t length)
{
    if (output->overrun || length > output->size - output->length) {
        output->overrun = true;
        return;
    }
    for (uint32_t i = 0; i < length; i++) {
        output->out[output->length + i] = text[i];
    }
    output->length += length;
}

void setup_text_put_string(SetupOutput *output, const char *text)
{
    setup_text_put(output, text, setup_text_length(text));
}

void setup_text_bar(char *out, uint32_t width, uint32_t done, uint32_t total)
{
    uint32_t filled = width;
    uint32_t percent = 100;
    uint32_t at = 0;

    if (total == 0) {
        filled = 0;
        percent = 0;
    } else if (done < total) {
        /* Both halves within 16 bits first, so that no product passes 32 bits. */
        while (total > 0xFFFFU) {
            total >>= 1;
            done >>= 1;
        }
        filled = width * done / total;
        percent = 100 * done / total;
    }
    for (uint32_t i = 0; i < width; i++) {
        out[at++] = i < filled ? SETUP_TEXT_BAR_DONE : SETUP_TEXT_BAR_TO_GO;
    }
    out[at++] = ' ';
    out[at++] = ' ';
    out[at++] = percent >= 100 ? '1' : ' ';
    out[at++] = percent >= 10 ? (char) ('0' + percent / 10 % 10) : ' ';
    out[at++] = (char) ('0' + percent % 10);
    out[at++] = '%';
    out[at] = '\0';
}
