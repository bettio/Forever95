/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ADR-270: real-mode code run in virtual-8086 mode until it needs its host.
 * The code at 0700:0000 makes INT 21h and INT 30h, each handed back past the
 * instruction, then OUT 80h and IN from port 3F8h, each handed back at the
 * instruction with its port, then HLT; the host's registers go in and come
 * back. A read at FFFF:0010 is a page fault at 1 MiB. INT 3, and INTO with
 * OF set, are handed back as interrupts too, though their gates refuse them
 * rather than IOPL. A loop waiting for a byte another thread sets is
 * preempted like any program, then halts.
 * Without a low megabyte nothing runs. Each check is a bit of the exit code
 * (ADR-029).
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
#define EVENT_NOT_RUN 0UL
#define EVENT_INTERRUPT 1UL
#define EVENT_PORT 2UL
#define EVENT_HALT 3UL
#define EVENT_FAULT 4UL
#define INFINITE 0xFFFFFFFFUL

#define CODE_SEGMENT 0x0700U
#define CODE_LINEAR 0x7000UL
#define FAULT_AT 0x20UL
#define SPIN_AT 0x40UL
#define BREAK_AT 0x60UL
#define FLAG_LINEAR 0x7100UL

typedef struct
{
    unsigned long eax, ebx, ecx, edx, esi, edi, ebp, esp, eip, eflags;
    unsigned short cs, ss, ds, es, fs, gs;
    unsigned long vector;
    unsigned long error;
    unsigned long address;
} Block;

/*
 * 0000 mov ax, 1234h; int 21h; int 30h; out 80h, al; mov dx, 3F8h; in al, dx; hlt
 * 0020 mov ax, 0FFFFh; mov ds, ax; mov al, [0010h]
 * 0040 cmp byte [0100h], 0; je 0040h; hlt
 * 0060 int 3; mov al, 7Fh; add al, 1; into; hlt
 */
static const unsigned char program[] = {
    0xB8, 0x34, 0x12, 0xCD, 0x21, 0xCD, 0x30, 0xE6, 0x80, 0xBA, 0xF8, 0x03, 0xEC, 0xF4};
static const unsigned char faulting[] = {0xB8, 0xFF, 0xFF, 0x8E, 0xD8, 0xA0, 0x10, 0x00};
static const unsigned char spinning[] = {0x80, 0x3E, 0x00, 0x01, 0x00, 0x74, 0xF9, 0xF4};
static const unsigned char breaking[] = {0xCC, 0xB0, 0x7F, 0x04, 0x01, 0xCE, 0xF4};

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

static void start_at(Block *block, unsigned long ip)
{
    app_fill(block, 0, sizeof(*block));
    block->cs = CODE_SEGMENT;
    block->ds = CODE_SEGMENT;
    block->ss = CODE_SEGMENT;
    block->esp = 0x0F00UL;
    block->eip = ip;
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

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    Block block;
    void *helper;

    start_at(&block, 0);
    if (call(SYSCALL_VM86_RUN, &block) == EVENT_NOT_RUN && call(SYSCALL_LOW_MEGABYTE, 0) == 0) {
        checks |= APP_V86R_NOT_RUN;
    }
    place(CODE_LINEAR, program, sizeof(program));
    place(CODE_LINEAR + FAULT_AT, faulting, sizeof(faulting));
    place(CODE_LINEAR + SPIN_AT, spinning, sizeof(spinning));
    place(CODE_LINEAR + BREAK_AT, breaking, sizeof(breaking));

    start_at(&block, 0);
    block.ebx = 0xBEEFUL;
    block.esi = 0x5151UL;
    block.ebp = 0x4242UL;
    int interrupts = call(SYSCALL_VM86_RUN, &block) == EVENT_INTERRUPT && block.vector == 0x21 &&
                     (block.eax & 0xFFFFUL) == 0x1234UL && block.eip == 5;
    if (block.ebx == 0xBEEFUL && block.esi == 0x5151UL && block.ebp == 0x4242UL &&
        block.cs == CODE_SEGMENT && block.ds == CODE_SEGMENT && block.esp == 0x0F00UL) {
        checks |= APP_V86R_REGISTERS;
    }
    interrupts = interrupts && call(SYSCALL_VM86_RUN, &block) == EVENT_INTERRUPT &&
                 block.vector == 0x30 && block.eip == 7;
    if (interrupts) {
        checks |= APP_V86R_INTERRUPT;
    }

    int ports = call(SYSCALL_VM86_RUN, &block) == EVENT_PORT && block.address == 0x80 &&
                block.eip == 7;
    block.eip = 9;
    ports = ports && call(SYSCALL_VM86_RUN, &block) == EVENT_PORT && block.address == 0x3F8 &&
            block.eip == 0x0C;
    if (ports) {
        checks |= APP_V86R_PORT;
    }
    block.eip = 0x0D;
    if (call(SYSCALL_VM86_RUN, &block) == EVENT_HALT && block.eip == 0x0E) {
        checks |= APP_V86R_HALT;
    }

    start_at(&block, FAULT_AT);
    if (call(SYSCALL_VM86_RUN, &block) == EVENT_FAULT && block.vector == 14 &&
        block.address == 0x100000UL && block.eip == FAULT_AT + 5 && block.ds == 0xFFFF) {
        checks |= APP_V86R_FAULT;
    }

    start_at(&block, BREAK_AT);
    int breaks = call(SYSCALL_VM86_RUN, &block) == EVENT_INTERRUPT && block.vector == 3 &&
                 block.eip == BREAK_AT + 1;
    breaks = breaks && call(SYSCALL_VM86_RUN, &block) == EVENT_INTERRUPT && block.vector == 4 &&
             block.eip == BREAK_AT + 6;
    if (breaks && call(SYSCALL_VM86_RUN, &block) == EVENT_HALT && block.eip == BREAK_AT + 7) {
        checks |= APP_V86R_BREAKPOINT;
    }

    helper = CreateThread(0, 0, set_flag, 0, 0, 0);
    start_at(&block, SPIN_AT);
    if (helper != 0 && call(SYSCALL_VM86_RUN, &block) == EVENT_HALT && block.eip == SPIN_AT + 8 &&
        helper_ran) {
        checks |= APP_V86R_PREEMPTED;
    }
    if (helper != 0) {
        WaitForSingleObject(helper, INFINITE);
        CloseHandle(helper);
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
