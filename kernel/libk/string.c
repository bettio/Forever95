/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* STYLE EXCEPTION: strlen, strcmp and strncmp keep their standard names with
 * no module prefix, so that compiler-generated references and ordinary C code
 * resolve against this freestanding implementation.
 */

#include "libk.h"

static char fold_ascii_case(char ch)
{
    if (ch >= 'A' && ch <= 'Z') {
        return (char) (ch - 'A' + 'a');
    }

    return ch;
}

size_t strlen(const char *str)
{
    size_t len = 0;

    while (str[len] != '\0') {
        len++;
    }

    return len;
}

int strcmp(const char *a, const char *b)
{
    size_t i = 0;

    while (a[i] != '\0' && a[i] == b[i]) {
        i++;
    }

    return (int) (unsigned char) a[i] - (int) (unsigned char) b[i];
}

int strncmp(const char *a, const char *b, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (a[i] != b[i] || a[i] == '\0') {
            return (int) (unsigned char) a[i] - (int) (unsigned char) b[i];
        }
    }

    return 0;
}

int libk_strcasecmp(const char *a, const char *b)
{
    size_t i = 0;

    while (a[i] != '\0' && fold_ascii_case(a[i]) == fold_ascii_case(b[i])) {
        i++;
    }

    return (int) (unsigned char) fold_ascii_case(a[i]) -
           (int) (unsigned char) fold_ascii_case(b[i]);
}

void libk_u32_to_hex8(uint32_t value, char out[LIBK_HEX8_SIZE])
{
    static const char digits[] = "0123456789ABCDEF";

    for (size_t i = 0; i < 8; i++) {
        out[7 - i] = digits[value & 0xFU];
        value >>= 4;
    }
    out[8] = '\0';
}

void libk_u32_to_dec(uint32_t value, char out[LIBK_DEC32_SIZE])
{
    char reversed[LIBK_DEC32_SIZE];
    size_t len = 0;

    do {
        reversed[len] = (char) ('0' + (value % 10U));
        len++;
        value /= 10U;
    } while (value != 0);

    for (size_t i = 0; i < len; i++) {
        out[i] = reversed[len - 1 - i];
    }
    out[len] = '\0';
}
