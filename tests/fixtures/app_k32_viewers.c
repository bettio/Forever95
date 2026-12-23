/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The small KERNEL32 calls of a picture viewer and of the setup it comes in,
 * as Windows 95 answers them. One line a call: its answer, the last error it
 * left, and what it wrote.
 */

#include "app_support.h"

__declspec(dllimport) int __stdcall GetProcessAffinityMask(void *hProcess,
                                                           unsigned long *lpProcessAffinityMask,
                                                           unsigned long *lpSystemAffinityMask);
__declspec(dllimport) unsigned long __stdcall GetProcessVersion(unsigned long dwProcessId);
__declspec(dllimport) int __stdcall GetStringTypeExA(unsigned long Locale, unsigned long dwInfoType,
                                                     const char *lpSrcStr, int cchSrc,
                                                     unsigned short *lpCharType);
__declspec(dllimport) unsigned short *__stdcall lstrcpyW(unsigned short *lpString1,
                                                         const unsigned short *lpString2);
__declspec(dllimport) int __stdcall SystemTimeToTzSpecificLocalTime(void *lpTimeZoneInformation,
                                                                    void *lpUniversalTime,
                                                                    void *lpLocalTime);
__declspec(dllimport) void *__stdcall GetCurrentProcess(void);
__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define ERROR_KEPT 0x4321UL
#define UNTOUCHED 0x5A5A5A5AUL

#define CT_CTYPE1 1UL

static char line[256];
static unsigned long used;
static unsigned long before;

static void put(const char *text)
{
    while (*text != '\0' && used < sizeof(line) - 1) {
        line[used++] = *text++;
    }
    line[used] = '\0';
}

static void put_hex(unsigned long value)
{
    static const char digits[] = "0123456789ABCDEF";
    char text[10];
    int i;

    text[0] = ' ';
    for (i = 0; i < 8; i++) {
        text[1 + i] = digits[(value >> (28 - 4 * i)) & 0xF];
    }
    text[9] = '\0';
    put(text);
}

static void begin(const char *label)
{
    used = 0;
    put(label);
    SetLastError(ERROR_KEPT);
    before = app_stack_pointer();
}

/* Called right after the call, so that the stack is as the call left it. */
static void answer(unsigned long value, unsigned long after)
{
    put_hex(value);
    put_hex(GetLastError());
    put(before != after ? " STACK" : "");
}

static void end(void)
{
    unsigned long written;

    put("\r\n");
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, used, &written, 0);
}

static void affinity(const char *label, void *process, unsigned long *own, unsigned long *system)
{
    int value;

    begin(label);
    value = GetProcessAffinityMask(process, own, system);
    answer((unsigned long) value, app_stack_pointer());
}

static void types_of(const char *label, unsigned long locale, unsigned long kind, const char *text,
                     int count, unsigned short *types)
{
    int value;

    begin(label);
    value = GetStringTypeExA(locale, kind, text, count, types);
    answer((unsigned long) value, app_stack_pointer());
}

/* What it refuses, with nothing written. */
static void types_refused(void)
{
    unsigned short types[3] = {0x5A5A, 0x5A5A, 0x5A5A};

    types_of("types_locale", 0x1234, CT_CTYPE1, "a1 ", 3, types);
    put_hex(types[0]);
    end();
    types_of("types_none", 0x409, CT_CTYPE1, "a1 ", 0, types);
    end();
    types_of("types_kind", 0x409, 3, "a1 ", 3, types);
    put_hex(types[0]);
    end();
    types_of("types_place", 0x409, CT_CTYPE1, (const char *) types, 3, types);
    put_hex(types[0]);
    end();
    types_of("types_unwritable", 0x409, CT_CTYPE1, "a1 ", 3, (unsigned short *) 0x80000000UL);
    end();
}

void mainCRTStartup(void)
{
    unsigned long own = UNTOUCHED;
    unsigned long system = UNTOUCHED;
    unsigned long value;
    unsigned short types[3] = {0, 0, 0};
    unsigned short wide[2] = {'A', 0};
    unsigned short copy[2] = {'B', 0};

    affinity("mask", GetCurrentProcess(), &own, &system);
    put_hex(own);
    put_hex(system);
    end();

    own = UNTOUCHED;
    system = UNTOUCHED;
    affinity("mask_bad", (void *) 0x7777, &own, &system);
    put_hex(own);
    put_hex(system);
    end();

    own = UNTOUCHED;
    affinity("mask_unwritable", GetCurrentProcess(), &own, (unsigned long *) 0x80000000UL);
    put_hex(own);
    end();

    begin("version");
    value = GetProcessVersion(0);
    answer(value, app_stack_pointer());
    end();
    begin("version_id");
    value = GetProcessVersion(GetCurrentProcessId());
    answer(value, app_stack_pointer());
    end();
    begin("version_bad");
    value = GetProcessVersion(0x00012345UL);
    answer(value, app_stack_pointer());
    end();

    types_of("types", 0x409, CT_CTYPE1, "a1 ", 3, types);
    put_hex(types[0]);
    put_hex(types[1]);
    put_hex(types[2]);
    end();
    types_refused();

    begin("copy");
    value = (unsigned long) lstrcpyW(copy, wide);
    answer(value, app_stack_pointer());
    put_hex(copy[0]);
    end();
    begin("zone");
    value = (unsigned long) SystemTimeToTzSpecificLocalTime(0, wide, copy);
    answer(value, app_stack_pointer());
    end();

    ExitProcess(0);
}
