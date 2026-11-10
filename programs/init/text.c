/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/* Init's lines, built without a C runtime; each stops short of INIT_LINE_SIZE. */

#include "init.h"

#define DECIMAL_DIGITS 10

DWORD text_append(char *line, DWORD length, const char *text)
{
    for (DWORD index = 0; text[index] != '\0' && length + 1 < INIT_LINE_SIZE; index++) {
        line[length] = text[index];
        length++;
    }
    line[length] = '\0';

    return length;
}

DWORD text_append_decimal(char *line, DWORD length, DWORD value)
{
    char digits[DECIMAL_DIGITS + 1];
    DWORD first = DECIMAL_DIGITS;

    digits[DECIMAL_DIGITS] = '\0';
    do {
        first--;
        digits[first] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);

    return text_append(line, length, &digits[first]);
}

void text_copy(char *out, const char *text, DWORD size)
{
    DWORD length = 0;

    while (text[length] != '\0' && length + 1 < size) {
        out[length] = text[length];
        length++;
    }
    out[length] = '\0';
}
