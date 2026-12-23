/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The child the programs disk holds in every place a name is looked for
 * (ADR-200): it ends with 0x61 when GetModuleFileNameA names it by the path
 * its command line's second word gives, 0x60 otherwise; with /wait it ends
 * with 0x63 once the event DISKGO is set.
 */

__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(void *hModule, char *lpFilename,
                                                                 unsigned long nSize);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                  int bInitialState, const char *lpName);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define INFINITE 0xFFFFFFFFUL

static const char *second_word(const char *line)
{
    if (*line == '"') {
        line++;
        while (*line != '\0' && *line != '"') {
            line++;
        }
        if (*line == '"') {
            line++;
        }
    } else {
        while (*line != '\0' && *line != ' ') {
            line++;
        }
    }
    while (*line == ' ' || *line == '\t') {
        line++;
    }

    return line;
}

void mainCRTStartup(void)
{
    const char *expected = second_word(GetCommandLineA());
    char name[260];
    unsigned long i;

    if (expected[0] == '/' && expected[1] == 'w') {
        /* The parent's event, which a second CreateEventA of its name opens. */
        void *go = CreateEventA(0, 1, 0, "DISKGO");

        if (go != 0) {
            WaitForSingleObject(go, INFINITE);
        }
        ExitProcess(0x63);
    }
    if (GetModuleFileNameA(0, name, sizeof(name)) == 0) {
        ExitProcess(0x60);
    }
    for (i = 0; name[i] != '\0' && name[i] == expected[i]; i++) {
    }
    ExitProcess(name[i] == '\0' && (expected[i] == '\0' || expected[i] == ' ') ? 0x61 : 0x60);
}
