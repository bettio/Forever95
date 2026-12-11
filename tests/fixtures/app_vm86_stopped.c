/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ADR-303: a virtual-8086 run with a deadline (SYSCALL_VM86_RUN_TIMED), and
 * the interrupt window, which ends it when the guest turns its interrupts on.
 * Real-mode code at 0700:0000: a spin the deadline stops, a deadline already
 * past, an STI that stops the run one instruction later and a POPF and an
 * IRET that stop it at once, an STI the next CLI takes back, interrupts on
 * from the start, the window's bit that PUSHFD never shows, NT kept as the
 * guest set it, and SYSCALL_VM86_RUN, which takes no window. Each check is a
 * bit of the exit code (ADR-029).
 */
#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall GetTickCount(void);

#define SYSCALL_LOW_MEGABYTE 0xF02AUL
#define SYSCALL_VM86_RUN 0xF02BUL
#define SYSCALL_VM86_RUN_TIMED 0xF02DUL
#define EVENT_HALT 3UL
#define EVENT_STOPPED 5UL
#define STOPPED_DEADLINE 1UL
#define STOPPED_WINDOW 2UL
#define CODE_SEGMENT 0x0700U
#define CODE_LINEAR 0x7000UL
#define FLAG_IF 0x200UL
#define FLAG_WINDOW 0x100000UL
/* A deadline for a run that would never end by itself, and the tick it may be late by. */
#define SPIN_MILLISECONDS 50UL
#define LATE_MILLISECONDS 100UL

#define SPIN_AT 0x00UL
#define STI_AT 0x10UL
#define POPF_AT 0x20UL
#define IRET_AT 0x30UL
#define STI_CLI_AT 0x40UL
#define INC_AT 0x48UL
#define PUSHFD_AT 0x50UL
#define NESTED_AT 0x58UL

typedef struct
{
    unsigned long eax, ebx, ecx, edx, esi, edi, ebp, esp, eip, eflags;
    unsigned short cs, ss, ds, es, fs, gs;
    unsigned long vector;
    unsigned long error;
    unsigned long address;
} Block;

/*
 * 00 jmp $
 * 10 cli; sti; inc ax; hlt
 * 20 push 0202h; popf; inc ax; hlt
 * 30 push 0202h; push cs; push 003Ah; iret; hlt; hlt
 * 3A inc ax; hlt
 * 40 sti; cli; hlt
 * 48 inc ax; hlt
 * 50 pushfd; pop edx; hlt
 * 58 push 7000h; popf; pushf; pop ax; hlt
 */
static const unsigned char spin_code[] = {0xEB, 0xFE};
static const unsigned char sti_code[] = {0xFA, 0xFB, 0x40, 0xF4};
static const unsigned char popf_code[] = {0x68, 0x02, 0x02, 0x9D, 0x40, 0xF4};
static const unsigned char iret_code[] = {0x68, 0x02, 0x02, 0x0E, 0x68, 0x3A, 0x00, 0xCF,
                                          0xF4, 0xF4, 0x40, 0xF4};
static const unsigned char sti_cli_code[] = {0xFB, 0xFA, 0xF4};
static const unsigned char inc_code[] = {0x40, 0xF4};
static const unsigned char pushfd_code[] = {0x66, 0x9C, 0x66, 0x5A, 0xF4};
static const unsigned char nested_code[] = {0x68, 0x00, 0x70, 0x9D, 0x9C, 0x58, 0xF4};

static unsigned long call(unsigned long id, Block *block, unsigned long until)
{
    unsigned long answer = id;
    Block *argument = block;
    unsigned long deadline = until;

    __asm__ __volatile__("int $0x30" : "+a"(answer), "+c"(argument), "+d"(deadline) : : "memory",
                         "cc");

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

static unsigned long timed(Block *block)
{
    return call(SYSCALL_VM86_RUN_TIMED, block, GetTickCount() + SPIN_MILLISECONDS);
}

/* A spin ends at its deadline, not before, IP still in it and the registers as they were. */
static int deadline_stops(void)
{
    Block block;
    unsigned long until = GetTickCount() + SPIN_MILLISECONDS;

    start_at(&block, SPIN_AT, FLAG_IF);
    block.ebx = 0x11111111UL;
    block.esi = 0x22222222UL;
    block.edi = 0x33333333UL;
    block.ebp = 0x44444444UL;
    if (call(SYSCALL_VM86_RUN_TIMED, &block, until) != EVENT_STOPPED) {
        return 0;
    }

    unsigned long now = GetTickCount();

    return block.vector == STOPPED_DEADLINE && block.eip == SPIN_AT &&
           (long) (now - until) >= 0 && now - until < LATE_MILLISECONDS &&
           block.ebx == 0x11111111UL && block.esi == 0x22222222UL &&
           block.edi == 0x33333333UL && block.ebp == 0x44444444UL &&
           (block.eflags & FLAG_IF) != 0 && block.cs == CODE_SEGMENT;
}

/* A deadline already past: no instruction runs. */
static int past_stops_first(void)
{
    Block block;

    start_at(&block, INC_AT, FLAG_IF);
    block.eax = 7;

    return call(SYSCALL_VM86_RUN_TIMED, &block, GetTickCount() - 1) == EVENT_STOPPED &&
           block.vector == STOPPED_DEADLINE && block.eip == INC_AT && block.eax == 7;
}

/* STI with the window: the instruction after it runs first, then the run stops. */
static int sti_stops_late(void)
{
    Block block;

    start_at(&block, STI_AT, FLAG_WINDOW);

    return timed(&block) == EVENT_STOPPED && block.vector == STOPPED_WINDOW &&
           block.eip == STI_AT + 3 && (block.eax & 0xFFFF) == 1 &&
           (block.eflags & FLAG_IF) != 0 && (block.eflags & FLAG_WINDOW) == 0;
}

static int popf_stops_now(void)
{
    Block block;

    start_at(&block, POPF_AT, FLAG_WINDOW);

    return timed(&block) == EVENT_STOPPED && block.vector == STOPPED_WINDOW &&
           block.eip == POPF_AT + 4 && (block.eax & 0xFFFF) == 0 && (block.eflags & FLAG_IF) != 0;
}

static int iret_stops_now(void)
{
    Block block;

    start_at(&block, IRET_AT, FLAG_WINDOW);

    return timed(&block) == EVENT_STOPPED && block.vector == STOPPED_WINDOW &&
           block.eip == 0x3A && (block.eax & 0xFFFF) == 0 && block.esp == 0x0F00UL;
}

/* STI then CLI: the shadow covers the CLI, and interrupts were never on to be taken. */
static int sti_cli_quiet(void)
{
    Block block;

    start_at(&block, STI_CLI_AT, FLAG_WINDOW);

    return timed(&block) == EVENT_HALT && block.eip == STI_CLI_AT + 3 &&
           (block.eflags & FLAG_IF) == 0;
}

/* Interrupts on from the start turn on nothing. */
static int on_from_start(void)
{
    Block block;

    start_at(&block, INC_AT, FLAG_IF | FLAG_WINDOW);

    return timed(&block) == EVENT_HALT && (block.eax & 0xFFFF) == 1;
}

static int window_hidden(void)
{
    Block block;

    start_at(&block, PUSHFD_AT, FLAG_IF | FLAG_WINDOW);

    return timed(&block) == EVENT_HALT && (block.edx & FLAG_WINDOW) == 0 &&
           (block.eflags & FLAG_WINDOW) == 0;
}

/* POPF of 7000h: NT, and IOPL as it always reads, 3 (D1BIOS read 7002h). */
static int nested_kept(void)
{
    Block block;

    start_at(&block, NESTED_AT, FLAG_IF);

    return call(SYSCALL_VM86_RUN, &block, 0) == EVENT_HALT && (block.eax & 0xFFFF) == 0x7002;
}

/* The untimed run takes no window: the STI's run goes on to its HLT. */
static int untimed_unchanged(void)
{
    Block block;

    start_at(&block, STI_AT, FLAG_WINDOW);

    return call(SYSCALL_VM86_RUN, &block, 0) == EVENT_HALT && block.eip == STI_AT + 4 &&
           (block.eax & 0xFFFF) == 1;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (call(SYSCALL_LOW_MEGABYTE, 0, 0) != 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    place(CODE_LINEAR + SPIN_AT, spin_code, sizeof(spin_code));
    place(CODE_LINEAR + STI_AT, sti_code, sizeof(sti_code));
    place(CODE_LINEAR + POPF_AT, popf_code, sizeof(popf_code));
    place(CODE_LINEAR + IRET_AT, iret_code, sizeof(iret_code));
    place(CODE_LINEAR + STI_CLI_AT, sti_cli_code, sizeof(sti_cli_code));
    place(CODE_LINEAR + INC_AT, inc_code, sizeof(inc_code));
    place(CODE_LINEAR + PUSHFD_AT, pushfd_code, sizeof(pushfd_code));
    place(CODE_LINEAR + NESTED_AT, nested_code, sizeof(nested_code));

    if (deadline_stops()) {
        checks |= APP_V86S_DEADLINE;
    }
    if (past_stops_first()) {
        checks |= APP_V86S_PAST;
    }
    if (sti_stops_late()) {
        checks |= APP_V86S_STI;
    }
    if (popf_stops_now()) {
        checks |= APP_V86S_POPF;
    }
    if (iret_stops_now()) {
        checks |= APP_V86S_IRET;
    }
    if (sti_cli_quiet()) {
        checks |= APP_V86S_STI_CLI;
    }
    if (on_from_start()) {
        checks |= APP_V86S_ON;
    }
    if (window_hidden()) {
        checks |= APP_V86S_HIDDEN;
    }
    if (nested_kept()) {
        checks |= APP_V86S_NESTED;
    }
    if (untimed_unchanged()) {
        checks |= APP_V86S_UNTIMED;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
