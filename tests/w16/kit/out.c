/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A program's lines, written to DOS handle 1 through DOS3CALL. The numbers
 * are spelled here with 16-bit operations only, since a 32-bit division
 * would pull in a C runtime helper and these programs link none.
 */
#include "kit.h"

#define LINE_SIZE 240

static char line[LINE_SIZE];
static int length;

static void put(char c)
{
    if (length < LINE_SIZE - 2) {
        line[length++] = c;
    }
}

static void put_text(LPCSTR text)
{
    while (*text != '\0') {
        put(*text++);
    }
}

static void put_key(const char *key)
{
    put('|');
    put_text(key);
    put('=');
}

static void put_hex_word(WORD value, int digits)
{
    static const char hex[] = "0123456789ABCDEF";

    while (digits > 0) {
        digits--;
        put(hex[(value >> (digits * 4)) & 15]);
    }
}

void w16_line(const char *tag)
{
    length = 0;
    put_text(w16_name);
    put(':');
    put_text(tag);
}

void w16_hex(const char *key, DWORD value, int digits)
{
    put_key(key);
    if (digits > 4) {
        put_hex_word(HIWORD(value), digits - 4);
        digits = 4;
    }
    put_hex_word(LOWORD(value), digits);
}

void w16_dec(const char *key, long value)
{
    static const DWORD powers[10] = {1000000000UL, 100000000UL, 10000000UL, 1000000UL, 100000UL,
                                     10000UL, 1000UL, 100UL, 10UL, 1UL};
    DWORD magnitude;
    int started = 0;
    int i;

    put_key(key);
    if (value < 0) {
        put('-');
        magnitude = (DWORD) -value;
    } else {
        magnitude = (DWORD) value;
    }
    for (i = 0; i < 10; i++) {
        char digit = '0';

        while (magnitude >= powers[i]) {
            magnitude -= powers[i];
            digit++;
        }
        if (digit != '0' || started || i == 9) {
            put(digit);
            started = 1;
        }
    }
}

void w16_text(const char *key, LPCSTR text)
{
    put_key(key);
    put_text(text);
}

void w16_flush(void)
{
    W16Regs block;

    line[length++] = '\r';
    line[length++] = '\n';
    block.ax = 0x4000;
    block.bx = 1;
    block.cx = (WORD) length;
    block.dx = (WORD) line;
    block.si = 0;
    block.di = 0;
    block.ds = w16_ds();
    block.es = 0;
    block.flags = 0;
    w16_dos(&block, W16_DOS3CALL);
    length = 0;
}
