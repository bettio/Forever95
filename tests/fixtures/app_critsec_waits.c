/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What becomes of threads that wait for a critical section, where thread.critsec
 * has two that take turns. Three come in another order than they were made in,
 * and get it in the order they came, before the thread that leaves it and wants
 * it again at once. One is ended while it waits, alone, first, in the middle or
 * last, and the others never notice. A copy of the structure is the same
 * section. All of that is Windows 95's (it ran this program, with a Sleep for
 * the yield).
 *
 * The last is not: a second program that has the structure in shared memory
 * ends with an access violation at its Enter, and its Leave does nothing.
 * Windows 95 lets the two share the section (Q134 two_programs), which needs
 * one that is not a process's own. Until then the one that made it is to
 * notice nothing.
 *
 * One thread is left waiting for good, so the end of the process has one to deal
 * with.
 */

#include "app_support.h"

#define WAIT_MS 15000UL
#define YIELD 0xF005UL
#define PAGE_READWRITE 0x04UL
#define FILE_MAP_ALL_ACCESS 0xF001FUL
#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)

/*
 * How often the primary lets the others run before it takes a thread that said
 * it is coming for one that waits: a tick may cut any turn short.
 */
#define SETTLE_YIELDS 32

#define THREADS 3
#define PRIMARY 4UL
#define MAPPING_NAME "critsec_waits"

typedef struct
{
    void *DebugInfo;
    long LockCount;
    long RecursionCount;
    unsigned long OwningThread;
    void *LockSemaphore;
    unsigned long SpinCount;
} CRITICAL_SECTION;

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
__declspec(dllimport) void *__stdcall CreateFileMappingA(void *hFile, void *lpAttributes,
                                                         unsigned long flProtect,
                                                         unsigned long dwMaximumSizeHigh,
                                                         unsigned long dwMaximumSizeLow,
                                                         const char *lpName);
__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   const STARTUPINFOA *lpStartupInfo,
                                                   PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) void *__stdcall CreateThread(void *lpAttributes, unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStart)(void *),
                                                   void *lpParameter, unsigned long dwFlags,
                                                   unsigned long *lpId);
__declspec(dllimport) void __stdcall EnterCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) void __stdcall InitializeCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) void __stdcall LeaveCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) void *__stdcall MapViewOfFile(void *hFileMappingObject,
                                                    unsigned long dwDesiredAccess,
                                                    unsigned long dwFileOffsetHigh,
                                                    unsigned long dwFileOffsetLow,
                                                    unsigned long dwNumberOfBytesToMap);
__declspec(dllimport) int __stdcall TerminateThread(void *hThread, unsigned long dwExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);

/* What the two programs have in common. */
typedef struct
{
    CRITICAL_SECTION section;
    volatile unsigned long left;
} Shared;

static void *output;

/* The section the threads wait for, by the structure they are to use. */
static CRITICAL_SECTION section;
static CRITICAL_SECTION *volatile wanted;

/* Which thread is to come now, and which one last said that it does. */
static volatile unsigned long called;
static volatile unsigned long coming;

/* The threads in the order they got it, written by each while it has it. */
static char order[THREADS + 2];
static volatile unsigned long let_in;

static void *threads[THREADS + 1];

/* Without a place for the ID this program stood still on Windows 95 (Q100END's needed none). */
static unsigned long thread_id;

static void yield(void)
{
    unsigned long id = YIELD;

    __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory", "cc");
}

static void settle(void)
{
    for (int i = 0; i < SETTLE_YIELDS; i++) {
        yield();
    }
}

static void got_it(unsigned long who)
{
    order[let_in] = (char) ('0' + who);
    let_in++;
}

static unsigned long __stdcall wait_for_it(void *argument)
{
    unsigned long me = (unsigned long) argument;
    CRITICAL_SECTION *by = wanted;

    while (called != me) {
        yield();
    }
    coming = me;
    EnterCriticalSection(by);
    got_it(me);
    LeaveCriticalSection(by);

    return 0;
}

static void begin(CRITICAL_SECTION *by, unsigned long count)
{
    app_fill(order, 0, sizeof(order));
    let_in = 0;
    called = 0;
    coming = 0;
    wanted = by;
    for (unsigned long who = 1; who <= count; who++) {
        threads[who] = CreateThread(0, 0, wait_for_it, (void *) who, 0, &thread_id);
    }
}

static void comes(unsigned long who)
{
    called = who;
    while (coming != who) {
        yield();
    }
    settle();
}

static void is_ended(unsigned long who)
{
    TerminateThread(threads[who], 1);
    WaitForSingleObject(threads[who], WAIT_MS);
}

/* The threads in the order they got it, or what went wrong before that. */
static const char *all_through(unsigned long count, int kept_out)
{
    int ended = 1;

    for (unsigned long who = 1; who <= count; who++) {
        ended = WaitForSingleObject(threads[who], WAIT_MS) == 0 && ended;
        CloseHandle(threads[who]);
    }
    if (!kept_out) {
        return "one got in while it was held";
    }

    return ended ? order : "one waits for good";
}

static void check_order(void)
{
    int kept_out;

    begin(&section, THREADS);
    EnterCriticalSection(&section);
    comes(3);
    comes(1);
    comes(2);
    kept_out = let_in == 0;
    LeaveCriticalSection(&section);
    EnterCriticalSection(&section);
    got_it(PRIMARY);
    LeaveCriticalSection(&section);
    app_report(output, "in the order they came, and who left it last: ",
               all_through(THREADS, kept_out));
}

/* The same section each time: what one that was ended left behind would show in the next. */
static void check_ended(const char *what, unsigned long count, unsigned long who)
{
    int kept_out;

    begin(&section, count);
    EnterCriticalSection(&section);
    for (unsigned long next = 1; next <= count; next++) {
        comes(next);
    }
    is_ended(who);
    settle();
    kept_out = let_in == 0;
    LeaveCriticalSection(&section);
    app_report(output, what, all_through(count, kept_out));
}

static void check_copy(void)
{
    static CRITICAL_SECTION copy;
    int kept_out;

    copy = section;
    begin(&copy, 1);
    EnterCriticalSection(&section);
    EnterCriticalSection(&copy);
    comes(1);
    LeaveCriticalSection(&section);
    settle();
    kept_out = let_in == 0;
    LeaveCriticalSection(&copy);
    app_report(output, "by a copy of the structure: ", all_through(1, kept_out));
}

static Shared *shared_memory(void)
{
    void *mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, sizeof(Shared),
                                       MAPPING_NAME);

    return (Shared *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
}

static void check_other_program(void)
{
    static char command[] = "APP.EXE /other";
    static STARTUPINFOA startup;
    PROCESS_INFORMATION child;
    Shared *shared = shared_memory();
    unsigned long code = 0;
    char text[9];
    int kept_out;

    InitializeCriticalSection(&shared->section);
    EnterCriticalSection(&shared->section);
    startup.cb = sizeof(startup);
    if (CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &child)) {
        WaitForSingleObject(child.hProcess, WAIT_MS);
        GetExitCodeProcess(child.hProcess, &code);
        CloseHandle(child.hThread);
        CloseHandle(child.hProcess);
    }
    app_report(output, "another program's Leave: ", shared->left ? "returns" : "does not return");
    app_hex8(code, text);
    app_report(output, "another program, at its Enter, ends with ", text);

    begin(&shared->section, 1);
    comes(1);
    kept_out = let_in == 0;
    LeaveCriticalSection(&shared->section);
    app_report(output, "held through all that, then: ", all_through(1, kept_out));
}

static void leave_one_waiting(void)
{
    begin(&section, 1);
    EnterCriticalSection(&section);
    comes(1);
}

static void be_the_other_program(void)
{
    Shared *shared = shared_memory();

    LeaveCriticalSection(&shared->section);
    shared->left = 1;
    EnterCriticalSection(&shared->section);
    ExitProcess(1);
}

void mainCRTStartup(void)
{
    for (const char *line = GetCommandLineA(); *line != '\0'; line++) {
        if (line[0] == '/' && line[1] == 'o') {
            be_the_other_program();
        }
    }

    output = GetStdHandle(STD_OUTPUT_HANDLE);
    InitializeCriticalSection(&section);
    check_order();
    check_ended("one ended, alone: ", 1, 1);
    check_ended("one ended, the first of three: ", 3, 1);
    check_ended("one ended, the second of three: ", 3, 2);
    check_ended("one ended, the last of three: ", 3, 3);
    check_order();
    check_copy();
    check_other_program();
    leave_one_waiting();

    ExitProcess(0);
}
