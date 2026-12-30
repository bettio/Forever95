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
 * done, once. Neither goes on before the other has done its part, for a busy
 * machine may let one of them sleep for longer than it asked. An addition with a carry whose store is refused has that carry
 * again when it is done anew; a right that another thread has given counts at
 * once; and there is nothing for it in a closed page, nor past the program's own
 * memory, neither where an emulator is nor where the kernel has its own, of
 * which alone the fault says that it is there; what goes over the last of all
 * addresses is refused for its page, and not for its segment. A bit of the exit
 * code each.
 */

#define THREADS_FIRST_CONTROL 0x01U
#define THREADS_OTHER_CONTROL 0x02U
#define THREADS_STACK_GREW 0x04U
#define THREADS_COUNT_KEPT 0x08U
#define THREADS_PAGE_TAKEN 0x10U
#define THREADS_CARRY_KEPT 0x20U
#define THREADS_RIGHT_GIVEN 0x40U
#define THREADS_NOTHING_BEYOND 0x80U
#define THREADS_NOTHING_OVER_THE_END 0x100U

#define CONTROL_FIRST 0x037FU
#define CONTROL_OTHER 0x027FU
#define PAGE_SIZE 0x1000UL
#define PAGE_NOACCESS 0x01UL
#define PAGE_READONLY 0x02UL
#define PAGE_READWRITE 0x04UL
#define MEM_COMMIT 0x1000UL
#define MEM_RESERVE 0x2000UL
#define INFINITE 0xFFFFFFFFUL
#define EXCEPTION_ACCESS_VIOLATION 0xC0000005UL
#define CONTINUE_EXECUTION 0
#define CONTINUE_SEARCH 1

#define TIMES 12
#define TICK 15UL
/* Some seconds, for what never comes. */
#define WAITS_MOST 200
#define FRAME_SIZE 0x1000
#define FRAMES 40
/* Where an emulator is, in a kernel that has one (w32host_call.h), and where a thread's own is. */
#define EMULATOR 0xA0000000UL
#define EMULATOR_THREAD 0xA0405000UL
/* Where the page is, one more, and the machine's memory as the kernel has it. */
#define PAGE_AT 0x50000000UL
#define READ_ONLY_AT 0x50010000UL
#define KERNEL_MEMORY 0xC0000000UL
/* Of a dword whose other half would be at 0. */
#define OVER_THE_END 0xFFFFFFFEUL
/* mov al, [edx], and mov eax, [edx]. */
#define LOAD_SIZE 2UL
#define CONTEXT_EIP 46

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
static volatile int is_given;
static volatile int opens_page;
static volatile unsigned long faults;
static volatile unsigned long refused_at;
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

/* A tick at least, and until @p number is no longer @p value. */
static void wait_while(const volatile unsigned long *number, unsigned long value)
{
    int waits = 0;

    do {
        Sleep(TICK);
        waits++;
    } while (*number == value && waits < WAITS_MOST);
}

static unsigned long __stdcall take_page(void *parameter)
{
    unsigned long before;

    (void) parameter;
    if (control_word() == CONTROL_OTHER) {
        bits |= THREADS_OTHER_CONTROL;
    }
    for (unsigned long time = 0; time < TIMES; time++) {
        wait_while(page, *page);
        is_closed = 1;
        VirtualProtect((void *) page, PAGE_SIZE, PAGE_NOACCESS, &before);
        wait_while(&faults, time);
        VirtualProtect((void *) page, PAGE_SIZE, PAGE_READWRITE, &before);
        is_closed = 0;
    }
    is_over = 1;

    return reach_down(FRAMES);
}

static unsigned long __stdcall give_right(void *parameter)
{
    unsigned long before;

    (void) parameter;
    Sleep(TICK);
    VirtualProtect((void *) READ_ONLY_AT, PAGE_SIZE, PAGE_READWRITE, &before);
    is_given = 1;

    return 0;
}

/* The instruction begins again when the page is back. */
static int __cdecl on_fault(const Record *record, void *frame, void *context, void *dispatcher)
{
    unsigned long before;

    (void) frame;
    (void) context;
    (void) dispatcher;
    if (record->code != EXCEPTION_ACCESS_VIOLATION ||
        record->information[1] - (unsigned long) page >= PAGE_SIZE) {
        return CONTINUE_SEARCH;
    }
    faults++;
    if (opens_page) {
        VirtualProtect((void *) page, PAGE_SIZE, PAGE_READWRITE, &before);
    }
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

/* The page is only read when the sum is to be stored, and its handler opens it then. */
static int is_carry_kept(void)
{
    unsigned long before;

    page[1] = 5;
    opens_page = 1;
    VirtualProtect((void *) page, PAGE_SIZE, PAGE_READONLY, &before);
    __asm__ __volatile__("pushl %2\n\t"
                         "pushl %%fs:0\n\t"
                         "movl %%esp, %%fs:0\n\t"
                         "stc\n\t"
                         "adcl %0, 4(%1)\n\t"
                         "popl %%fs:0\n\t"
                         "addl $4, %%esp"
                         :
                         : "c"(0xFFFFFFF0UL), "d"(page), "a"(on_fault)
                         : "memory", "cc");
    opens_page = 0;

    return page[1] == 0xFFFFFFF6UL;
}

/* A page that was never more than read is read over and over, and written as soon as it may be. */
static int is_right_seen(void)
{
    volatile unsigned long *const fresh = (volatile unsigned long *) READ_ONLY_AT;
    unsigned long faults_before = faults;
    void *thread;

    if (VirtualAlloc((void *) READ_ONLY_AT, PAGE_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READONLY) ==
        0) {
        return 0;
    }
    (void) fresh[0];
    thread = CreateThread(0, 0, give_right, 0, 0, 0);
    while (!is_given) {
        (void) fresh[0];
    }
    fresh[2] = 7;
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);

    return fresh[2] == 7 && faults == faults_before;
}

static int __cdecl on_nothing(const Record *record, void *frame, void *context, void *dispatcher)
{
    (void) frame;
    (void) dispatcher;
    if (record->code != EXCEPTION_ACCESS_VIOLATION) {
        return CONTINUE_SEARCH;
    }
    faults++;
    refused_at = record->information[1];
    ((unsigned long *) context)[CONTEXT_EIP] += LOAD_SIZE;

    return CONTINUE_EXECUTION;
}

static int is_nothing_at(unsigned long address)
{
    unsigned long faults_before = faults;

    __asm__ __volatile__("pushl %1\n\t"
                         "pushl %%fs:0\n\t"
                         "movl %%esp, %%fs:0\n\t"
                         ".byte 0x8A, 0x02\n\t"
                         "popl %%fs:0\n\t"
                         "addl $4, %%esp"
                         :
                         : "d"(address), "c"(on_nothing)
                         : "eax", "memory", "cc");

    return faults == faults_before + 1;
}

static int is_nothing_over_the_end(void)
{
    __asm__ __volatile__("pushl %1\n\t"
                         "pushl %%fs:0\n\t"
                         "movl %%esp, %%fs:0\n\t"
                         ".byte 0x8B, 0x02\n\t"
                         "popl %%fs:0\n\t"
                         "addl $4, %%esp"
                         :
                         : "d"(OVER_THE_END), "c"(on_nothing)
                         : "eax", "memory", "cc");

    return refused_at == OVER_THE_END;
}

static int is_closed_page_nothing(void)
{
    unsigned long faults_before = faults;
    unsigned long before;
    int is_nothing;

    VirtualProtect((void *) page, PAGE_SIZE, PAGE_NOACCESS, &before);
    is_nothing = is_nothing_at(PAGE_AT);
    VirtualProtect((void *) page, PAGE_SIZE, PAGE_READWRITE, &before);

    return is_nothing && page[0] != 0 && faults == faults_before + 1;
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
    page = VirtualAlloc((void *) PAGE_AT, PAGE_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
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
    if (page != 0 && is_carry_kept()) {
        bits |= THREADS_CARRY_KEPT;
    }
    if (page != 0 && is_right_seen()) {
        bits |= THREADS_RIGHT_GIVEN;
    }
    if (page != 0 && is_closed_page_nothing() && is_nothing_at(EMULATOR) && is_nothing_at(EMULATOR_THREAD) && is_nothing_at(KERNEL_MEMORY)) {
        bits |= THREADS_NOTHING_BEYOND;
    }
    if (is_nothing_over_the_end()) {
        bits |= THREADS_NOTHING_OVER_THE_END;
    }
    if (reach_down(FRAMES) == wanted) {
        bits |= THREADS_STACK_GREW;
    }
    ExitProcess(bits);
}
