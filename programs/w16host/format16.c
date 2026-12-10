/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * USER's wsprintf and wvsprintf for 16-bit programs: the arguments are read
 * as the format says, a word for each number, a doubleword with 'l', a far
 * pointer for %s, and the text, at most 1,024 bytes as Windows' own, written
 * to the program's buffer.
 */

#include "w16_handlers.h"

#include "dos_calls.h"

#define OUTPUT_MAX 1024U
#define NUMBER_SIZE 12U

typedef struct
{
    W16Host *host;
    /* The arguments: a far pointer walked a word at a time. */
    uint32_t at;
    char text[OUTPUT_MAX + 1U];
    uint32_t length;
} Format;

static uint16_t next_word(Format *format)
{
    uint16_t value = 0;

    (void) cpu_read16(format->host->vm, (uint16_t) (format->at >> 16), format->at & 0xFFFFU,
                      &value);
    format->at += 2U;

    return value;
}

static void put(Format *format, char c)
{
    if (format->length < OUTPUT_MAX) {
        format->text[format->length++] = c;
    }
}

static void put_field(Format *format, const char *text, uint32_t length, uint32_t width, bool left,
                      char pad)
{
    for (uint32_t at = length; !left && at < width; at++) {
        put(format, pad);
    }
    for (uint32_t at = 0; at < length; at++) {
        put(format, text[at]);
    }
    for (uint32_t at = length; left && at < width; at++) {
        put(format, ' ');
    }
}

/* One conversion, from its '%' to its letter; @p spec past the '%'. */
static const char *convert(Format *format, const char *spec)
{
    bool left = false;
    bool prefix = false;
    char pad = ' ';
    uint32_t width = 0;
    uint32_t precision = 0xFFFFFFFFU;
    bool wide = false;
    char digits[NUMBER_SIZE];
    uint32_t count = 0;

    for (; *spec == '-' || *spec == '#' || *spec == '0'; spec++) {
        left = left || *spec == '-';
        prefix = prefix || *spec == '#';
        pad = *spec == '0' ? '0' : pad;
    }
    for (; *spec >= '0' && *spec <= '9'; spec++) {
        width = width * 10U + (uint32_t) (*spec - '0');
    }
    if (*spec == '.') {
        precision = 0;
        for (spec++; *spec >= '0' && *spec <= '9'; spec++) {
            precision = precision * 10U + (uint32_t) (*spec - '0');
        }
    }
    if (*spec == 'l' || *spec == 'L') {
        wide = true;
        spec++;
    }
    switch (*spec) {
    case 'd':
    case 'i':
    case 'u':
    case 'x':
    case 'X': {
        uint32_t value = next_word(format);
        bool negative = false;
        uint32_t base = *spec == 'x' || *spec == 'X' ? 16U : 10U;
        const char *hex = *spec == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
        char out[NUMBER_SIZE + 2U];
        uint32_t length = 0;

        if (wide) {
            value |= (uint32_t) next_word(format) << 16;
        }
        if ((*spec == 'd' || *spec == 'i') &&
            (wide ? (value & 0x80000000UL) != 0 : (value & 0x8000U) != 0)) {
            negative = true;
            value = wide ? (uint32_t) (-(int32_t) value) : (uint32_t) (0x10000U - value);
        }
        do {
            digits[count++] = hex[value % base];
            value /= base;
        } while (value != 0 && count < NUMBER_SIZE);
        if (negative) {
            out[length++] = '-';
        } else if (prefix && base == 16U) {
            out[length++] = '0';
            out[length++] = *spec;
        }
        while (count != 0) {
            out[length++] = digits[--count];
        }
        put_field(format, out, length, width, left, negative || prefix ? ' ' : pad);
        break;
    }
    case 'c': {
        char c = (char) (next_word(format) & 0xFFU);

        put_field(format, &c, 1, width, left, ' ');
        break;
    }
    case 's': {
        uint32_t far = next_word(format);
        uint32_t length = 0;
        const char *text;

        far |= (uint32_t) next_word(format) << 16;
        text = cpu_string_at(format->host->vm, (uint16_t) (far >> 16), far & 0xFFFFU, &length);
        if (text == NULL) {
            text = "";
            length = 0;
        }
        put_field(format, text, length < precision ? length : precision, width, left, ' ');
        break;
    }
    case '\0':
        return spec;
    default:
        put(format, *spec);
        break;
    }

    return spec + 1;
}

/* @p fmt with the arguments at @p arguments, written at @p out; its length. */
static uint16_t print(W16Host *host, uint32_t out, uint32_t fmt, uint32_t arguments)
{
    static Format format;
    uint32_t length = 0;
    const char *spec = cpu_string_at(host->vm, (uint16_t) (fmt >> 16), fmt & 0xFFFFU, &length);

    format.host = host;
    format.at = arguments;
    format.length = 0;
    while (spec != NULL && *spec != '\0') {
        if (*spec != '%') {
            put(&format, *spec++);
        } else if (spec[1] == '%') {
            put(&format, '%');
            spec += 2;
        } else {
            spec = convert(&format, spec + 1);
        }
    }
    format.text[format.length] = '\0';
    (void) cpu_write(host->vm, (uint16_t) (out >> 16), out & 0xFFFFU, format.text,
                     format.length + 1U);

    return (uint16_t) format.length;
}

/* _wsprintf(lpOut, lpFmt, ...): cdecl, its arguments after the two pointers. */
cpu_next_t u16_wsprintf(W16Host *host, GuestRegs *regs)
{
    uint32_t arguments = ((uint32_t) regs->ss << 16) | ((regs->esp + 4U + 8U) & 0xFFFFU);

    w16_set_ax(regs, print(host, w16_arg32(host, regs, 0), w16_arg32(host, regs, 4), arguments));

    return CpuGoOn;
}

/* wvsprintf(lpOutput, lpFormat, lpArgList): Pascal. */
cpu_next_t u16_wvsprintf(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, print(host, w16_arg32(host, regs, 8), w16_arg32(host, regs, 4),
                           w16_arg32(host, regs, 0)));

    return CpuGoOn;
}
