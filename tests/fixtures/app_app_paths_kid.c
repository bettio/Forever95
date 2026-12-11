/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The program shell.app_paths starts by its name alone: it writes the PATH it
 * was given into the file its command line names, for its starter to read.
 */

#include "app_support.h"

__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetEnvironmentVariableA(const char *lpName,
                                                                      char *lpBuffer,
                                                                      unsigned long nSize);
__declspec(dllimport) void *__stdcall CreateFileA(const char *name, unsigned long access,
                                                  unsigned long share, void *security,
                                                  unsigned long disposition,
                                                  unsigned long attributes, void *template_file);
__declspec(dllimport) int __stdcall WriteFile(void *file, const void *buffer, unsigned long size,
                                              unsigned long *written, void *overlapped);
__declspec(dllimport) int __stdcall CloseHandle(void *handle);

#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define INVALID_HANDLE_VALUE ((void *) -1)

static char path[1024];

/* The last word of the command line: the file to write. */
static const char *last_word(const char *line)
{
    const char *last = line;

    for (; *line != '\0'; line++) {
        if (line[0] == ' ' && line[1] != ' ' && line[1] != '\0') {
            last = line + 1;
        }
    }

    return last;
}

void mainCRTStartup(void)
{
    unsigned long length = GetEnvironmentVariableA("PATH", path, sizeof(path));
    void *file = CreateFileA(last_word(GetCommandLineA()), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    unsigned long written = 0;

    if (file == INVALID_HANDLE_VALUE) {
        ExitProcess(0x70);
    }
    (void) WriteFile(file, path, length < sizeof(path) ? length : 0, &written, 0);
    (void) CloseHandle(file);
    ExitProcess(0x71);
}
