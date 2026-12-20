/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The watcher's stand-in for an installer: a question in a Yes and No box,
 * the answer left as a folder beside it (C:\BOX\YES, C:\BOX\NO), which the
 * watcher's checks then look for; or, with /sleep on its command line, ten
 * seconds of nothing, an installer longer than the watcher's wait.
 */
#include "app_support.h"

#define MB_YESNO 0x00000004UL
#define IDYES 6
#define IDNO 7
#define SLEEP_TIME 10000UL

__declspec(dllimport) const char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long milliseconds);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *path, void *security);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int code);
__declspec(dllimport) int __stdcall MessageBoxA(void *owner, const char *text, const char *caption,
                                                unsigned long type);

static int has_sleep(const char *line)
{
    for (; *line != '\0'; line++) {
        if (line[0] == '/' && line[1] == 's' && line[2] == 'l' && line[3] == 'e' &&
            line[4] == 'e' && line[5] == 'p') {
            return 1;
        }
    }

    return 0;
}

void mainCRTStartup(void)
{
    int answer;

    if (has_sleep(GetCommandLineA())) {
        Sleep(SLEEP_TIME);
        ExitProcess(0);
    }
    answer = MessageBoxA(0, "Do you want to go on?", "Question", MB_YESNO);
    (void) CreateDirectoryA(answer == IDNO    ? "C:\\BOX\\NO"
                            : answer == IDYES ? "C:\\BOX\\YES"
                                              : "C:\\BOX\\OTHER",
                            0);
    ExitProcess(0);
}
