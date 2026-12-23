/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * TerminateThread where Q113THR has nothing to say: a thread that never ran;
 * one waiting, for one event or for either of two, which leaves their signals
 * to others; three times twenty, each in the middle of its calls on a file,
 * on an INI file or on a DLL, after which all three still work; and two
 * programs whose only thread is ended, by another program and by itself.
 */

#include "app_support.h"

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 0x1UL
#define FILE_SHARE_WRITE 0x2UL
#define OPEN_ALWAYS 4UL
#define FILE_BEGIN 0UL
#define CREATE_SUSPENDED 0x4UL
#define INFINITE 0xFFFFFFFFUL
#define WAIT_TIMEOUT 0x102UL
#define CURRENT_THREAD ((void *) -2)

#define WAIT_MS 15000UL
#define SETTLE_MS 50UL
#define EACH 20
#define ENDED_BY_ANOTHER 9UL
#define ENDED_BY_ITSELF 11UL

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long place[8];
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput;
    void *hStdOutput;
    void *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode, void *lpAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlags, void *hTemplateFile);
__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   const STARTUPINFOA *lpStartupInfo,
                                                   PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) void *__stdcall CreateThread(void *lpAttributes, unsigned long dwStackSize,
                                                   void *lpStart, void *lpParameter,
                                                   unsigned long dwFlags, unsigned long *lpId);
__declspec(dllimport) __declspec(noreturn) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *hThread, unsigned long *lpExitCode);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) unsigned long __stdcall GetPrivateProfileStringA(
    const char *lpAppName, const char *lpKeyName, const char *lpDefault, char *lpReturnedString,
    unsigned long nSize, const char *lpFileName);
__declspec(dllimport) void *__stdcall LoadLibraryA(const char *lpLibFileName);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) unsigned long __stdcall ResumeThread(void *hThread);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) unsigned long __stdcall SetFilePointer(void *hFile, long lDistanceToMove,
                                                             long *lpDistanceToMoveHigh,
                                                             unsigned long dwMoveMethod);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall TerminateThread(void *hThread, unsigned long dwExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForMultipleObjects(unsigned long nCount,
                                                                     void *const *lpHandles,
                                                                     int bWaitAll,
                                                                     unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall WritePrivateProfileStringA(const char *lpAppName,
                                                               const char *lpKeyName,
                                                               const char *lpString,
                                                               const char *lpFileName);

static void *output;
static void *events[2];
static volatile int ran;
static volatile unsigned long rounds;

static void report(const char *what, int right)
{
    app_report(output, what, right ? "yes" : "no");
}

/* Whether a thread told to end with a code did, by the time it was waited for. */
static int ended_with(void *thread, unsigned long code)
{
    unsigned long left = 0;
    int ended = TerminateThread(thread, code) == 1 && WaitForSingleObject(thread, WAIT_MS) == 0 &&
                GetExitCodeThread(thread, &left) && left == code;

    CloseHandle(thread);

    return ended;
}

static unsigned long __stdcall mark(void *parameter)
{
    (void) parameter;
    ran = 1;

    return 0;
}

static unsigned long __stdcall wait_for_one(void *parameter)
{
    (void) parameter;

    return WaitForSingleObject(events[0], INFINITE);
}

static unsigned long __stdcall wait_for_either(void *parameter)
{
    (void) parameter;

    return WaitForMultipleObjects(2, events, 0, INFINITE);
}

static int rewrite(const char *name, const char *text)
{
    unsigned long done = 0;
    void *file = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                             0, OPEN_ALWAYS, 0, 0);
    char back[8] = {0};
    int right = file != (void *) -1 && WriteFile(file, text, 5, &done, 0) && done == 5 &&
                SetFilePointer(file, 0, 0, FILE_BEGIN) == 0 && ReadFile(file, back, 5, &done, 0) &&
                done == 5 && app_bytes_equal(back, text, 5);

    CloseHandle(file);

    return right;
}

static int rekey(const char *text)
{
    char back[8] = {0};

    return WritePrivateProfileStringA("part", "key", text, "C:\\KILL.INI") &&
           GetPrivateProfileStringA("part", "key", "", back, sizeof(back), "C:\\KILL.INI") == 5 &&
           app_bytes_equal(back, text, 5);
}

static unsigned long __stdcall use_file(void *parameter)
{
    (void) parameter;
    for (;;) {
        (void) rewrite("C:\\KILL.TXT", "under");
        rounds++;
    }
}

static unsigned long __stdcall use_profile(void *parameter)
{
    (void) parameter;
    for (;;) {
        (void) rekey("under");
        /* With no name, what is kept of the file is written back to it. */
        (void) WritePrivateProfileStringA(0, 0, 0, "C:\\KILL.INI");
        rounds++;
    }
}

/* A file read whole for a load, which then finds no program in it: the error it fails with. */
static unsigned long load(void)
{
    return LoadLibraryA("C:\\KILL.TXT") == 0 ? GetLastError() : 0;
}

static unsigned long __stdcall use_load(void *parameter)
{
    (void) parameter;
    for (;;) {
        (void) load();
        rounds++;
    }
}

/* Twenty threads, one after another, each ended a little further on in what it does. */
static int all_ended(void *work)
{
    unsigned long tid;
    int ended = 0;

    for (int index = 0; index < EACH; index++) {
        void *thread = CreateThread(0, 0, work, 0, 0, &tid);

        Sleep(10UL + (unsigned long) (index % 5) * 10UL);
        ended += ended_with(thread, (unsigned long) index + 1UL);
    }

    return ended == EACH;
}

static void in_their_calls(void)
{
    unsigned long refused;

    report("files: all ended ", all_ended(use_file));
    report("files: they still work ", rewrite("C:\\AFTER.TXT", "after"));
    report("INI files: all ended ", all_ended(use_profile));
    report("INI files: they still work ", rekey("after"));
    refused = load();
    report("loads: all ended ", all_ended(use_load));
    report("loads: they still work ", refused != 0 && load() == refused);
    report("they had got somewhere ", rounds > EACH);
}

static void before_and_waiting(void)
{
    unsigned long tid;
    void *thread = CreateThread(0, 0, mark, 0, CREATE_SUSPENDED, &tid);

    TerminateThread(thread, 3);
    report("one that never ran: ended ", WaitForSingleObject(thread, WAIT_MS) == 0);
    report("one that never ran: cannot be resumed ", ResumeThread(thread) == 0xFFFFFFFFUL);
    CloseHandle(thread);
    report("one that never ran: ran ", ran != 0);

    events[0] = CreateEventA(0, 0, 0, 0);
    events[1] = CreateEventA(0, 0, 0, 0);
    thread = CreateThread(0, 0, wait_for_one, 0, 0, &tid);
    Sleep(SETTLE_MS);
    report("waiting for one event: ended ", ended_with(thread, 4));
    SetEvent(events[0]);
    report("waiting for one event: its signal is left ",
           WaitForSingleObject(events[0], 0) == 0 &&
               WaitForSingleObject(events[0], 0) == WAIT_TIMEOUT);
    thread = CreateThread(0, 0, wait_for_either, 0, 0, &tid);
    Sleep(SETTLE_MS);
    report("waiting for either: ended ", ended_with(thread, 5));
    SetEvent(events[1]);
    report("waiting for either: its signal is left ",
           WaitForSingleObject(events[1], 0) == 0 &&
               WaitForSingleObject(events[1], 0) == WAIT_TIMEOUT);
}

/* A program of one thread; @p from_outside ends that thread, or it does so itself. */
static int last_thread(char *command, int from_outside, unsigned long code)
{
    static STARTUPINFOA startup;
    PROCESS_INFORMATION child;
    unsigned long left = 0;
    unsigned long thread_left = 0;

    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &child)) {
        return 0;
    }
    if (from_outside) {
        Sleep(SETTLE_MS * 4);
        TerminateThread(child.hThread, code);
    }

    int right = WaitForSingleObject(child.hProcess, WAIT_MS) == 0 &&
                GetExitCodeProcess(child.hProcess, &left) && left == code &&
                GetExitCodeThread(child.hThread, &thread_left) && thread_left == code;

    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);

    return right;
}

void mainCRTStartup(void)
{
    static char waiting[] = "APP.EXE /wait";
    static char itself[] = "APP.EXE /self";
    const char *line = GetCommandLineA();

    while (*line != '\0') {
        if (line[0] == '/' && line[1] == 'w') {
            Sleep(INFINITE);
        }
        if (line[0] == '/' && line[1] == 's') {
            TerminateThread(CURRENT_THREAD, ENDED_BY_ITSELF);
            ExitProcess(1);
        }
        line++;
    }

    output = GetStdHandle(STD_OUTPUT_HANDLE);
    before_and_waiting();
    in_their_calls();
    report("a program's only thread, by another ", last_thread(waiting, 1, ENDED_BY_ANOTHER));
    report("a program's only thread, by itself ", last_thread(itself, 0, ENDED_BY_ITSELF));

    ExitProcess(0);
}
