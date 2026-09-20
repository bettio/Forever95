/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is Windows program code, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What the self-checking fixtures share. Everything here is static and defined
 * in the including translation unit: there is no C runtime to link against, so a
 * fixture that called memcmp or strlen would fail to link, or worse, would have
 * the compiler emit a call to something that is not there.
 */

#ifndef APP_SUPPORT_H
#define APP_SUPPORT_H

__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define STD_INPUT_HANDLE ((unsigned long) -10)
#define STD_OUTPUT_HANDLE ((unsigned long) -11)
#define STD_ERROR_HANDLE ((unsigned long) -12)

/*
 * The program's own stack pointer, read either side of a call. A Win32 entry
 * point that removed the wrong number of argument bytes displaces this by the
 * difference, and nothing else a program can observe would say so.
 */
static unsigned long app_stack_pointer(void)
{
    unsigned long esp;

    __asm__ __volatile__("movl %%esp, %0" : "=r"(esp));

    return esp;
}

static unsigned long app_strlen(const char *text)
{
    unsigned long length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

static int app_bytes_equal(const void *a, const void *b, unsigned long count)
{
    const unsigned char *left = (const unsigned char *) a;
    const unsigned char *right = (const unsigned char *) b;

    for (unsigned long index = 0; index < count; index++) {
        if (left[index] != right[index]) {
            return 0;
        }
    }

    return 1;
}

static int app_text_equal(const char *actual, const char *expected)
{
    unsigned long length = app_strlen(expected);

    return app_strlen(actual) == length && app_bytes_equal(actual, expected, length);
}

static void app_fill(void *at, unsigned char byte, unsigned long count)
{
    unsigned char *bytes = (unsigned char *) at;

    for (unsigned long index = 0; index < count; index++) {
        bytes[index] = byte;
    }
}

static int app_all_bytes_are(const void *at, unsigned char byte, unsigned long count)
{
    const unsigned char *bytes = (const unsigned char *) at;

    for (unsigned long index = 0; index < count; index++) {
        if (bytes[index] != byte) {
            return 0;
        }
    }

    return 1;
}

static void app_dec(unsigned long value, char out[11])
{
    char reversed[11];
    unsigned long length = 0;

    do {
        reversed[length] = (char) ('0' + value % 10);
        length++;
        value /= 10;
    } while (value != 0);

    for (unsigned long index = 0; index < length; index++) {
        out[index] = reversed[length - 1 - index];
    }

    out[length] = '\0';
}

static void app_hex8(unsigned long value, char out[9])
{
    static const char digits[] = "0123456789ABCDEF";

    for (int index = 7; index >= 0; index--) {
        out[index] = digits[value & 0xF];
        value >>= 4;
    }

    out[8] = '\0';
}

/*
 * Writing is itself under test, so a write that does not take all its bytes is
 * a failure the program has to survive long enough to report. The count is
 * checked; the caller decides what a short write means.
 */
static int app_write(void *out, const char *bytes, unsigned long count)
{
    unsigned long written = 0;

    return WriteFile(out, bytes, count, &written, 0) != 0 && written == count;
}

static int app_write_text(void *out, const char *text)
{
    return app_write(out, text, app_strlen(text));
}

/*
 * Evidence the harness reads. Written in pieces on purpose: the log gets one
 * line however many calls built it, which is the property the M8 device exists
 * to have.
 */
static int app_report(void *out, const char *label, const char *value)
{
    return app_write_text(out, label) && app_write_text(out, value) && app_write(out, "\n", 1);
}

#endif /* APP_SUPPORT_H */
