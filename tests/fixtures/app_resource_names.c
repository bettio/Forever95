/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * EnumResourceNamesA over the program's own resources, as Windows 95 answers.
 * One line a walk: its answer, the last error it left, and each name the
 * callback was given, up to the one it stopped at.
 */

#include "app_support.h"

typedef int(__stdcall *NameProc)(void *module, const char *type, char *name, long parameter);

__declspec(dllimport) int __stdcall EnumResourceNamesA(void *hModule, const char *lpType,
                                                       NameProc lpEnumFunc, long lParam);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define RCDATA ((const char *) 10)
#define BITMAPS ((const char *) 2)

#define PARAMETER 0x12345678L
#define ERROR_KEPT 0x4321UL
#define TYPE_NAME_LONG 300

typedef struct
{
    void *module;
    const char *type;
    unsigned long stop_at;
    unsigned long count;
    int wrong;
} Walk;

static Walk walk;
static char line[256];
static unsigned long used;

static void put(const char *text)
{
    while (*text != '\0' && used < sizeof(line) - 1) {
        line[used++] = *text++;
    }
    line[used] = '\0';
}

static void put_number(unsigned long value)
{
    char digits[11];
    unsigned long at = sizeof(digits) - 1;

    digits[at] = '\0';
    do {
        digits[--at] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);
    put(digits + at);
}

static int __stdcall each(void *module, const char *type, char *name, long parameter)
{
    if (module != walk.module || type != walk.type || parameter != PARAMETER) {
        walk.wrong = 1;
    }
    put(" ");
    if (((unsigned long) name & 0xFFFF0000UL) == 0) {
        put_number((unsigned long) name);
    } else {
        put(name);
    }
    walk.count++;

    return walk.count != walk.stop_at;
}

static void show(const char *label, void *module, const char *type, unsigned long stop_at)
{
    unsigned long written;
    unsigned long before;
    unsigned long after;
    int answer;

    walk.module = module;
    walk.type = type;
    walk.stop_at = stop_at;
    walk.count = 0;
    walk.wrong = 0;
    used = 0;

    put(label);
    SetLastError(ERROR_KEPT);
    before = app_stack_pointer();
    answer = EnumResourceNamesA(module, type, each, PARAMETER);
    after = app_stack_pointer();
    put(" -> ");
    put_number((unsigned long) answer);
    put(" error ");
    put_number(GetLastError());
    put(walk.wrong ? " WRONG" : "");
    put(before != after ? " STACK" : "");
    put("\r\n");
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, used, &written, 0);
}

void mainCRTStartup(void)
{
    static char too_long[TYPE_NAME_LONG + 1];
    void *self = GetModuleHandleA(0);
    unsigned long i;

    for (i = 0; i < TYPE_NAME_LONG; i++) {
        too_long[i] = 'A';
    }

    show("all", self, RCDATA, 0);
    show("own", 0, RCDATA, 0);
    show("stop", self, RCDATA, 3);
    show("named", self, "plants", 0);
    show("absent", self, BITMAPS, 0);
    show("unknown", self, "MINERALS", 0);

    ExitProcess(0);
}
