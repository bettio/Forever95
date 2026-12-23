/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ADR-270: the guest's interrupt flag, kept virtual by the monitor while the
 * real one stays on. Real-mode code at 0700:0000 runs CLI, PUSHF, STI, PUSHF,
 * POPF of 0, PUSHFD and an IRET to its own HLT, none of them reaching the
 * host: the flags it pushed show its own IF and IOPL 3, and no VM. The IF the
 * host gives in the block is the guest's, and the one it gets back is too. A
 * spin after CLI is still preempted, and ends when a thread of the host's
 * sets the byte it waits for. TF in the block is the host's (ADR-348): one
 * instruction runs, and the guest never finds it. Each check is a bit of the
 * exit code (ADR-029).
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
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);

#define SYSCALL_LOW_MEGABYTE 0xF02AUL
#define SYSCALL_VM86_RUN 0xF02BUL
#define EVENT_HALT 3UL
#define EVENT_FAULT 4UL
#define DEBUG_EXCEPTION 1UL
#define INFINITE 0xFFFFFFFFUL

#define CODE_SEGMENT 0x0700U
#define CODE_LINEAR 0x7000UL
#define GIVEN_AT 0x30UL
#define SPIN_AT 0x40UL
#define FLAG_LINEAR 0x7100UL

#define FLAG_TF 0x100UL
#define FLAG_IF 0x200UL
#define FLAG_IOPL 0x3000UL
#define FLAG_VM 0x20000UL
#define FLAG_CARRY 0x1UL

typedef struct
{
    unsigned long eax, ebx, ecx, edx, esi, edi, ebp, esp, eip, eflags;
    unsigned short cs, ss, ds, es, fs, gs;
    unsigned long vector;
    unsigned long error;
    unsigned long address;
} Block;

/*
 * 0000 cli; pushf; pop ax; sti; pushf; pop bx; push 0; popf; pushfd; pop edx;
 *      pushf; push cs; push 0014h; iret; hlt
 * 0014 hlt
 * 0030 pushf; pop ax; hlt
 * 0040 cli; cmp byte [0100h], 0; je 0041h; sti; hlt
 */
static const unsigned char flags_code[] = {0xFA, 0x9C, 0x58, 0xFB, 0x9C, 0x5B, 0x6A, 0x00,
                                           0x9D, 0x66, 0x9C, 0x66, 0x5A, 0x9C, 0x0E, 0x68,
                                           0x14, 0x00, 0xCF, 0xF4, 0xF4};
static const unsigned char given_code[] = {0x9C, 0x58, 0xF4};
static const unsigned char spin_code[] = {0xFA, 0x80, 0x3E, 0x00, 0x01, 0x00, 0x74, 0xF9, 0xFB, 0xF4};

static unsigned long call(unsigned long id, Block *block)
{
    unsigned long answer = id;
    Block *argument = block;

    __asm__ __volatile__("int $0x30" : "+a"(answer), "+c"(argument) : : "edx", "memory", "cc");

    return answer;
}

static void place(unsigned long linear, const unsigned char *bytes, unsigned long count)
{
    volatile unsigned char *low = (volatile unsigned char *) linear;

    for (unsigned long at = 0; at < count; at++) {
        low[at] = bytes[at];
    }
}

static void start_at(Block *block, unsigned long ip, unsigned long eflags)
{
    app_fill(block, 0, sizeof(*block));
    block->cs = CODE_SEGMENT;
    block->ds = CODE_SEGMENT;
    block->ss = CODE_SEGMENT;
    block->esp = 0x0F00UL;
    block->eip = ip;
    block->eflags = eflags;
}

static volatile int helper_ran;

static unsigned long __stdcall set_flag(void *unused)
{
    (void) unused;
    Sleep(50);
    helper_ran = 1;
    *(volatile unsigned char *) FLAG_LINEAR = 1;

    return 0;
}

/* The IF the host gives is the guest's: PUSHF shows it. */
static int given_right(void)
{
    Block block;

    start_at(&block, GIVEN_AT, FLAG_IF);
    if (call(SYSCALL_VM86_RUN, &block) != EVENT_HALT || (block.eax & FLAG_IF) == 0) {
        return 0;
    }
    start_at(&block, GIVEN_AT, 0);

    return call(SYSCALL_VM86_RUN, &block) == EVENT_HALT && (block.eax & FLAG_IF) == 0;
}

/*
 * The host's TF: the monitor's own PUSHF does not count, POP AX does and ends
 * the run, neither AX nor the block shows the flag, and the next run goes on
 * from there to the HLT.
 */
static int stepped_once(void)
{
    Block block;

    start_at(&block, GIVEN_AT, FLAG_IF | FLAG_TF);
    if (call(SYSCALL_VM86_RUN, &block) != EVENT_FAULT || block.vector != DEBUG_EXCEPTION ||
        block.eip != GIVEN_AT + 2 || (block.eax & (FLAG_IF | FLAG_TF)) != FLAG_IF ||
        (block.eflags & (FLAG_IF | FLAG_TF)) != FLAG_IF) {
        return 0;
    }

    return call(SYSCALL_VM86_RUN, &block) == EVENT_HALT && block.eip == GIVEN_AT + 3;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    Block block;
    void *helper;

    if (call(SYSCALL_LOW_MEGABYTE, 0) != 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    place(CODE_LINEAR, flags_code, sizeof(flags_code));
    place(CODE_LINEAR + GIVEN_AT, given_code, sizeof(given_code));
    place(CODE_LINEAR + SPIN_AT, spin_code, sizeof(spin_code));

    start_at(&block, 0, FLAG_IF | FLAG_CARRY);
    if (call(SYSCALL_VM86_RUN, &block) == EVENT_HALT) {
        if ((block.eax & FLAG_IF) == 0 && (block.eax & FLAG_IOPL) == FLAG_IOPL &&
            (block.ebx & FLAG_IF) != 0 && (block.ebx & FLAG_IOPL) == FLAG_IOPL) {
            checks |= APP_V86F_PUSHF;
        }
        if ((block.edx & (FLAG_IF | FLAG_CARRY)) == 0) {
            checks |= APP_V86F_POPF;
        }
        if ((block.edx & FLAG_VM) == 0 && (block.edx & FLAG_IOPL) == FLAG_IOPL) {
            checks |= APP_V86F_PUSHFD;
        }
        if (block.eip == 0x15 && block.cs == CODE_SEGMENT && block.esp == 0x0F00UL) {
            checks |= APP_V86F_IRET;
        }
        if ((block.eflags & FLAG_IF) == 0) {
            checks |= APP_V86F_KEPT;
        }
    }

    helper = CreateThread(0, 0, set_flag, 0, 0, 0);
    start_at(&block, SPIN_AT, FLAG_IF);
    if (helper != 0 && call(SYSCALL_VM86_RUN, &block) == EVENT_HALT &&
        block.eip == SPIN_AT + 10 && (block.eflags & FLAG_IF) != 0 && helper_ran) {
        checks |= APP_V86F_CLI_SPIN;
    }
    if (helper != 0) {
        WaitForSingleObject(helper, INFINITE);
        CloseHandle(helper);
    }
    if (given_right()) {
        checks |= APP_V86F_GIVEN;
    }
    if (stepped_once()) {
        checks |= APP_V86F_STEP;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
