/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Faults in ring 3 offered to the program's own frames, as Windows 95 offers
 * them (Q100SEH's flt and flp lines): a write and a read of a reserved page,
 * C0000005 with whether it wrote and the address; a division by zero,
 * C0000094; UD2, C000001D; each with flags 0, a 0x1001F CONTEXT whose EIP is
 * the exception's address and whose ESP is the faulting one. The handler
 * goes on past each instruction. INT 3 is a breakpoint, 0x80000003 with one
 * parameter, its address and EIP already after the instruction.
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);

typedef struct
{
    unsigned long ExceptionCode;
    unsigned long ExceptionFlags;
    void *ExceptionRecord;
    void *ExceptionAddress;
    unsigned long NumberParameters;
    unsigned long ExceptionInformation[15];
} EXCEPTION_RECORD;

/* Only the fields read and written: Windows 95's CONTEXT up to SS. */
typedef struct
{
    unsigned long ContextFlags;
    unsigned char rest[0xB4];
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
#define MEM_RESERVE 0x2000UL
#define PAGE_NOACCESS 0x01UL
#define CONTEXT_RAISED 0x0001001FUL

typedef struct
{
    unsigned long code;
    unsigned long flags;
    unsigned long parameters;
    unsigned long information[2];
    unsigned long address;
    unsigned long context_flags;
    unsigned long eip;
    unsigned long esp;
    unsigned long cs;
} Seen;

static Seen seen;
static unsigned long skip;
static unsigned long fault_esp;

static unsigned long __cdecl noting_handler(EXCEPTION_RECORD *record, Frame *frame,
                                            CONTEXT *context, void *dispatcher)
{
    (void) frame;
    (void) dispatcher;

    seen.code = record->ExceptionCode;
    seen.flags = record->ExceptionFlags;
    seen.parameters = record->NumberParameters;
    seen.information[0] = record->ExceptionInformation[0];
    seen.information[1] = record->ExceptionInformation[1];
    seen.address = (unsigned long) record->ExceptionAddress;
    seen.context_flags = context->ContextFlags;
    seen.eip = context->Eip;
    seen.esp = context->Esp;
    seen.cs = context->SegCs;
    context->Eip += skip;

    return CONTINUE_EXECUTION;
}

/* The CONTEXT names the faulting instruction and the stack the fault was taken on. */
static int context_right(unsigned long at)
{
    return seen.flags == 0 && seen.context_flags == CONTEXT_RAISED && seen.address == at &&
           seen.eip == at && seen.esp == fault_esp && seen.cs == 0x1B;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long context_ok = 1;
    unsigned long at;
    Frame frame;
    volatile unsigned char *page =
        (volatile unsigned char *) VirtualAlloc(0, 4096, MEM_RESERVE, PAGE_NOACCESS);

    frame.handler = noting_handler;
    __asm__ __volatile__("movl %%fs:0, %0" : "=r"(frame.next));
    __asm__ __volatile__("movl %0, %%fs:0" : : "r"(&frame) : "memory");

    /* movb $1, (%eax): three bytes. */
    skip = 3;
    __asm__ __volatile__("movl $1f, %[at]\n\t"
                         "movl %%esp, %[esp]\n\t"
                         "1: movb $1, (%%eax)\n\t"
                         : [at] "=m"(at), [esp] "=m"(fault_esp)
                         : "a"(page)
                         : "memory");
    if (seen.code == 0xC0000005UL && seen.parameters == 2 && seen.information[0] == 1 &&
        seen.information[1] == (unsigned long) page) {
        checks |= APP_FSEH_WRITE;
    }
    context_ok = context_ok && context_right(at);

    /* movb (%eax), %cl: two bytes. */
    skip = 2;
    __asm__ __volatile__("movl $1f, %[at]\n\t"
                         "movl %%esp, %[esp]\n\t"
                         "1: movb (%%eax), %%cl\n\t"
                         : [at] "=m"(at), [esp] "=m"(fault_esp)
                         : "a"(page)
                         : "ecx", "memory");
    if (seen.code == 0xC0000005UL && seen.parameters == 2 && seen.information[0] == 0 &&
        seen.information[1] == (unsigned long) page) {
        checks |= APP_FSEH_READ;
    }
    context_ok = context_ok && context_right(at);

    /* divl %ecx with ECX zero: two bytes. */
    skip = 2;
    __asm__ __volatile__("movl $1f, %[at]\n\t"
                         "movl %%esp, %[esp]\n\t"
                         "xorl %%ecx, %%ecx\n\t"
                         "xorl %%edx, %%edx\n\t"
                         "movl $5, %%eax\n\t"
                         "1: divl %%ecx\n\t"
                         : [at] "=m"(at), [esp] "=m"(fault_esp)
                         :
                         : "eax", "ecx", "edx", "memory");
    if (seen.code == 0xC0000094UL && seen.parameters == 0) {
        checks |= APP_FSEH_DIVIDE;
    }
    context_ok = context_ok && context_right(at);

    /* UD2, two bytes, as bytes: the 386's assembler profile has no name for it. */
    skip = 2;
    __asm__ __volatile__("movl $1f, %[at]\n\t"
                         "movl %%esp, %[esp]\n\t"
                         "1: .byte 0x0F, 0x0B\n\t"
                         : [at] "=m"(at), [esp] "=m"(fault_esp)
                         :
                         : "memory");
    if (seen.code == 0xC000001DUL && seen.parameters == 0) {
        checks |= APP_FSEH_INVALID;
    }
    context_ok = context_ok && context_right(at);

    /* INT 3: the breakpoint is raised after it, so nothing is skipped. */
    skip = 0;
    __asm__ __volatile__("movl $1f, %[at]\n\t"
                         "movl %%esp, %[esp]\n\t"
                         "int3\n\t"
                         "1:\n\t"
                         : [at] "=m"(at), [esp] "=m"(fault_esp)
                         :
                         : "memory");
    if (seen.code == 0x80000003UL && seen.parameters == 1 && seen.information[0] == 0 &&
        context_right(at)) {
        checks |= APP_FSEH_BREAKPOINT;
    }

    __asm__ __volatile__("movl %0, %%fs:0" : : "r"(frame.next) : "memory");
    if (context_ok) {
        checks |= APP_FSEH_CONTEXT;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
