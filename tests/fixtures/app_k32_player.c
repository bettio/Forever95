/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What the probes leave out of the small KERNEL32 calls of a music player and
 * of its setup (PROVISIONAL). One line a call: its answer, the last error it
 * left, and what it wrote.
 */

#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall ExpandEnvironmentStringsA(const char *lpSrc,
                                                                        char *lpDst,
                                                                        unsigned long nSize);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) int __stdcall GetPrivateProfileStructA(const char *lpszSection,
                                                             const char *lpszKey, void *lpStruct,
                                                             unsigned int uSizeStruct,
                                                             const char *szFile);
__declspec(dllimport) unsigned long __stdcall GetProfileStringA(const char *lpAppName,
                                                                const char *lpKeyName,
                                                                const char *lpDefault,
                                                                char *lpReturnedString,
                                                                unsigned long nSize);
__declspec(dllimport) void __stdcall GetSystemTime(void *lpSystemTime);
__declspec(dllimport) void __stdcall GetSystemTimeAsFileTime(unsigned long *lpFileTime);
__declspec(dllimport) int __stdcall SetEnvironmentVariableA(const char *lpName,
                                                            const char *lpValue);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) int __stdcall SystemTimeToFileTime(const void *lpSystemTime,
                                                         unsigned long *lpFileTime);
__declspec(dllimport) int __stdcall WritePrivateProfileStructA(const char *lpszSection,
                                                               const char *lpszKey,
                                                               const void *lpStruct,
                                                               unsigned int uSizeStruct,
                                                               const char *szFile);

#define ERROR_KEPT 0x4321UL
#define UNREACHABLE 0x80000000UL
#define LONG_TEXT 3000U
#define TWO_SECONDS 20000000UL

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
    char text[9];

    app_hex8(value, text);
    put(" ");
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

static void expand(const char *label, const char *text, char *out, unsigned long size)
{
    unsigned long value;

    begin(label);
    value = ExpandEnvironmentStringsA(text, out, size);
    answer(value, app_stack_pointer());
}

static void check_expand(void)
{
    static char text[LONG_TEXT + 16];
    static char out[LONG_TEXT + 16];
    static const char name[] = "%F95X%";
    unsigned long i;

    SetEnvironmentVariableA("F95X", "alpha");
    expand("expand", "a %F95X% b", out, sizeof(out));
    put(" ");
    put(out);
    end();

    app_fill(text, 'x', LONG_TEXT);
    for (i = 0; i < sizeof(name); i++) {
        text[LONG_TEXT + i] = name[i];
    }
    expand("expand_long", text, out, sizeof(out));
    put(app_all_bytes_are(out, 'x', LONG_TEXT) ? " whole " : " torn ");
    put(out + LONG_TEXT);
    end();

    /* The text does not fit, and the shorter value after it takes its place. */
    app_fill(out, '#', 16);
    expand("expand_later", "abcdefgh%F95X%", out, 6);
    put(" ");
    put(out);
    end();

    expand("expand_unreadable", (const char *) UNREACHABLE, out, sizeof(out));
    end();
    expand("expand_unwritable", "a", (char *) UNREACHABLE, 16);
    end();
    expand("expand_unwritable_size", "a", (char *) UNREACHABLE, 0);
    end();
}

static void check_now(void)
{
    unsigned short system[8];
    unsigned long parts[2];
    unsigned long now[2] = {0, 0};

    GetSystemTime(system);
    SystemTimeToFileTime(system, parts);
    begin("now");
    GetSystemTimeAsFileTime(now);
    answer(0, app_stack_pointer());
    put(now[0] - parts[0] < TWO_SECONDS && now[1] - parts[1] <= 1 ? " the clock's" : " another");
    end();
    begin("now_unwritable");
    GetSystemTimeAsFileTime((unsigned long *) UNREACHABLE);
    answer(0, app_stack_pointer());
    end();
}

static void write_struct(const char *label, const char *key, const void *data, unsigned int size,
                         const char *file)
{
    int value;

    begin(label);
    value = WritePrivateProfileStructA("window", key, data, size, file);
    answer((unsigned long) value, app_stack_pointer());
}

static void read_struct(const char *label, const char *key, void *data, unsigned int size,
                        const char *file)
{
    int value;

    begin(label);
    value = GetPrivateProfileStructA("window", key, data, size, file);
    answer((unsigned long) value, app_stack_pointer());
}

/* No file and an empty name are WIN.INI; then what is refused before any file is looked at. */
static void check_struct(void)
{
    static const char ini[] = "player.ini";
    static const unsigned char place[4] = {0x10, 0x20, 0xAB, 0xCD};
    static char text[32];
    unsigned long back = 0;

    write_struct("struct_win_ini", "place", place, sizeof(place), 0);
    GetProfileStringA("window", "place", "none", text, sizeof(text));
    put(" ");
    put(text);
    end();
    read_struct("struct_no_name", "place", &back, sizeof(back), "");
    put_hex(back);
    end();

    write_struct("struct_written", "place", place, sizeof(place), ini);
    end();
    back = 0;
    read_struct("struct_read", "place", &back, sizeof(back), ini);
    put_hex(back);
    end();
    write_struct("struct_deleted", "place", 0, 0, ini);
    end();
    read_struct("struct_gone", "place", &back, sizeof(back), ini);
    end();

    write_struct("struct_large", "place", place, 0x10000U, ini);
    end();
    write_struct("struct_key", (const char *) UNREACHABLE, place, sizeof(place), ini);
    end();
    write_struct("struct_file", "place", place, sizeof(place), (const char *) UNREACHABLE);
    end();
    read_struct("struct_unwritable", "place", (void *) UNREACHABLE, 4, ini);
    end();
}

void mainCRTStartup(void)
{
    check_expand();
    check_now();
    check_struct();
    ExitProcess(0);
}
