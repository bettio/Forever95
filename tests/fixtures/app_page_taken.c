/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling
 * of the API it calls.
 */

/*
 * What a processor owes the threads of one program. Each starts with the x87's
 * control word that Windows 95 gives it (Q59X87), and its stack grows as it is
 * reached. And while one thread counts in a page, another closes and opens it,
 * woken by the clock in the middle of the count: the first addition after each
 * closing is a fault, one and no more, and once the page is open again it is
 * done, once. A bit of the exit code each.
 */

#define THREADS_FIRST_CONTROL 0x01U
#define THREADS_OTHER_CONTROL 0x02U
#define THREADS_STACK_GREW 0x04U
#define THREADS_COUNT_KEPT 0x08U
#define THREADS_PAGE_TAKEN 0x10U

#define CONTROL_FIRST 0x037FU
#define CONTROL_OTHER 0x027FU
#define PAGE_SIZE 0x1000UL
#define PAGE_NOACCESS 0x01UL
#define PAGE_READWRITE 0x04UL
#define MEM_COMMIT 0x1000UL
#define INFINITE 0xFFFFFFFFUL
#define EXCEPTION_ACCESS_VIOLATION 0xC0000005UL
#define CONTINUE_EXECUTION 0
#define CONTINUE_SEARCH 1

#define TIMES 12
#define TICK 15UL
#define FRAME_SIZE 0x1000
#define FRAMES 40

typedef unsigned long(__stdcall *ThreadProc)(void *parameter);

__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   ThreadProc lpStartAddress, void *lpParameter,
                                                   unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);
__declspec(dllimport) int __stdcall VirtualProtect(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flNewProtect,
                                                   unsigned long *lpflOldProtect);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);

typedef struct
{
    unsigned long code;
    unsigned long flags;
    void *record;
    unsigned long address;
    unsigned long parameters;
    unsigned long information[15];
} Record;

static volatile unsigned long *page;
static volatile int is_closed;
static volatile int is_over;
static volatile unsigned long faults;
static unsigned int bits;

static unsigned short control_word(void)
{
    unsigned short control;

    __asm__ __volatile__("fnstcw %0" : "=m"(control));

    return control;
}

/* Down through pages that nobody has touched, a frame each. */
static __attribute__((noinline)) unsigned long reach_down(int frames)
{
    volatile unsigned char room[FRAME_SIZE];

    room[0] = (unsigned char) frames;

    return frames == 0 ? 0 : reach_down(frames - 1) + room[0];
}

static unsigned long __stdcall take_page(void *parameter)
{
    unsigned long before;

    (void) parameter;
    if (control_word() == CONTROL_OTHER) {
        bits |= THREADS_OTHER_CONTROL;
    }
    for (int time = 0; time < TIMES; time++) {
        Sleep(TICK);
        is_closed = 1;
        VirtualProtect((void *) page, PAGE_SIZE, PAGE_NOACCESS, &before);
        Sleep(TICK);
        VirtualProtect((void *) page, PAGE_SIZE, PAGE_READWRITE, &before);
        is_closed = 0;
    }
    is_over = 1;

    return reach_down(FRAMES);
}

/* The instruction begins again when the page is back. */
static int __cdecl on_fault(const Record *record, void *frame, void *context, void *dispatcher)
{
    (void) frame;
    (void) context;
    (void) dispatcher;
    if (record->code != EXCEPTION_ACCESS_VIOLATION ||
        record->information[1] - (unsigned long) page >= PAGE_SIZE) {
        return CONTINUE_SEARCH;
    }
    faults++;
    while (is_closed) {
        Sleep(1);
    }

    return CONTINUE_EXECUTION;
}

/* @p times additions of one to the page's first number, under a handler. */
static void add(unsigned long times)
{
    __asm__ __volatile__("pushl %2\n\t"
                         "pushl %%fs:0\n\t"
                         "movl %%esp, %%fs:0\n\t"
                         "1:\n\t"
                         "incl (%1)\n\t"
                         "decl %0\n\t"
                         "jnz 1b\n\t"
                         "popl %%fs:0\n\t"
                         "addl $4, %%esp"
                         : "+c"(times)
                         : "d"(page), "a"(on_fault)
                         : "memory", "cc");
}

void mainCRTStartup(void)
{
    unsigned long added = 0;
    unsigned long wanted = 0;
    void *thread;

    if (control_word() == CONTROL_FIRST) {
        bits |= THREADS_FIRST_CONTROL;
    }
    for (int frame = 1; frame <= FRAMES; frame++) {
        wanted += (unsigned long) frame;
    }
    page = VirtualAlloc(0, PAGE_SIZE, MEM_COMMIT, PAGE_READWRITE);
    thread = CreateThread(0, 0, take_page, 0, 0, 0);
    if (page != 0 && thread != 0) {
        while (!is_over) {
            add(1000);
            added += 1000;
        }
        WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
        if (page[0] == added) {
            bits |= THREADS_COUNT_KEPT;
        }
    }
    if (faults == TIMES) {
        bits |= THREADS_PAGE_TAKEN;
    }
    if (reach_down(FRAMES) == wanted) {
        bits |= THREADS_STACK_GREW;
    }
    ExitProcess(bits);
}
