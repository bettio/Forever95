/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ADR-268: faults from 16-bit code reach the program's frames on the flat
 * stack its thread block names, as a VM host serves them. On a 16-bit stack,
 * INT 21h is C0000005 naming vector 13 and its gate's error 0x10A, CLI is
 * C0000096 and INT 3 a breakpoint past its byte, each read at CS's base; the
 * handler goes on past each. INT 30h there is no call but the #GP of a closed
 * gate, 0x182, at the instruction. A selector over the kernel's memory reads
 * and writes none of it: each is the page fault a flat pointer there would
 * raise, and a selector whose segment is not present is refused at its load,
 * vector 11 (ADR-333). A second thread spinning in 16-bit code has its
 * CS cleared by this one, is given the fault at its return, and goes on once
 * its handler puts the entry back. With LOST_CASE the thread block names a
 * flat stack outside the thread's own, and INT 21h ends the process.
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *hThread, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);

typedef struct
{
    unsigned long ExceptionCode;
    unsigned long ExceptionFlags;
    void *ExceptionRecord;
    void *ExceptionAddress;
    unsigned long NumberParameters;
    unsigned long ExceptionInformation[15];
} EXCEPTION_RECORD;

typedef struct
{
    unsigned long ContextFlags;
    unsigned long Debug[6];
    unsigned char FloatSave[112];
    unsigned long SegGs;
    unsigned long SegFs;
    unsigned long SegEs;
    unsigned long SegDs;
    unsigned long Edi;
    unsigned long Esi;
    unsigned long Ebx;
    unsigned long Edx;
    unsigned long Ecx;
    unsigned long Eax;
    unsigned long Ebp;
    unsigned long Eip;
    unsigned long SegCs;
    unsigned long EFlags;
    unsigned long Esp;
    unsigned long SegSs;
} CONTEXT;

typedef struct Frame
{
    struct Frame *next;
    void *handler;
} Frame;

#define CONTINUE_EXECUTION 0
#define CONTINUE_SEARCH 1
#define INFINITE 0xFFFFFFFFUL

#define SYSCALL_LDT_SET 0xF026UL
#define SYSCALL_LDT_CLEAR 0xF027UL
#define SYSCALL_FLAT_STACK_FIELD 0xF028UL
#define FLAT_STACK_OFFSET 0xFFCUL

#define SELECTOR(index) (((index) << 3) | 7UL)
#define CODE_INDEX 1UL
#define DATA_INDEX 2UL
#define STACK_INDEX 3UL
#define KERNEL_INDEX 4UL
#define ABSENT_INDEX 5UL
#define SPIN_INDEX 9UL
#define CODE_SELECTOR SELECTOR(CODE_INDEX)
#define DATA_SELECTOR SELECTOR(DATA_INDEX)
#define STACK_SELECTOR SELECTOR(STACK_INDEX)
#define ABSENT_SELECTOR SELECTOR(ABSENT_INDEX)
#define SPIN_SELECTOR SELECTOR(SPIN_INDEX)

#define CODE16 0xFAUL
#define DATA16 0xF2UL
#define DATA16_ABSENT 0x72UL

/* The direct map, where every process's directory has the kernel's pages (ADR-052). */
#define KERNEL_MEMORY 0xC0000000UL

#define STACK16_SIZE 0x400UL
#define NOT_PRESENT 11UL
#define GENERAL_PROTECTION 13UL
#define PAGE_FAULT 14UL
/* A page fault's error code: ring 3's, the page there, a write's too. */
#define READ_REFUSED 5UL
#define WRITE_REFUSED 7UL
#define INT21_GATE_ERROR 0x10AUL
#define BREAKPOINT_GATE_ERROR 0x1AUL
#define SYSCALL_GATE_ERROR 0x182UL
#define MARK 0x5A5AU
#define SPIN_EXIT 0x16UL

typedef struct
{
    unsigned long selector;
    unsigned long count;
    unsigned long low;
    unsigned long high;
} SetRequest;

/*
 * The 16-bit code, in the data section, where check-i386's 32-bit reading does
 * not look. serve16, with the data selector in DX and a stack selector in CX,
 * moves to the 16-bit stack, takes INT 21h, CLI, INT 3 and INT 30h, reads and
 * writes through the selector over the kernel (index 4) and loads the one that
 * is not present (index 5), marks that it went on, and comes back on the flat
 * stack; spin16 waits through the data selector for the word after the mark to
 * be set.
 */
__asm__(".data\n"
        ".p2align 4\n"
        ".globl _code16\n"
        "_code16:\n"
        ".code16\n"
        "    pushw %ds\n"
        "    movw %dx, %ds\n"
        "    movl %esp, %ds:4\n"
        "    movw %ss, %ds:8\n"
        "    movw %cx, %ss\n"
        "    movw $0x400, %sp\n"
        ".globl _int21_at\n"
        "_int21_at:\n"
        "    int $0x21\n"
        ".globl _cli_at\n"
        "_cli_at:\n"
        "    cli\n"
        ".globl _int3_at\n"
        "_int3_at:\n"
        "    int3\n"
        "    movl $0xF007, %eax\n"
        ".globl _gate_at\n"
        "_gate_at:\n"
        "    int $0x30\n"
        "    movw $0x27, %ax\n"
        "    movw %ax, %es\n"
        ".globl _kernel_read_at\n"
        "_kernel_read_at:\n"
        "    movw %es:0, %ax\n"
        ".globl _kernel_write_at\n"
        "_kernel_write_at:\n"
        "    movw %ax, %es:0\n"
        "    movw $0x2F, %ax\n"
        ".globl _absent_at\n"
        "_absent_at:\n"
        "    movw %ax, %es\n"
        "    xorw %ax, %ax\n"
        "    movw %ax, %es\n"
        "    movw $0x5A5A, %ds:0\n"
        "    lssl %ds:4, %esp\n"
        "    popw %ds\n"
        "    movw %cs, %ax\n"
        "    lretl\n"
        ".globl _spin16\n"
        "_spin16:\n"
        "    pushw %ds\n"
        "    movw %dx, %ds\n"
        "    movw $2, %bx\n"
        "1:  cmpw $0, (%bx)\n"
        "    je 1b\n"
        "    popw %ds\n"
        "    movw %cs, %ax\n"
        "    lretl\n"
        ".code32\n"
        ".globl _code16_end\n"
        "_code16_end:\n"
        ".text\n");

extern const unsigned char code16[];
extern const unsigned char int21_at[];
extern const unsigned char cli_at[];
extern const unsigned char int3_at[];
extern const unsigned char gate_at[];
extern const unsigned char kernel_read_at[];
extern const unsigned char kernel_write_at[];
extern const unsigned char absent_at[];
extern const unsigned char spin16[];
extern const unsigned char code16_end[];

/*
 * Names the flat stack in the thread block's word at @p field (64 bytes below
 * this frame, under all the 16-bit code pushes there, or @p named when it is
 * not 0), far-calls @p offset in @p selector's segment with the data selector
 * in DX and the stack's in CX, and names none again: what the 16-bit code
 * answers in AX.
 */
extern unsigned long call16(unsigned long field, unsigned long named, unsigned long selector,
                            unsigned long offset, unsigned long data, unsigned long stack);
__asm__(".text\n"
        ".globl _call16\n"
        "_call16:\n"
        "    pushl %ebp\n"
        "    movl %esp, %ebp\n"
        "    pushl %ebx\n"
        "    pushl %esi\n"
        "    pushl %edi\n"
        "    movl 8(%ebp), %eax\n"
        "    movl 12(%ebp), %ecx\n"
        "    testl %ecx, %ecx\n"
        "    jnz 1f\n"
        "    leal -64(%esp), %ecx\n"
        "1:  movl %ecx, (%eax)\n"
        "    movl 24(%ebp), %edx\n"
        "    movl 28(%ebp), %ecx\n"
        "    pushl 16(%ebp)\n"
        "    pushl 20(%ebp)\n"
        "    lcall *(%esp)\n"
        "    addl $8, %esp\n"
        "    movl 8(%ebp), %ecx\n"
        "    movl $0, (%ecx)\n"
        "    movzwl %ax, %eax\n"
        "    popl %edi\n"
        "    popl %esi\n"
        "    popl %ebx\n"
        "    popl %ebp\n"
        "    ret\n");

/* The data segment: the mark, the spin's flag, then the flat ESP and SS serve16 keeps. */
static volatile unsigned short marks[8];
static unsigned char stack16[STACK16_SIZE];

typedef struct
{
    unsigned long code;
    unsigned long parameters;
    unsigned long information[4];
    unsigned long cs;
    unsigned long ss;
    unsigned long ds;
    unsigned long eip;
    unsigned long sp;
} Seen;

static Seen seen[7];
static unsigned long taken;
static volatile unsigned long stale_seen;
static unsigned long spinner_field;

static unsigned long ldt_set_one(unsigned long index, unsigned long base, unsigned long limit,
                                 unsigned long access)
{
    SetRequest request;
    unsigned long answer = SYSCALL_LDT_SET;
    SetRequest *block = &request;

    request.selector = SELECTOR(index);
    request.count = 1;
    request.low = (limit & 0xFFFFUL) | (base << 16);
    request.high = ((base >> 16) & 0xFFUL) | (access << 8) | (limit & 0xF0000UL) |
                   (base & 0xFF000000UL);
    __asm__ __volatile__("int $0x30" : "+a"(answer), "+c"(block) : : "edx", "memory", "cc");

    return answer;
}

static unsigned long set_code(unsigned long index)
{
    return ldt_set_one(index, (unsigned long) code16, (unsigned long) (code16_end - code16) - 1UL,
                       CODE16);
}

static void ldt_clear(unsigned long selector)
{
    unsigned long answer = SYSCALL_LDT_CLEAR;
    unsigned long first = selector;
    unsigned long count = 1;

    __asm__ __volatile__("int $0x30" : "+a"(answer), "+c"(first), "+d"(count) : : "memory", "cc");
}

static unsigned long flat_stack_field(void)
{
    unsigned long answer = SYSCALL_FLAT_STACK_FIELD;

    __asm__ __volatile__("int $0x30" : "+a"(answer) : : "ecx", "edx", "memory", "cc");

    return answer;
}

static void push_frame(Frame *frame, void *handler)
{
    frame->handler = handler;
    __asm__ __volatile__("movl %%fs:0, %0" : "=r"(frame->next));
    __asm__ __volatile__("movl %0, %%fs:0" : : "r"(frame) : "memory");
}

static void pop_frame(const Frame *frame)
{
    __asm__ __volatile__("movl %0, %%fs:0" : : "r"(frame->next) : "memory");
}

/*
 * What a VM host would do: INT 21h served, CLI, INT 30h, the kernel's memory
 * and the absent segment skipped, INT 3 already past its byte.
 */
static unsigned long __cdecl serving_handler(EXCEPTION_RECORD *record, Frame *frame,
                                             CONTEXT *context, void *dispatcher)
{
    (void) frame;
    (void) dispatcher;

    if (taken < sizeof(seen) / sizeof(seen[0])) {
        Seen *note = &seen[taken++];

        note->code = record->ExceptionCode;
        note->parameters = record->NumberParameters;
        for (unsigned long index = 0; index < 4; index++) {
            note->information[index] = record->ExceptionInformation[index];
        }
        note->cs = context->SegCs;
        note->ss = context->SegSs;
        note->ds = context->SegDs;
        note->eip = context->Eip;
        note->sp = context->Esp & 0xFFFFUL;
    }

    if (record->ExceptionCode == 0xC0000005UL &&
        (record->ExceptionInformation[3] == INT21_GATE_ERROR ||
         record->ExceptionInformation[3] == SYSCALL_GATE_ERROR ||
         record->ExceptionInformation[2] == NOT_PRESENT)) {
        context->Eip += 2;
    } else if (record->ExceptionCode == 0xC0000005UL &&
               record->ExceptionInformation[2] == PAGE_FAULT) {
        context->Eip += 4;
    } else if (record->ExceptionCode == 0xC0000096UL) {
        context->Eip += 1;
    } else if (record->ExceptionCode != 0x80000003UL) {
        return CONTINUE_SEARCH;
    }

    return CONTINUE_EXECUTION;
}

static int fault_right(const Seen *note, unsigned long code, unsigned long vector,
                       unsigned long error, const void *at)
{
    return note->code == code && note->parameters == 4 && note->information[2] == vector &&
           note->information[3] == error && note->cs == CODE_SELECTOR &&
           note->ss == STACK_SELECTOR && note->ds == DATA_SELECTOR &&
           note->eip == (unsigned long) ((const unsigned char *) at - code16) &&
           note->sp == STACK16_SIZE;
}

static int seen_right(const Seen *note, unsigned long code, unsigned long error, const void *at)
{
    return fault_right(note, code, GENERAL_PROTECTION, error, at);
}

/* Refused by the page, at the kernel's address, a read and then a write. */
static int kernel_right(const Seen *read, const Seen *write)
{
    return fault_right(read, 0xC0000005UL, PAGE_FAULT, READ_REFUSED, kernel_read_at) &&
           read->information[0] == 0 && read->information[1] == KERNEL_MEMORY &&
           fault_right(write, 0xC0000005UL, PAGE_FAULT, WRITE_REFUSED, kernel_write_at) &&
           write->information[0] == 1 && write->information[1] == KERNEL_MEMORY;
}

/* The entry is back, so the thread goes on where it was. */
static unsigned long __cdecl stale_handler(EXCEPTION_RECORD *record, Frame *frame,
                                           CONTEXT *context, void *dispatcher)
{
    (void) frame;
    (void) dispatcher;

    if (record->ExceptionCode == 0xC0000005UL && record->NumberParameters == 4 &&
        record->ExceptionInformation[2] == GENERAL_PROTECTION &&
        record->ExceptionInformation[3] == (SPIN_SELECTOR & ~3UL) &&
        context->SegCs == SPIN_SELECTOR && set_code(SPIN_INDEX) == 0) {
        stale_seen = 1;
        return CONTINUE_EXECUTION;
    }

    return CONTINUE_SEARCH;
}

static unsigned long __stdcall spin_thread(void *unused)
{
    Frame frame;
    unsigned long answer;

    (void) unused;
    spinner_field = flat_stack_field();
    push_frame(&frame, stale_handler);
    answer = call16(spinner_field, 0, SPIN_SELECTOR, (unsigned long) (spin16 - code16),
                    DATA_SELECTOR, 0);
    pop_frame(&frame);

    return answer == SPIN_SELECTOR ? SPIN_EXIT : 0;
}

static int stale_cs_right(void)
{
    unsigned long code = 0;
    void *thread;

    if (set_code(SPIN_INDEX) != 0) {
        return 0;
    }
    marks[1] = 0;
    thread = CreateThread(0, 0, spin_thread, 0, 0, 0);
    if (thread == 0) {
        return 0;
    }
    Sleep(50);
    ldt_clear(SPIN_SELECTOR);
    Sleep(50);
    marks[1] = 1;
    WaitForSingleObject(thread, INFINITE);
    GetExitCodeThread(thread, &code);
    CloseHandle(thread);

    return code == SPIN_EXIT && stale_seen;
}

/* The word is in the thread block's page, past what FS reaches, and each thread has its own. */
static int field_right(unsigned long field, unsigned long first_value)
{
    const unsigned long *block = (const unsigned long *) (field - FLAT_STACK_OFFSET);
    unsigned long high;
    unsigned long low;

    __asm__ __volatile__("movl %%fs:4, %0" : "=r"(high));
    __asm__ __volatile__("movl %%fs:8, %0" : "=r"(low));

    return (field & 0xFFFUL) == FLAT_STACK_OFFSET && first_value == 0 && block[1] == high &&
           block[2] == low && spinner_field != 0 && spinner_field != field;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long field = flat_stack_field();
    unsigned long first_value = *(volatile unsigned long *) field;
    unsigned long answer;
    Frame frame;

    if (set_code(CODE_INDEX) != 0 ||
        ldt_set_one(DATA_INDEX, (unsigned long) marks, sizeof(marks) - 1UL, DATA16) != 0 ||
        ldt_set_one(STACK_INDEX, (unsigned long) stack16, STACK16_SIZE - 1UL, DATA16) != 0 ||
        ldt_set_one(KERNEL_INDEX, KERNEL_MEMORY, 0xFFFFUL, DATA16) != 0 ||
        ldt_set_one(ABSENT_INDEX, (unsigned long) marks, sizeof(marks) - 1UL, DATA16_ABSENT) != 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    push_frame(&frame, serving_handler);
#ifdef LOST_CASE
    answer = call16(field, (unsigned long) &taken, CODE_SELECTOR, 0, DATA_SELECTOR,
                    STACK_SELECTOR);
#else
    answer = call16(field, 0, CODE_SELECTOR, 0, DATA_SELECTOR, STACK_SELECTOR);
#endif
    pop_frame(&frame);

    if (seen_right(&seen[0], 0xC0000005UL, INT21_GATE_ERROR, int21_at) &&
        seen[0].information[0] == 0 && seen[0].information[1] == 0xFFFFFFFFUL) {
        checks |= APP_LDTF_INT21;
    }
    if (seen_right(&seen[1], 0xC0000096UL, 0, cli_at)) {
        checks |= APP_LDTF_PRIVILEGED;
    }
    if (seen_right(&seen[2], 0x80000003UL, BREAKPOINT_GATE_ERROR, int3_at + 1)) {
        checks |= APP_LDTF_BREAKPOINT;
    }
    if (seen_right(&seen[3], 0xC0000005UL, SYSCALL_GATE_ERROR, gate_at) &&
        seen[3].information[0] == 0 && seen[3].information[1] == 0xFFFFFFFFUL) {
        checks |= APP_LDTF_GATE;
    }
    if (kernel_right(&seen[4], &seen[5])) {
        checks |= APP_LDTF_KERNEL;
    }
    if (fault_right(&seen[6], 0xC0000005UL, NOT_PRESENT, ABSENT_SELECTOR & ~3UL, absent_at)) {
        checks |= APP_LDTF_ABSENT;
    }
    if (answer == CODE_SELECTOR && marks[0] == MARK && taken == 7) {
        checks |= APP_LDTF_WENT_ON;
    }
    if (stale_cs_right()) {
        checks |= APP_LDTF_STALE_CS;
    }
    if (field_right(field, first_value)) {
        checks |= APP_LDTF_FIELD;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
