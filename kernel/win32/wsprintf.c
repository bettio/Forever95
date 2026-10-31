/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "wsprintf.h"

#include <stddef.h>

#include "codepage.h"

/* The largest width or precision read; more could never fit anyway. */
#define WSPRINTF_NUMBER_LIMIT 0xFFFFU
#define WSPRINTF_CODE_PAGE 1252U

typedef struct Output
{
    char *out;
    uint32_t length;
} Output;

typedef struct Spec
{
    bool left;
    bool prefix;
    bool zero;
    bool has_precision;
    uint32_t width;
    uint32_t precision;
    char size;
    char type;
} Spec;

typedef struct Reader
{
    const WsprintfSource *source;
    uint32_t at;
} Reader;

static uint32_t room(const Output *output)
{
    return WSPRINTF_LIMIT - output->length;
}

static void put(Output *output, char value)
{
    if (output->length < WSPRINTF_LIMIT) {
        output->out[output->length++] = value;
    }
}

static void put_repeated(Output *output, char value, uint32_t count)
{
    while (count-- != 0 && output->length < WSPRINTF_LIMIT) {
        put(output, value);
    }
}

/* The format's next byte, or NUL at its end or where it stops being readable. */
static char peek(const Reader *reader)
{
    uint8_t byte;

    if (!reader->source->byte_at(reader->source->context, reader->at, &byte)) {
        return '\0';
    }

    return (char) byte;
}

static uint32_t read_number(Reader *reader)
{
    uint32_t value = 0;

    for (char digit = peek(reader); digit >= '0' && digit <= '9'; digit = peek(reader)) {
        value = value * 10U + (uint32_t) (digit - '0');
        if (value > WSPRINTF_NUMBER_LIMIT) {
            value = WSPRINTF_NUMBER_LIMIT;
        }
        reader->at++;
    }

    return value;
}

static void read_spec(Reader *reader, Spec *spec)
{
    spec->left = spec->prefix = spec->zero = spec->has_precision = false;
    spec->precision = 0;
    spec->size = '\0';

    for (;;) {
        char flag = peek(reader);

        if (flag == '-') {
            spec->left = true;
        } else if (flag == '#') {
            spec->prefix = true;
        } else if (flag == '0') {
            spec->zero = true;
        } else {
            break;
        }
        reader->at++;
    }
    spec->width = read_number(reader);
    if (peek(reader) == '.') {
        reader->at++;
        spec->has_precision = true;
        spec->precision = read_number(reader);
    }
    if (peek(reader) == 'l' || peek(reader) == 'h') {
        spec->size = peek(reader);
        reader->at++;
    }
    spec->type = peek(reader);
    if (spec->type != '\0') {
        reader->at++;
    }
}

/*
 * A right-aligned field wider than the room left comes out left-aligned
 * instead: Windows 95 wrote "%1100d" of 1 as the digit and then spaces up to
 * its 1024 (Q25NLS big, PROVISIONAL: the one case measured).
 */
static bool aligned_left(const Output *output, const Spec *spec)
{
    return spec->left || spec->width > room(output);
}

static void put_number(Output *output, const Spec *spec, uint32_t magnitude, bool negative)
{
    bool hex = spec->type == 'x' || spec->type == 'X';
    const char *digit_set = spec->type == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
    const char *prefix = spec->prefix && hex ? (spec->type == 'X' ? "0X" : "0x") : "";
    uint32_t base = hex ? 16U : 10U;
    char digits[12];
    uint32_t count = 0;

    /* At least one digit: Windows 95 wrote "%.0d" of 0 as 0. */
    do {
        digits[count++] = digit_set[magnitude % base];
        magnitude /= base;
    } while (magnitude != 0);

    uint32_t zeros = spec->has_precision && spec->precision > count ? spec->precision - count : 0;
    uint32_t lead = negative ? 1U : (prefix[0] != '\0' ? 2U : 0U);
    uint32_t body = lead + zeros + count;
    uint32_t pad = spec->width > body ? spec->width - body : 0;
    bool left = aligned_left(output, spec);

    if (!left && spec->zero) {
        zeros += pad;
        pad = 0;
    }
    if (!left) {
        put_repeated(output, ' ', pad);
    }
    if (negative) {
        put(output, '-');
    } else {
        for (; *prefix != '\0'; prefix++) {
            put(output, *prefix);
        }
    }
    put_repeated(output, '0', zeros);
    while (count != 0) {
        put(output, digits[--count]);
    }
    if (left) {
        put_repeated(output, ' ', pad);
    }
}

/* A string's character at a position, 1252, with NUL at its end or where it stops being readable.
 */
static char string_char(const WsprintfSource *source, uint32_t address, uint32_t index, bool wide)
{
    if (!wide) {
        uint8_t byte;

        return source->byte_at(source->context, address + index, &byte) ? (char) byte : '\0';
    }

    uint8_t low;
    uint8_t high;
    uint8_t narrow;

    if (!source->byte_at(source->context, address + index * 2U, &low) ||
        !source->byte_at(source->context, address + index * 2U + 1U, &high)) {
        return '\0';
    }

    uint16_t unit = (uint16_t) (low | (high << 8));

    if (unit == 0) {
        return '\0';
    }

    return codepage_from_unicode(WSPRINTF_CODE_PAGE, unit, &narrow) ? (char) narrow : '?';
}

static void put_string(Output *output, const WsprintfSource *source, const Spec *spec,
                       uint32_t address, bool wide)
{
    static const char null_text[] = "(null)";
    uint32_t limit = spec->has_precision ? spec->precision : WSPRINTF_LIMIT;
    uint32_t length = 0;

    if (limit > room(output)) {
        limit = room(output);
    }

    /* What a NULL string prints was not measured (PROVISIONAL). */
    while (length < limit && (address == 0 ? null_text[length]
                                           : string_char(source, address, length, wide)) != '\0') {
        length++;
    }

    uint32_t pad = spec->width > length ? spec->width - length : 0;
    bool left = aligned_left(output, spec);

    if (!left) {
        put_repeated(output, ' ', pad);
    }
    for (uint32_t index = 0; index < length; index++) {
        put(output, address == 0 ? null_text[index] : string_char(source, address, index, wide));
    }
    if (left) {
        put_repeated(output, ' ', pad);
    }
}

/* A character is a field one wide; NUL is written and counted, as Windows 95 did. */
static void put_character(Output *output, const Spec *spec, uint32_t value, bool wide)
{
    uint32_t pad = spec->width > 1 ? spec->width - 1 : 0;
    bool left = aligned_left(output, spec);
    uint8_t narrow = (uint8_t) value;

    if (wide && !codepage_from_unicode(WSPRINTF_CODE_PAGE, (uint16_t) value, &narrow)) {
        narrow = '?';
    }
    if (!left) {
        put_repeated(output, ' ', pad);
    }
    put(output, (char) narrow);
    if (left) {
        put_repeated(output, ' ', pad);
    }
}

/* s and c are narrow, S and C wide, and l or h before either says so instead. */
static bool is_wide(const Spec *spec)
{
    if (spec->size == 'l') {
        return true;
    }
    if (spec->size == 'h') {
        return false;
    }

    return spec->type == 'S' || spec->type == 'C';
}

bool wsprintf_format(const WsprintfSource *source, uint32_t format, char *out, uint32_t *length_out)
{
    Output output = {out, 0};
    Reader reader = {source, format};
    uint32_t next_argument = 0;

    while (output.length < WSPRINTF_LIMIT) {
        char value = peek(&reader);
        uint32_t argument;
        Spec spec;

        if (value == '\0') {
            break;
        }
        reader.at++;
        if (value != '%') {
            put(&output, value);
            continue;
        }
        if (peek(&reader) == '%') {
            reader.at++;
            put(&output, '%');
            continue;
        }

        read_spec(&reader, &spec);
        switch (spec.type) {
        case '\0':
            break;

        case 'd':
        case 'i':
        case 'u':
        case 'x':
        case 'X':
        case 'c':
        case 'C':
        case 's':
        case 'S':
            if (!source->argument(source->context, next_argument++, &argument)) {
                return false;
            }
            if (spec.type == 'd' || spec.type == 'i') {
                bool negative = (int32_t) argument < 0;

                put_number(&output, &spec, negative ? 0U - argument : argument, negative);
            } else if (spec.type == 'c' || spec.type == 'C') {
                put_character(&output, &spec, argument, is_wide(&spec));
            } else if (spec.type == 's' || spec.type == 'S') {
                put_string(&output, source, &spec, argument, is_wide(&spec));
            } else {
                put_number(&output, &spec, argument, false);
            }
            break;

        default:
            put(&output, spec.type);
            break;
        }
        if (spec.type == '\0') {
            break;
        }
    }

    out[output.length] = '\0';
    *length_out = output.length;

    return true;
}
