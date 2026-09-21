/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime, so it copies bytes by hand rather than
 * calling memcpy, and formats numbers itself rather than calling the CRT.
 */

#include "RAWTEST.H"

#define RAWTEST_CAP 1024

static char rawtest_line[RAWTEST_CAP];
static DWORD rawtest_len;
static DWORD rawtest_checks;
static int rawtest_failed;
static int rawtest_overflow;
static int rawtest_skipped;
static const char *rawtest_reason;

static void rawtest_putc(char value)
{
    if (rawtest_len >= RAWTEST_CAP) {
        rawtest_overflow = 1;
        return;
    }
    rawtest_line[rawtest_len] = value;
    rawtest_len++;
}

static void rawtest_puts(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        rawtest_putc(text[index]);
    }
}

static void rawtest_put_u32(DWORD value)
{
    char digits[10];
    int count = 0;

    if (value == 0) {
        rawtest_putc('0');
        return;
    }
    while (value != 0) {
        digits[count] = (char) ('0' + (value % 10));
        value /= 10;
        count++;
    }
    while (count > 0) {
        count--;
        rawtest_putc(digits[count]);
    }
}

static void rawtest_put_hex(DWORD value)
{
    static const char table[] = "0123456789ABCDEF";
    int shift;

    rawtest_puts("0x");
    for (shift = 28; shift >= 0; shift -= 4) {
        rawtest_putc(table[(value >> shift) & 0xF]);
    }
}

void rawtest_begin(const char *id)
{
    rawtest_len = 0;
    rawtest_checks = 0;
    rawtest_failed = 0;
    rawtest_overflow = 0;
    rawtest_skipped = 0;
    rawtest_reason = 0;
    rawtest_puts("W95T|");
    rawtest_puts(id);
}

void rawtest_check(int condition, const char *label)
{
    rawtest_checks++;
    if (!condition && !rawtest_failed) {
        rawtest_failed = (int) rawtest_checks;
        rawtest_reason = label;
    }
}

void rawtest_check_u32(DWORD actual, DWORD expected, const char *label)
{
    rawtest_check(actual == expected, label);
}

void rawtest_note_u32(const char *key, DWORD value)
{
    rawtest_putc('|');
    rawtest_puts(key);
    rawtest_putc('=');
    rawtest_put_u32(value);
}

void rawtest_note_hex(const char *key, DWORD value)
{
    rawtest_putc('|');
    rawtest_puts(key);
    rawtest_putc('=');
    rawtest_put_hex(value);
}

void rawtest_note_str(const char *key, const char *value)
{
    rawtest_putc('|');
    rawtest_puts(key);
    rawtest_putc('=');
    rawtest_puts(value);
}

static void rawtest_emit(DWORD status)
{
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    char final[RAWTEST_CAP + 64];
    DWORD flen = 0;
    DWORD index;
    DWORD written;
    const char *verdict;

    if (rawtest_overflow) {
        status = 3;
    }
    if (status == 0) {
        verdict = "|PASS";
    } else if (status == 2) {
        verdict = "|SKIP";
    } else {
        verdict = "|FAIL";
    }
    /* rawtest_line holds "W95T|<id>" then the notes. Splice the verdict in
     * right after the id, which ends at the first '|' beyond the "W95T|". */
    {
        DWORD split = 5; /* past "W95T|" */

        while (split < rawtest_len && rawtest_line[split] != '|') {
            split++;
        }
        for (index = 0; index < split; index++) {
            final[flen++] = rawtest_line[index];
        }
        for (index = 0; verdict[index] != '\0'; index++) {
            final[flen++] = verdict[index];
        }
        if (status == 1) {
            const char *tag = "|check=";
            char num[10];
            int nc = 0;
            DWORD value = (DWORD) rawtest_failed;

            for (index = 0; tag[index] != '\0'; index++) {
                final[flen++] = tag[index];
            }
            if (value == 0) {
                final[flen++] = '0';
            }
            while (value != 0) {
                num[nc++] = (char) ('0' + (value % 10));
                value /= 10;
            }
            while (nc > 0) {
                nc--;
                final[flen++] = num[nc];
            }
            if (rawtest_reason != 0) {
                const char *rtag = "|reason=";

                for (index = 0; rtag[index] != '\0'; index++) {
                    final[flen++] = rtag[index];
                }
                for (index = 0; rawtest_reason[index] != '\0'; index++) {
                    final[flen++] = rawtest_reason[index];
                }
            }
        }
        for (index = split; index < rawtest_len; index++) {
            final[flen++] = rawtest_line[index];
        }
    }
    final[flen++] = '\r';
    final[flen++] = '\n';
    WriteFile(out, final, flen, &written, NULL);
    ExitProcess(status);
}

void rawtest_finish(void)
{
    if (rawtest_skipped) {
        rawtest_emit(2);
    } else if (rawtest_failed) {
        rawtest_emit(1);
    } else {
        rawtest_emit(0);
    }
}

void rawtest_skip(const char *reason)
{
    rawtest_skipped = 1;
    rawtest_note_str("skip", reason);
    rawtest_emit(2);
}
