/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ADR-334: a VM host's protected-mode code, run through the process's own
 * descriptor table (SYSCALL_PROTECTED_RUN) until it faults or its deadline
 * comes. 32-bit and 16-bit code gives back every register it was given; what
 * privilege 3 refuses comes back as the fault it is, at the instruction; so
 * do a page fault with its address, a segment that is not present, a CS or SS
 * that cannot be run with and INT 30h; a step ends after one instruction; a
 * fault in flat code the guest jumped to ends the run too, and is not the
 * program's; two threads are in a run each at once. Each check is a bit of
 * the exit code (ADR-029).
 */
#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *hThread, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);

#define INFINITE 0xFFFFFFFFUL

#define SYSCALL_LDT_SET 0xF026UL
#define SYSCALL_PROTECTED_RUN 0xF033UL
#define EVENT_NOT_RUN 0UL
#define EVENT_FAULT 4UL
#define EVENT_STOPPED 5UL
#define STOPPED_DEADLINE 1UL

#define DEBUG 1UL
#define INVALID_OPCODE 6UL
#define NOT_PRESENT 11UL
#define STACK_FAULT 12UL
#define GENERAL_PROTECTION 13UL
#define PAGE_FAULT 14UL

/* What the gate of vector @p n, closed to privilege 3, raises. */
#define GATE_ERROR(n) (((n) << 3) | 2UL)

#define SELECTOR(index) (((index) << 3) | 7UL)
#define CODE32 SELECTOR(16UL)
#define CODE16 SELECTOR(17UL)
#define DATA32 SELECTOR(18UL)
#define STACK32 SELECTOR(19UL)
#define STACK16 SELECTOR(20UL)
#define FLAT_FROM_0 SELECTOR(21UL)
#define ABSENT_CODE SELECTOR(22UL)
#define ABSENT_DATA SELECTOR(23UL)
#define EMPTY SELECTOR(24UL)
#define KERNEL_CODE 0x08UL
#define FLAT_CODE 0x1BUL

/* The low doubleword's and the high one's fields. */
#define CODE_ACCESS 0xFAUL
#define DATA_ACCESS 0xF2UL
#define ABSENT 0x80UL
#define FLAGS_16BIT 0x0UL
#define FLAGS_32BIT 0x4UL
#define FLAGS_GRANULAR_32BIT 0xCUL

#define FLAG_TRAP 0x100UL
#define FLAG_IF 0x200UL
#define FLAG_OVERFLOW 0x800UL
/* Carry, parity, auxiliary, zero, sign, direction, overflow and NT. */
#define FLAGS_GIVEN 0x4CD5UL

#define STACK_SIZE 0x400UL
#define SPIN_MILLISECONDS 50UL
#define LATE_MILLISECONDS 100UL
#define LONG_MILLISECONDS 10000UL
#define THREAD_EXIT 0x16UL

typedef struct
{
    unsigned long eax, ebx, ecx, edx, esi, edi, ebp, esp, eip, eflags;
    unsigned short cs, ss, ds, es, fs, gs;
    unsigned long vector;
    unsigned long error;
    unsigned long address;
} Block;

/* The guest's code, in the data section, where check-i386's 32-bit reading does not look. */
__asm__(".data\n"
        ".p2align 4\n"
        ".globl _guest32, _g_int, _g_int3, _g_into, _g_cli, _g_sti, _g_hlt, _g_in, _g_out\n"
        ".globl _g_gate, _g_page, _g_absent, _g_step, _g_spin, _g_wait, _g_tell, _g_popf\n"
        ".globl _g_flat, _guest32_end\n"
        "_guest32:\n"
        "_g_int:    int $0x31\n"
        "_g_int3:   int3\n"
        "_g_into:   into\n"
        "_g_cli:    cli\n"
        "_g_sti:    sti\n"
        "_g_hlt:    hlt\n"
        "_g_in:     inb $0x60, %al\n"
        "_g_out:    outb %al, %dx\n"
        "_g_gate:   int $0x30\n"
        "_g_page:   movl %ds:0x1000, %eax\n"
        "_g_absent: movw %bx, %es\n"
        "_g_step:   nop\n"
        "           nop\n"
        "_g_spin:   jmp _g_spin\n"
        "_g_wait:   movl $1, 4(%ebx)\n"
        "1:         cmpl $0, (%ebx)\n"
        "           je 1b\n"
        "           hlt\n"
        "_g_tell:   cmpl $0, 4(%ebx)\n"
        "           je _g_tell\n"
        "           movl $1, (%ebx)\n"
        "           hlt\n"
        "_g_popf:   pushl %edx\n"
        "           popfl\n"
        "           hlt\n"
        "_g_flat:   ljmp $0x1B, $_flat_code\n"
        "_guest32_end:\n"
        "_flat_code: .byte 0x0F, 0x0B\n"
        ".p2align 4\n"
        ".globl _guest16, _h_int, _h_gate, _guest16_end\n"
        ".code16\n"
        "_guest16:\n"
        "_h_int:    int $0x21\n"
        "_h_gate:   int $0x30\n"
        "_guest16_end:\n"
        ".code32\n"
        ".globl _flat_code\n"
        ".text\n");

extern const unsigned char guest32[], g_int[], g_int3[], g_into[], g_cli[], g_sti[], g_hlt[];
extern const unsigned char g_in[], g_out[], g_gate[], g_page[], g_absent[], g_step[], g_spin[];
extern const unsigned char g_wait[], g_tell[], g_popf[], g_flat[], guest32_end[], flat_code[];
extern const unsigned char guest16[], h_int[], h_gate[], guest16_end[];

/* The words the two threads' runs pass each other, through the data segment. */
static volatile unsigned long words[4];
static unsigned char stack32[STACK_SIZE];
static unsigned char stack16[STACK_SIZE];
static unsigned char thread_stack[STACK_SIZE];

static unsigned long call(unsigned long id, void *argument, unsigned long until)
{
    unsigned long answer = id;
    void *block = argument;
    unsigned long deadline = until;

    __asm__ __volatile__("int $0x30" : "+a"(answer), "+c"(block), "+d"(deadline) : : "memory",
                         "cc");

    return answer;
}

static unsigned long run(Block *block)
{
    return call(SYSCALL_PROTECTED_RUN, block, GetTickCount() + LONG_MILLISECONDS);
}

static int set_entry(unsigned long selector, unsigned long base, unsigned long limit,
                     unsigned long access, unsigned long flags)
{
    unsigned long request[4];

    request[0] = selector;
    request[1] = 1;
    request[2] = (limit & 0xFFFFUL) | (base << 16);
    request[3] = ((base >> 16) & 0xFFUL) | (access << 8) | (limit & 0xF0000UL) | (flags << 20) |
                 (base & 0xFF000000UL);

    return call(SYSCALL_LDT_SET, request, 0) == 0;
}

static int table_made(void)
{
    return set_entry(CODE32, (unsigned long) guest32, (unsigned long) (guest32_end - guest32) - 1UL,
                     CODE_ACCESS, FLAGS_32BIT) &&
           set_entry(CODE16, (unsigned long) guest16, (unsigned long) (guest16_end - guest16) - 1UL,
                     CODE_ACCESS, FLAGS_16BIT) &&
           set_entry(DATA32, (unsigned long) words, sizeof(words) - 1UL, DATA_ACCESS, FLAGS_32BIT) &&
           set_entry(STACK32, 0, 0xFFFFFUL, DATA_ACCESS, FLAGS_GRANULAR_32BIT) &&
           set_entry(STACK16, (unsigned long) stack16, STACK_SIZE - 1UL, DATA_ACCESS, FLAGS_16BIT) &&
           set_entry(FLAT_FROM_0, 0, 0xFFFFFUL, DATA_ACCESS, FLAGS_GRANULAR_32BIT) &&
           set_entry(ABSENT_CODE, (unsigned long) guest32, 0xFFUL, CODE_ACCESS & ~ABSENT,
                     FLAGS_32BIT) &&
           set_entry(ABSENT_DATA, (unsigned long) words, 0xFFUL, DATA_ACCESS & ~ABSENT,
                     FLAGS_32BIT);
}

/* 32-bit code at @p at, on a 32-bit stack whose segment starts at 0, so ESP is an address. */
static void start_at(Block *block, const unsigned char *at)
{
    app_fill(block, 0, sizeof(*block));
    block->cs = CODE32;
    block->ss = STACK32;
    block->ds = DATA32;
    block->esp = (unsigned long) stack32 + STACK_SIZE;
    block->eip = (unsigned long) (at - guest32);
}

/* The run ended as @p vector with @p error, EIP at @p at. */
static int ended(const Block *block, unsigned long answer, unsigned long vector,
                 unsigned long error, const unsigned char *at)
{
    return answer == EVENT_FAULT && block->vector == vector && block->error == error &&
           block->cs == CODE32 && block->eip == (unsigned long) (at - guest32);
}

static int fault_at(const unsigned char *at, unsigned long eflags, unsigned long error)
{
    Block block;

    start_at(&block, at);
    block.eflags = eflags;

    unsigned long answer = run(&block);

    return ended(&block, answer, GENERAL_PROTECTION, error, at) && (block.eflags & FLAG_IF) == 0;
}

static int registers_right(void)
{
    Block block;
    Block before;

    start_at(&block, g_int);
    block.eax = 0x11111111UL;
    block.ebx = 0x22222222UL;
    block.ecx = 0x33333333UL;
    block.edx = 0x44444444UL;
    block.esi = 0x55555555UL;
    block.edi = 0x66666666UL;
    block.ebp = 0x77777777UL;
    block.eflags = FLAGS_GIVEN;
    block.es = STACK16;
    block.fs = FLAT_FROM_0;
    block.gs = CODE16;
    before = block;

    unsigned long answer = run(&block);
    const unsigned long *got = (const unsigned long *) &block;
    const unsigned long *given = (const unsigned long *) &before;
    int same = 1;

    /* The ten registers and the six segment ones. */
    for (unsigned long at = 0; at < 13; at++) {
        same = same && got[at] == given[at];
    }

    return same && ended(&block, answer, GENERAL_PROTECTION, GATE_ERROR(0x31UL), g_int);
}

/* Both widths, INT 3 and INTO among them, which their gates refuse as they refuse INT n. */
static int interrupts_right(void)
{
    Block block;

    start_at(&block, g_int);
    block.cs = CODE16;
    block.ss = STACK16;
    block.esp = STACK_SIZE;
    block.eip = (unsigned long) (h_int - guest16);

    unsigned long answer = run(&block);

    return answer == EVENT_FAULT && block.vector == GENERAL_PROTECTION &&
           block.error == GATE_ERROR(0x21UL) && block.cs == CODE16 &&
           block.eip == (unsigned long) (h_int - guest16) &&
           (block.esp & 0xFFFFUL) == STACK_SIZE && fault_at(g_int, 0, GATE_ERROR(0x31UL)) &&
           fault_at(g_int3, 0, GATE_ERROR(3UL)) && fault_at(g_into, FLAG_OVERFLOW, GATE_ERROR(4UL));
}

static int privileged_right(void)
{
    return fault_at(g_cli, FLAG_IF, 0) && fault_at(g_sti, 0, 0) && fault_at(g_hlt, 0, 0) &&
           fault_at(g_in, 0, 0) && fault_at(g_out, 0, 0);
}

/* INT 30h is no call from a program's own segments, whatever is in EAX. */
static int gate_right(void)
{
    Block block;

    start_at(&block, g_gate);
    block.cs = CODE16;
    block.ss = STACK16;
    block.esp = STACK_SIZE;
    block.eip = (unsigned long) (h_gate - guest16);

    return run(&block) == EVENT_FAULT && block.vector == GENERAL_PROTECTION &&
           block.error == GATE_ERROR(0x30UL) && block.eip == (unsigned long) (h_gate - guest16) &&
           fault_at(g_gate, 0, GATE_ERROR(0x30UL));
}

static int page_right(void)
{
    Block block;

    start_at(&block, g_page);
    block.ds = FLAT_FROM_0;

    unsigned long answer = run(&block);

    return ended(&block, answer, PAGE_FAULT, 4, g_page) && block.address == 0x1000UL;
}

/* A segment that is not present: at its load, and as the CS or SS a run is asked for. */
static int absent_right(void)
{
    Block block;

    start_at(&block, g_absent);
    block.ebx = ABSENT_DATA;

    int loaded = ended(&block, run(&block), NOT_PRESENT, ABSENT_DATA & ~3UL, g_absent);

    start_at(&block, g_int);
    block.cs = ABSENT_CODE;

    int code = run(&block) == EVENT_FAULT && block.vector == NOT_PRESENT &&
               block.error == (ABSENT_CODE & ~3UL) && block.cs == ABSENT_CODE;

    start_at(&block, g_int);
    block.ss = ABSENT_DATA;

    return loaded && code &&
           ended(&block, run(&block), STACK_FAULT, ABSENT_DATA & ~3UL, g_int);
}

static int refuses(unsigned long cs, unsigned long ss, unsigned long eip, unsigned long error)
{
    Block block;

    start_at(&block, g_int);
    block.cs = (unsigned short) cs;
    block.ss = (unsigned short) ss;
    block.eip = eip;

    return run(&block) == EVENT_FAULT && block.vector == GENERAL_PROTECTION &&
           block.error == error && block.cs == cs && block.ss == ss && block.eip == eip;
}

/* What no return to ring 3 could load ends the run before it starts, and never the machine. */
static int refused_right(void)
{
    unsigned long size = (unsigned long) (guest32_end - guest32);

    return refuses(0, STACK32, 0, 0) && refuses(KERNEL_CODE, STACK32, 0, KERNEL_CODE) &&
           refuses(DATA32, STACK32, 0, DATA32 & ~3UL) && refuses(EMPTY, STACK32, 0, EMPTY & ~3UL) &&
           refuses(CODE32, STACK32, size, 0) && refuses(CODE32, 0, 0, 0) &&
           refuses(CODE32, CODE32, 0, CODE32 & ~3UL) && refuses(CODE32, EMPTY, 0, EMPTY & ~3UL);
}

static int nulled_right(void)
{
    Block block;

    start_at(&block, g_int);
    block.ds = EMPTY;
    block.es = ABSENT_DATA;
    block.fs = KERNEL_CODE;
    block.gs = DATA32;

    return ended(&block, run(&block), GENERAL_PROTECTION, GATE_ERROR(0x31UL), g_int) &&
           block.ds == 0 && block.es == 0 && block.fs == 0 && block.gs == DATA32;
}

static int deadline_right(void)
{
    Block block;
    unsigned long until = GetTickCount() + SPIN_MILLISECONDS;

    start_at(&block, g_spin);
    block.esi = 0x22222222UL;
    if (call(SYSCALL_PROTECTED_RUN, &block, until) != EVENT_STOPPED) {
        return 0;
    }

    unsigned long now = GetTickCount();

    return block.vector == STOPPED_DEADLINE && block.cs == CODE32 &&
           block.eip == (unsigned long) (g_spin - guest32) && block.esi == 0x22222222UL &&
           (long) (now - until) >= 0 && now - until < LATE_MILLISECONDS;
}

static int past_right(void)
{
    Block block;

    start_at(&block, g_step);

    return call(SYSCALL_PROTECTED_RUN, &block, GetTickCount()) == EVENT_STOPPED &&
           block.vector == STOPPED_DEADLINE && block.eip == (unsigned long) (g_step - guest32);
}

static int step_right(void)
{
    Block block;

    start_at(&block, g_step);
    block.eflags = FLAG_TRAP;

    return ended(&block, run(&block), DEBUG, 0, g_step + 1) && (block.eflags & FLAG_TRAP) != 0;
}

/* POPF asks for interrupts off, and the deadline comes all the same. */
static int popf_right(void)
{
    Block block;

    start_at(&block, g_popf);
    block.edx = 0;

    return ended(&block, run(&block), GENERAL_PROTECTION, 0, g_popf + 2) &&
           block.esp == (unsigned long) stack32 + STACK_SIZE;
}

/* Flat code reached from the guest's is the guest's still: its fault ends the run. */
static int flat_right(void)
{
    Block block;

    start_at(&block, g_flat);

    return run(&block) == EVENT_FAULT && block.vector == INVALID_OPCODE && block.cs == FLAT_CODE &&
           block.eip == (unsigned long) flat_code && block.ss == STACK32;
}

static unsigned long __stdcall telling_thread(void *unused)
{
    Block block;

    (void) unused;
    start_at(&block, g_tell);
    block.esp = (unsigned long) thread_stack + STACK_SIZE;

    return run(&block) == EVENT_FAULT && block.eip == (unsigned long) (g_popf - guest32) - 1UL
               ? THREAD_EXIT
               : 0;
}

/* This thread's run waits for a word only the other's sets, and the other's for this one's. */
static int threads_right(void)
{
    Block block;
    unsigned long code = 0;
    void *thread = CreateThread(0, 0, telling_thread, 0, 0, 0);

    if (thread == 0) {
        return 0;
    }
    start_at(&block, g_wait);

    int told = ended(&block, run(&block), GENERAL_PROTECTION, 0, g_tell - 1);

    WaitForSingleObject(thread, INFINITE);
    GetExitCodeThread(thread, &code);
    CloseHandle(thread);

    return told && code == THREAD_EXIT;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (!table_made()) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    if (registers_right()) {
        checks |= APP_PRUN_REGISTERS;
    }
    if (interrupts_right()) {
        checks |= APP_PRUN_INTERRUPTS;
    }
    if (privileged_right()) {
        checks |= APP_PRUN_PRIVILEGED;
    }
    if (gate_right()) {
        checks |= APP_PRUN_GATE;
    }
    if (page_right()) {
        checks |= APP_PRUN_PAGE;
    }
    if (absent_right()) {
        checks |= APP_PRUN_ABSENT;
    }
    if (refused_right()) {
        checks |= APP_PRUN_REFUSED;
    }
    if (nulled_right()) {
        checks |= APP_PRUN_NULLED;
    }
    if (deadline_right()) {
        checks |= APP_PRUN_DEADLINE;
    }
    if (past_right()) {
        checks |= APP_PRUN_PAST;
    }
    if (step_right()) {
        checks |= APP_PRUN_STEP;
    }
    if (popf_right()) {
        checks |= APP_PRUN_POPF;
    }
    if (flat_right()) {
        checks |= APP_PRUN_FLAT;
    }
    if (threads_right()) {
        checks |= APP_PRUN_THREADS;
    }
    if (call(SYSCALL_PROTECTED_RUN, (void *) 0x10UL, GetTickCount() + SPIN_MILLISECONDS) ==
        EVENT_NOT_RUN) {
        checks |= APP_PRUN_NOT_RUN;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
