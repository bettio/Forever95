/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Every kind of thread at once, with every quantum cut to a fraction of a
 * tick by the suite (ADR-354): whatever only a switch at an unlucky moment
 * in the kernel breaks has many chances to show. Each thread checks its own
 * work and sets its bit; the program ends once all have.
 *
 * - commits, fills, checks and releases memory;
 * - copies memory through the kernel and checks each copy;
 * - increments a word by the call while a sibling increments it with LOCK INC,
 *   and checks the sum;
 * - sets an event its sibling waits for with a timeout, both ways round;
 * - increments a word in its own code, two threads, inside a critical
 *   section, and checks the sum and that they came in between each other;
 * - starts a copy of the program that ends with a code of its own, waits for
 *   it and reads the code;
 * - starts a copy that spins, ends it from outside and reads the code;
 * - reads who runs for as long as the others are at work, and never finds
 *   another than itself.
 */

#include "app_checks.h"

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX;
    unsigned long dwY;
    unsigned long dwXSize;
    unsigned long dwYSize;
    unsigned long dwXCountChars;
    unsigned long dwYCountChars;
    unsigned long dwFillAttribute;
    unsigned long dwFlags;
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

/* Only its size matters to the program: the kernel keeps what it needs inside. */
typedef struct
{
    unsigned long words[6];
} CRITICAL_SECTION;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);
__declspec(dllimport) int __stdcall VirtualFree(void *lpAddress, unsigned long dwSize,
                                                unsigned long dwFreeType);
__declspec(dllimport) void __stdcall RtlMoveMemory(void *Destination, const void *Source,
                                                   unsigned long Length);
__declspec(dllimport) long __stdcall InterlockedIncrement(long *lpAddend);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) void __stdcall InitializeCriticalSection(CRITICAL_SECTION *section);
__declspec(dllimport) void __stdcall EnterCriticalSection(CRITICAL_SECTION *section);
__declspec(dllimport) void __stdcall LeaveCriticalSection(CRITICAL_SECTION *section);
__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine,
                                                   void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   STARTUPINFOA *lpStartupInfo,
                                                   PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);

#define INFINITE 0xFFFFFFFFUL
#define WAIT_OBJECT_0 0x00000000UL
#define WAIT_TIMEOUT 0x00000102UL
#define MEM_COMMIT 0x1000UL
#define MEM_RESERVE 0x2000UL
#define MEM_RELEASE 0x8000UL
#define PAGE_READWRITE 0x04UL

/* The running thread's ID, in a page of the kernel's that programs can read. */
#define RUNNING_THREAD ((const volatile unsigned long *) 0xBFF7F000UL)

#define ROUNDS 200UL
/* A call that takes ten instructions has to be made often, or it is over in one quantum. */
#define INCREMENTS 400000UL
/*
 * A lock that nobody wants takes a few dozen instructions, so two threads meet
 * at one only if both ask for it again and again until they have. Most of a
 * round is spent inside, for a quantum to end there most of the time.
 */
#define GUARDED_MEETINGS 200UL
#define GUARDED_WORK 50UL
/* So many rounds without the meetings, and one of the two is kept out. */
#define GUARDED_MOST 1000000UL
#define BLOCK 0x10000UL
#define CHILDREN 5UL
#define CHILD_CODE 7UL
#define KILLED_CODE 9UL

static volatile unsigned long bits;
static long counted;
static volatile unsigned long counting_done;
static volatile unsigned long own_increments;
static void *ping;
static void *pong;
static CRITICAL_SECTION section;
static volatile unsigned long guarded;
static volatile unsigned long guarded_done;
static volatile unsigned long guarded_by_another;
static char *copy_source;
static volatile unsigned long all_done;

static void set_bit(unsigned long bit)
{
    __asm__ __volatile__("lock orl %1, %0" : "+m"(bits) : "r"(bit) : "memory", "cc");
}

static int bytes_are(const volatile unsigned char *bytes, unsigned long size, unsigned char value)
{
    unsigned long i;

    for (i = 0; i < size; i++) {
        if (bytes[i] != value) {
            return 0;
        }
    }

    return 1;
}

static unsigned long __stdcall allocator(void *argument)
{
    unsigned long round;

    (void) argument;

    for (round = 0; round < ROUNDS; round++) {
        volatile unsigned char *block = (volatile unsigned char *) VirtualAlloc(
            0, BLOCK, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        unsigned long i;

        if (block == 0 || !bytes_are(block, BLOCK, 0)) {
            return 0;
        }
        for (i = 0; i < BLOCK; i++) {
            block[i] = (unsigned char) round;
        }
        if (!bytes_are(block, BLOCK, (unsigned char) round) ||
            !VirtualFree((void *) block, 0, MEM_RELEASE)) {
            return 0;
        }
    }
    set_bit(APP_TORTURE_MEMORY);

    return 0;
}

static unsigned long __stdcall mover(void *argument)
{
    unsigned long round;
    char *destination = (char *) VirtualAlloc(0, BLOCK, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);

    (void) argument;

    if (destination == 0) {
        return 0;
    }
    for (round = 0; round < ROUNDS; round++) {
        RtlMoveMemory(destination, copy_source, BLOCK);
        if (!bytes_are((const unsigned char *) destination, BLOCK, 0x5A)) {
            return 0;
        }
        RtlMoveMemory(destination, destination + BLOCK / 2, BLOCK / 2);
    }
    set_bit(APP_TORTURE_COPIES);

    return 0;
}

static unsigned long __stdcall incrementer(void *argument)
{
    unsigned long round;

    (void) argument;

    for (round = 0; round < INCREMENTS; round++) {
        InterlockedIncrement(&counted);
    }
    counting_done = 1;

    return 0;
}

static unsigned long __stdcall own_incrementer(void *argument)
{
    (void) argument;

    while (!counting_done) {
        __asm__ __volatile__("lock incl %0" : "+m"(counted) : : "memory", "cc");
        own_increments++;
    }

    return 0;
}

static unsigned long __stdcall ponger(void *argument)
{
    unsigned long round;

    (void) argument;

    for (round = 0; round < ROUNDS; round++) {
        while (WaitForSingleObject(ping, 10) == WAIT_TIMEOUT) {
        }
        SetEvent(pong);
    }

    return 0;
}

/* Adds one inside the lock, and says whether another thread had since the last time. */
static int add_guarded(unsigned long *last)
{
    unsigned long value;
    int met;

    EnterCriticalSection(&section);
    value = guarded;
    met = value != *last;
    for (volatile unsigned long work = 0; work < GUARDED_WORK; work++) {
    }
    guarded = value + 1;
    LeaveCriticalSection(&section);
    *last = value + 1;

    return met;
}

static unsigned long __stdcall guarded_counter(void *argument)
{
    unsigned long last = 0;

    (void) argument;

    while (!guarded_done) {
        add_guarded(&last);
        guarded_by_another++;
    }

    return 0;
}

/*
 * A child started and waited for; with kill, ended from here first. The
 * command line is each call's own: the spawner and the killer start children
 * at once, and a shared one could give either's child the other's part.
 */
static unsigned long run_child(char part, int kill)
{
    char line[] = "APP.EXE /child ?";
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = 0;
    unsigned long i;

    for (i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    line[sizeof(line) - 2] = part;
    if (!CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process)) {
        return 0;
    }
    if (kill) {
        Sleep(20);
        TerminateProcess(process.hProcess, KILLED_CODE);
    }
    WaitForSingleObject(process.hProcess, INFINITE);
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    return code;
}

static unsigned long __stdcall spawner(void *argument)
{
    unsigned long round;

    (void) argument;

    for (round = 0; round < CHILDREN; round++) {
        if (run_child('e', 0) != CHILD_CODE) {
            return 0;
        }
    }
    set_bit(APP_TORTURE_CHILDREN);

    return 0;
}

static unsigned long __stdcall killer(void *argument)
{
    unsigned long round;

    (void) argument;

    for (round = 0; round < CHILDREN; round++) {
        if (run_child('s', 1) != KILLED_CODE) {
            return 0;
        }
    }
    set_bit(APP_TORTURE_KILLS);

    return 0;
}

static unsigned long __stdcall watcher(void *argument)
{
    unsigned long own = GetCurrentThreadId();
    unsigned long looks = 0;

    (void) argument;

    while (!all_done) {
        if (*RUNNING_THREAD != own) {
            return 0;
        }
        looks++;
    }
    if (looks != 0) {
        set_bit(APP_TORTURE_RUNNING);
    }

    return 0;
}

static char child_part(void)
{
    const char *line = GetCommandLineA();

    for (; *line != '\0'; line++) {
        if (line[0] == '/' && line[1] == 'c' && line[2] == 'h' && line[3] == 'i' &&
            line[4] == 'l' && line[5] == 'd' && line[6] == ' ') {
            return line[7];
        }
    }

    return 0;
}

static void *start(unsigned long(__stdcall *routine)(void *))
{
    return CreateThread(0, 0, routine, 0, 0, 0);
}

void mainCRTStartup(void)
{
    char part = child_part();
    void *threads[8];
    void *watching;
    unsigned long count = 0;
    unsigned long meetings = 0;
    unsigned long last = 0;
    unsigned long added = 0;
    unsigned long round;
    unsigned long i;

    if (part == 'e') {
        ExitProcess(CHILD_CODE);
    }
    if (part == 's') {
        for (;;) {
        }
    }

    copy_source = (char *) VirtualAlloc(0, BLOCK, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    ping = CreateEventA(0, 0, 0, 0);
    pong = CreateEventA(0, 0, 0, 0);
    InitializeCriticalSection(&section);
    if (copy_source == 0 || ping == 0 || pong == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    for (i = 0; i < BLOCK; i++) {
        copy_source[i] = 0x5A;
    }

    watching = start(watcher);
    threads[count++] = start(allocator);
    threads[count++] = start(mover);
    threads[count++] = start(incrementer);
    threads[count++] = start(own_incrementer);
    threads[count++] = start(ponger);
    threads[count++] = start(spawner);
    threads[count++] = start(killer);

    /* This thread pings, and then counts beside another. */
    for (round = 0; round < ROUNDS; round++) {
        SetEvent(ping);
        while (WaitForSingleObject(pong, 10) == WAIT_TIMEOUT) {
        }
    }
    set_bit(APP_TORTURE_EVENTS);
    threads[count++] = start(guarded_counter);
    while (meetings < GUARDED_MEETINGS && added < GUARDED_MOST) {
        meetings += (unsigned long) add_guarded(&last);
        added++;
    }
    guarded_done = 1;

    for (i = 0; i < count; i++) {
        if (threads[i] != 0) {
            WaitForSingleObject(threads[i], INFINITE);
            CloseHandle(threads[i]);
        }
    }
    all_done = 1;
    WaitForSingleObject(watching, INFINITE);
    CloseHandle(watching);

    if ((unsigned long) counted == INCREMENTS + own_increments && own_increments != 0) {
        set_bit(APP_TORTURE_INTERLOCKED);
    }
    if (guarded == added + guarded_by_another && meetings == GUARDED_MEETINGS) {
        set_bit(APP_TORTURE_SECTIONS);
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
