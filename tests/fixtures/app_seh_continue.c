/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A handler's CONTEXT is gone on from through the kernel, every register it
 * names: GS as the handler set it, ES nulled for the TSS's selector, which no
 * program may hold, IOPL and NT dropped from the flags, ESP, EBP and EIP
 * where the handler moved them.
 *
 * Built with CONTINUE_KERNEL_CS, the handler names the kernel's code selector
 * instead: the program ends at the fault that is, and the machine goes on.
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void __stdcall RaiseException(unsigned long dwExceptionCode,
                                                    unsigned long dwExceptionFlags,
                                                    unsigned long nNumberOfArguments,
                                                    const unsigned long *lpArguments);

typedef struct
{
    unsigned long ExceptionCode;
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
#define CODE_CONTINUE 0xE0005ED1UL

#define SELECTOR_THREAD_DATA 0x33
#define SELECTOR_TASK_STATE 0x2B
#define SELECTOR_KERNEL_CODE 0x08
#define EFLAGS_IOPL 0x3000UL
#define EFLAGS_NT 0x4000UL

static unsigned long resume_at;
static unsigned long resume_esp;
static unsigned long resume_ebp;
static void *raise_entry;

static unsigned long __cdecl moving_handler(EXCEPTION_RECORD *record, Frame *frame,
                                            CONTEXT *context, void *dispatcher)
{
    (void) record;
    (void) frame;
    (void) dispatcher;

    context->Eip = resume_at;
    context->Esp = resume_esp;
    context->Ebp = resume_ebp;
    context->SegGs = SELECTOR_THREAD_DATA;
    context->SegEs = SELECTOR_TASK_STATE;
    context->EFlags |= EFLAGS_IOPL | EFLAGS_NT;
#ifdef CONTINUE_KERNEL_CS
    context->SegCs = SELECTOR_KERNEL_CODE;
#endif

    return CONTINUE_EXECUTION;
}

void mainCRTStartup(void)
{
    Frame frame;
    unsigned long checks = 0;
    unsigned long landed = 0;
    unsigned long gs_after = 0;
    unsigned long es_after = 0xFFFF;
    unsigned long flags_after = EFLAGS_IOPL | EFLAGS_NT;

    raise_entry = (void *) RaiseException;
    frame.handler = moving_handler;
    __asm__ __volatile__("movl %%fs:0, %0" : "=r"(frame.next));
    __asm__ __volatile__("movl %0, %%fs:0" : : "r"(&frame) : "memory");

    /*
     * The handler sends execution to 3:, with the stack and frame this block
     * had before its call. ES is DS's again at once: the compiler's code
     * takes it for granted.
     */
    __asm__ __volatile__("movl $3f, %[resume]\n\t"
                         "movl %%esp, %[esp]\n\t"
                         "movl %%ebp, %[ebp]\n\t"
                         "pushl $0\n\t"
                         "pushl $0\n\t"
                         "pushl $0\n\t"
                         "pushl %[code]\n\t"
                         "call *%[entry]\n\t"
                         "movl $2, %[landed]\n\t"
                         "jmp 4f\n\t"
                         "3:\n\t"
                         "movl $1, %[landed]\n\t"
                         "xorl %%eax, %%eax\n\t"
                         "movw %%gs, %%ax\n\t"
                         "movl %%eax, %[gs]\n\t"
                         "movw %%es, %%ax\n\t"
                         "movl %%eax, %[es]\n\t"
                         "pushfl\n\t"
                         "popl %[flags]\n\t"
                         "movw %%ds, %%ax\n\t"
                         "movw %%ax, %%es\n\t"
                         "movw %%ax, %%gs\n\t"
                         "4:\n\t"
                         : [resume] "=m"(resume_at), [esp] "=m"(resume_esp),
                           [ebp] "=m"(resume_ebp), [landed] "+m"(landed), [gs] "+m"(gs_after),
                           [es] "+m"(es_after), [flags] "+m"(flags_after)
                         : [code] "i"(CODE_CONTINUE), [entry] "m"(raise_entry)
                         : "eax", "ebx", "ecx", "edx", "esi", "edi", "memory");
    __asm__ __volatile__("movl %0, %%fs:0" : : "r"(frame.next) : "memory");

    if (landed == 1) {
        checks |= APP_SEHC_MOVED;
    }
    if (gs_after == SELECTOR_THREAD_DATA && es_after == 0) {
        checks |= APP_SEHC_SEGMENTS;
    }
    if ((flags_after & (EFLAGS_IOPL | EFLAGS_NT)) == 0) {
        checks |= APP_SEHC_FLAGS;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
