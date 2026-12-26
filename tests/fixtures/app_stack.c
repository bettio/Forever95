/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * k32.stack: a thread's stack is as large as the program's header asks for,
 * two megabytes here, or as CreateThread is asked where that is more, and has
 * its pages as they are reached, by the program or by a call on its behalf
 * (Q125STK). It reports through its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall VirtualQuery(const void *lpAddress, void *lpBuffer,
                                                           unsigned long dwLength);
__declspec(dllimport) unsigned int __stdcall GetSystemDirectoryA(char *lpBuffer,
                                                                 unsigned int uSize);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);

typedef struct
{
    char *BaseAddress;
    char *AllocationBase;
    unsigned long AllocationProtect;
    unsigned long RegionSize;
    unsigned long State;
    unsigned long Protect;
    unsigned long Type;
} MEMORY_BASIC_INFORMATION;

#define MEM_COMMIT 0x1000UL
#define MEM_RESERVE 0x2000UL
#define PAGE_NOACCESS 0x01UL
#define PAGE_READWRITE 0x04UL
#define EXCEPTION_ACCESS_VIOLATION 0xC0000005UL
#define EXCEPTION_STACK_OVERFLOW 0xC00000FDUL
#define PAGE 4096UL
#define MARGIN 0x10000UL
#define MEGABYTE 0x100000UL
/* What the linker writes into a header that is told nothing. */
#define HEADER_RESERVE (2UL * MEGABYTE)
#define FRAME 3000UL

static unsigned long fs_word(unsigned long offset)
{
    unsigned long value;

    __asm__ __volatile__("movl %%fs:(%1), %0" : "=r"(value) : "r"(offset));

    return value;
}

/*
 * How large the calling thread's stack is: up to the end the thread block
 * names, from 64 KB above where its allocation begins, as much of which is
 * left free past the end too.
 */
static unsigned long stack_size(void)
{
    MEMORY_BASIC_INFORMATION info;
    MEMORY_BASIC_INFORMATION past;
    unsigned long top = fs_word(4);

    if (VirtualQuery(&info, &info, sizeof(info)) == 0 ||
        VirtualQuery((const void *) top, &past, sizeof(past)) == 0 ||
        past.AllocationBase != info.AllocationBase || past.State != MEM_RESERVE ||
        past.RegionSize != MARGIN || info.AllocationProtect != PAGE_NOACCESS) {
        return 0;
    }

    return top - (unsigned long) info.AllocationBase - MARGIN;
}

/* Whether a page has a state, and where it is there, that protection. */
static int page_is(unsigned long address, unsigned long state, unsigned long protect)
{
    MEMORY_BASIC_INFORMATION info;

    return VirtualQuery((const void *) address, &info, sizeof(info)) != 0 && info.State == state &&
           (state != MEM_COMMIT || info.Protect == protect);
}

/*
 * Down to @p bytes of stack in frames of some 3 KB, each with a mark of its
 * own that is there again on the way back. A frame that small touches no page
 * for its own sake: the next one is reached by whatever is written first.
 */
static __attribute__((noinline)) int deep(unsigned long bytes, unsigned long depth)
{
    volatile unsigned long marks[FRAME / sizeof(unsigned long)];
    int fine;

    marks[0] = depth;
    marks[FRAME / sizeof(unsigned long) - 1] = ~depth;
    fine = fs_word(4) - app_stack_pointer() >= bytes || deep(bytes, depth + 1);

    return fine && marks[0] == depth && marks[FRAME / sizeof(unsigned long) - 1] == ~depth;
}

/* A call that writes into a page of the stack that nobody has touched. */
static int buffer_reached(unsigned long below)
{
    char *buffer = (char *) (((fs_word(8) - below) & ~(PAGE - 1UL)) + 16UL);
    char directory[64];
    unsigned int wanted = GetSystemDirectoryA(directory, sizeof(directory));
    unsigned int length = GetSystemDirectoryA(buffer, sizeof(directory));

    return wanted != 0 && length == wanted && app_bytes_equal(buffer, directory, length + 1) &&
           fs_word(8) <= (unsigned long) buffer;
}

typedef struct
{
    unsigned long size;
    int deep;
} Worker;

static unsigned long __stdcall worker(void *parameter)
{
    Worker *self = parameter;

    self->size = stack_size();
    self->deep = deep(self->size - 0x20000UL, 0);

    return 0;
}

/* A thread created with @p asked has a stack of @p wanted, and can use it. */
static int thread_has(unsigned long asked, unsigned long wanted)
{
    Worker self = {0, 0};
    void *thread = CreateThread(0, asked, worker, &self, 0, 0);

    if (thread == 0) {
        return 0;
    }
    WaitForSingleObject(thread, 0xFFFFFFFFUL);
    CloseHandle(thread);

    return self.size == wanted && self.deep;
}

/* An exception record and the three registers of a context that a way back needs. */
typedef struct
{
    unsigned long ExceptionCode;
    unsigned long ExceptionFlags;
    void *ExceptionRecord;
    void *ExceptionAddress;
    unsigned long NumberParameters;
    unsigned long ExceptionInformation[15];
} EXCEPTION_RECORD;

#define CONTEXT_EBP (0xB4 / 4)
#define CONTEXT_EIP (0xB8 / 4)
#define CONTEXT_ESP (0xC4 / 4)
#define EXCEPTION_CONTINUE_EXECUTION 0

/* What the guarded call keeps for the way back, its frame in the exception chain first. */
typedef struct
{
    void *previous;
    void *handler;
    unsigned long esp;
    unsigned long ebp;
    unsigned long eip;
    unsigned long code;
    unsigned long flags;
    unsigned long parameters;
    unsigned long kind;
    unsigned long address;
    unsigned long limit;
} Guard;

static int __cdecl handler(EXCEPTION_RECORD *record, Guard *guard, unsigned long *context,
                           void *dispatcher)
{
    (void) dispatcher;
    guard->code = record->ExceptionCode;
    guard->flags = record->ExceptionFlags;
    guard->parameters = record->NumberParameters;
    guard->kind = record->ExceptionInformation[0];
    guard->address = record->ExceptionInformation[1];
    guard->limit = fs_word(8);
    context[CONTEXT_EBP] = guard->ebp;
    context[CONTEXT_ESP] = guard->esp;
    context[CONTEXT_EIP] = guard->eip;

    return EXCEPTION_CONTINUE_EXECUTION;
}

/* @p call made with a frame of the exception chain over it; back here whether it returns or faults. */
static __attribute__((noinline)) void guarded(Guard *guard, void (*call)(void *), void *argument)
{
    void *frame = guard;

    guard->handler = (void *) handler;
    guard->code = 0;
    __asm__ __volatile__("pushl %%ebx\n\t"
                         "pushl %%esi\n\t"
                         "pushl %%edi\n\t"
                         "movl %%esp, 8(%0)\n\t"
                         "movl %%ebp, 12(%0)\n\t"
                         "movl $1f, 16(%0)\n\t"
                         "movl %%fs:0, %%ecx\n\t"
                         "movl %%ecx, 0(%0)\n\t"
                         "movl %0, %%fs:0\n\t"
                         "pushl %2\n\t"
                         "call *%1\n\t"
                         "addl $4, %%esp\n"
                         "1:\n\t"
                         "movl %%fs:0, %%eax\n\t"
                         "movl (%%eax), %%ecx\n\t"
                         "movl %%ecx, %%fs:0\n\t"
                         "popl %%edi\n\t"
                         "popl %%esi\n\t"
                         "popl %%ebx"
                         : "+a"(frame), "+d"(call)
                         : "S"(argument)
                         : "ecx", "memory", "cc");
}

static void write_there(void *address)
{
    *(volatile unsigned long *) address = 1;
}

static void without_end(void *argument)
{
    volatile unsigned long marks[FRAME / sizeof(unsigned long)];

    marks[0] = (unsigned long) argument;
    without_end(argument);
    marks[1] = marks[0];
}

static Guard heard_by_other;
static Guard heard_of_end;
static unsigned long end_of_deep;

/* A frame of the exception chain counts only on the stack, so its answers are copied from there. */
static void keep(Guard *to, const Guard *from)
{
    for (unsigned long i = 0; i < sizeof(*to) / sizeof(unsigned long); i++) {
        ((volatile unsigned long *) to)[i] = ((const unsigned long *) from)[i];
    }
}

/* A write into the next page of the first thread's stack is this thread's fault. */
static unsigned long __stdcall other(void *next)
{
    Guard guard;

    guarded(&guard, write_there, next);
    keep(&heard_by_other, &guard);

    return 0;
}

/* All of its stack used up, heard of once, with a way back. */
static unsigned long __stdcall to_the_end(void *parameter)
{
    Guard guard;

    (void) parameter;
    end_of_deep = fs_word(4) - stack_size();
    guarded(&guard, without_end, 0);
    keep(&heard_of_end, &guard);

    return 0;
}

static int runs(unsigned long(__stdcall *start)(void *), void *parameter)
{
    void *thread = CreateThread(0, 0, start, parameter, 0, 0);

    return thread != 0 && WaitForSingleObject(thread, 0xFFFFFFFFUL) == 0 && CloseHandle(thread);
}

static int other_refused(void)
{
    unsigned long next = fs_word(8);

    return runs(other, (void *) next) && heard_by_other.code == EXCEPTION_ACCESS_VIOLATION &&
           heard_by_other.kind == 1 && heard_by_other.address == next && fs_word(8) == next;
}

static int end_heard(void)
{
    return runs(to_the_end, 0) && heard_of_end.code == EXCEPTION_STACK_OVERFLOW &&
           heard_of_end.flags == 0 && heard_of_end.parameters == 2 && heard_of_end.kind == 1 &&
           heard_of_end.address - end_of_deep - PAGE < PAGE && heard_of_end.limit == end_of_deep;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long first = fs_word(8);

    if (stack_size() == HEADER_RESERVE) {
        checks |= APP_STACK_HEADER;
    }
    if (first > fs_word(4) - 0x10000UL && first < app_stack_pointer() &&
        page_is(first + PAGE, MEM_COMMIT, PAGE_READWRITE) &&
        page_is(first, MEM_COMMIT, PAGE_NOACCESS) && page_is(first - PAGE, MEM_RESERVE, 0)) {
        checks |= APP_STACK_RESERVED;
    }
    if (buffer_reached(PAGE) && buffer_reached(5UL * PAGE)) {
        checks |= APP_STACK_BUFFER;
    }
    if (deep(MEGABYTE, 0) && fs_word(8) <= fs_word(4) - MEGABYTE &&
        page_is(fs_word(4) - MEGABYTE, MEM_COMMIT, PAGE_READWRITE)) {
        checks |= APP_STACK_DEEP;
    }
    if (thread_has(0, HEADER_RESERVE) && thread_has(0x1000UL, HEADER_RESERVE) &&
        thread_has(HEADER_RESERVE + 0x80000UL, HEADER_RESERVE + 0x80000UL)) {
        checks |= APP_STACK_THREADS;
    }
    if (other_refused()) {
        checks |= APP_STACK_OTHER;
    }
    if (end_heard()) {
        checks |= APP_STACK_ENDS;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
