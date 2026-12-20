/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Our VERSION.DLL's VerFindFileA and VerLanguageNameA (ADR-290), as W2's
 * Q102VER measured Windows 95's: where a file is and where it should go, a
 * shared one, a missing one, one in the Windows directory, a running
 * program's file in use, buffers too small; and the languages' names, whole
 * and cut. VerInstallFileA is a stub that says so. It reports through its
 * exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow, cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput, *hStdOutput, *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) unsigned long __stdcall VerFindFileA(unsigned long uFlags,
                                                           const char *szFileName,
                                                           const char *szWinDir,
                                                           const char *szAppDir, char *szCurDir,
                                                           unsigned int *lpuCurDirLen,
                                                           char *szDestDir,
                                                           unsigned int *lpuDestDirLen);
__declspec(dllimport) unsigned long __stdcall VerLanguageNameA(unsigned long wLang, char *szLang,
                                                               unsigned long nSize);
__declspec(dllimport) unsigned long __stdcall VerInstallFileA(
    unsigned long uFlags, const char *szSrcFileName, const char *szDestFileName,
    const char *szSrcDir, const char *szDestDir, const char *szCurDir, char *szTmpFile,
    unsigned int *lpuTmpFileLen);
__declspec(dllimport) void *__stdcall CreateEventA(void *attributes, int manual, int initial,
                                                   const char *name);
__declspec(dllimport) int __stdcall SetEvent(void *event);
__declspec(dllimport) int __stdcall CreateProcessA(const char *application, char *command,
                                                   void *process_attributes,
                                                   void *thread_attributes, int inherit,
                                                   unsigned long flags, void *environment,
                                                   const char *directory, STARTUPINFOA *startup,
                                                   PROCESS_INFORMATION *process);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *handle,
                                                                  unsigned long milliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *handle);

#define VFF_CURNEDEST 1UL
#define VFF_FILEINUSE 2UL
#define VFF_BUFFTOOSMALL 4UL
#define VFFF_ISSHAREDFILE 1UL
#define VIF_CANNOTREADSRC 0x00200000UL
#define INFINITE 0xFFFFFFFFUL

static char current[260];
static char destination[260];
static unsigned int current_length;
static unsigned int destination_length;
static char line[64];

static unsigned long find(unsigned long flags, const char *name, const char *application)
{
    current_length = sizeof(current);
    destination_length = sizeof(destination);

    return VerFindFileA(flags, name, 0, application, current, &current_length, destination,
                        &destination_length);
}

/* W2's cases: VFF_CURNEDEST, an empty current directory included; lengths count the NUL. */
static unsigned long places_right(void)
{
    int right;

    right = find(0, "VERSION.DLL", "C:\\APP") == VFF_CURNEDEST &&
            app_text_equal(current, "C:\\WINDOWS\\SYSTEM") && current_length == 18 &&
            app_text_equal(destination, "C:\\APP") && destination_length == 7;
    right = right && find(VFFF_ISSHAREDFILE, "VERSION.DLL", "C:\\APP") == 0 &&
            app_text_equal(current, "C:\\WINDOWS\\SYSTEM") &&
            app_text_equal(destination, "C:\\WINDOWS\\SYSTEM") && destination_length == 18;
    right = right && find(0, "NOSUCH.DLL", "C:\\APP") == VFF_CURNEDEST &&
            app_text_equal(current, "") && current_length == 1 &&
            app_text_equal(destination, "C:\\APP");
    right = right && find(VFFF_ISSHAREDFILE, "NOSUCH.DLL", "C:\\APP") == VFF_CURNEDEST &&
            app_text_equal(destination, "C:\\WINDOWS\\SYSTEM");
    right = right && find(0, "VERFIND.INI", "C:\\APP") == VFF_CURNEDEST &&
            app_text_equal(current, "C:\\WINDOWS") && current_length == 11;

    return right ? APP_VERSION_FIND_PLACES : 0;
}

/* Buffers too small: VFF_BUFFTOOSMALL alone, both left as they were, the lengths needed. */
static unsigned long small_right(void)
{
    char small_current[4] = {'#', '#', '#', '#'};
    char small_destination[4] = {'#', '#', '#', '#'};
    unsigned int small_current_length = 4;
    unsigned int small_destination_length = 4;
    unsigned long answer = VerFindFileA(0, "VERSION.DLL", 0, "C:\\APP", small_current,
                                        &small_current_length, small_destination,
                                        &small_destination_length);

    return answer == VFF_BUFFTOOSMALL && app_all_bytes_are(small_current, '#', 4) &&
                   app_all_bytes_are(small_destination, '#', 4) && small_current_length == 18 &&
                   small_destination_length == 7
               ? APP_VERSION_FIND_SMALL
               : 0;
}

/* A running program's file is in use; once it has ended, it is not. */
static unsigned long in_use_right(void)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    void *go = CreateEventA(0, 1, 0, "DISKGO");
    unsigned long running;
    unsigned long ended;
    const char *command = "C:\\RUN\\KID.EXE /wait";
    unsigned long i;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    for (i = 0; command[i] != '\0'; i++) {
        line[i] = command[i];
    }
    line[i] = '\0';
    if (go == 0 || !CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process)) {
        return 0;
    }
    running = find(0, "KID.EXE", "C:\\RUN");
    (void) SetEvent(go);
    (void) WaitForSingleObject(process.hProcess, INFINITE);
    (void) CloseHandle(process.hThread);
    (void) CloseHandle(process.hProcess);
    (void) CloseHandle(go);
    ended = find(0, "KID.EXE", "C:\\RUN");

    return running == VFF_FILEINUSE && ended == 0 && app_text_equal(current, "C:\\RUN")
               ? APP_VERSION_FIND_IN_USE
               : 0;
}

/*
 * W2: the whole name's length, the name cut to fit with its NUL; M3's
 * Q108VER: a language with no name of its own named as language 0.
 */
static unsigned long names_right(void)
{
    char name[32];
    char cut[8];
    char none[8] = {'#', '#', '#', '#', '#', '#', '#', '#'};
    unsigned long whole = VerLanguageNameA(0x0409, name, sizeof(name));
    unsigned long cut_length = VerLanguageNameA(0x0410, cut, sizeof(cut));
    unsigned long unknown = VerLanguageNameA(0x1234, none, sizeof(none));

    return whole == 23 && app_text_equal(name, "English (United States)") && cut_length == 18 &&
                   app_text_equal(cut, "Italian") && unknown == 16 && app_text_equal(none, "Languag")
               ? APP_VERSION_FIND_NAMES
               : 0;
}

static unsigned long install_right(void)
{
    char temporary[16];
    unsigned int temporary_length = sizeof(temporary);

    return VerInstallFileA(0, "A.DLL", "A.DLL", "C:\\APP", "C:\\APP", "", temporary,
                           &temporary_length) == VIF_CANNOTREADSRC
               ? APP_VERSION_FIND_INSTALL
               : 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    checks |= places_right();
    checks |= small_right();
    checks |= in_use_right();
    checks |= names_right();
    checks |= install_right();

    ExitProcess(APP_CHECKS_STATUS(checks));
}
