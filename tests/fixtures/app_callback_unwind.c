/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A handler that unwinds past a call the kernel made into the program: a
 * DLL's DllMain raises while LoadLibraryA attaches it, and this program's
 * frame takes the exception and goes on after its LoadLibraryA call, with
 * the stack it had there. The attach is never finished, so the program's
 * next call into the kernel ends it (ADR-266), where it would have gone on
 * running on the abandoned call's kernel stack.
 */

#include "app_support.h"

__declspec(dllimport) void *__stdcall LoadLibraryA(const char *lpLibFileName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);

typedef struct
{
    unsigned long ExceptionCode;
} EXCEPTION_RECORD;

/* Only the fields written: EBP, EIP and ESP of Windows 95's CONTEXT. */
typedef struct
{
    unsigned char before[0xB4];
    unsigned long Ebp;
    unsigned long Eip;
    unsigned long SegCs;
    unsigned long EFlags;
    unsigned long Esp;
} CONTEXT;

typedef struct Frame
{
    struct Frame *next;
    void *handler;
} Frame;

#define CONTINUE_EXECUTION 0
#define CONTINUE_SEARCH 1
#define CODE_ATTACH_RAISED 0xE0005ED4UL

static unsigned long resume_at;
static unsigned long resume_esp;
static unsigned long resume_ebp;
static void *load_entry;

static unsigned long __cdecl taking_handler(EXCEPTION_RECORD *record, Frame *frame,
                                            CONTEXT *context, void *dispatcher)
{
    (void) frame;
    (void) dispatcher;

    if (record->ExceptionCode != CODE_ATTACH_RAISED) {
        return CONTINUE_SEARCH;
    }
    context->Eip = resume_at;
    context->Esp = resume_esp;
    context->Ebp = resume_ebp;

    return CONTINUE_EXECUTION;
}

static const char library[] = "RAISEDLL.DLL";

void mainCRTStartup(void)
{
    Frame frame;

    load_entry = (void *) LoadLibraryA;
    frame.handler = taking_handler;
    __asm__ __volatile__("movl %%fs:0, %0" : "=r"(frame.next));
    __asm__ __volatile__("movl %0, %%fs:0" : : "r"(&frame) : "memory");

    __asm__ __volatile__("movl $3f, %[resume]\n\t"
                         "movl %%esp, %[esp]\n\t"
                         "movl %%ebp, %[ebp]\n\t"
                         "pushl %[name]\n\t"
                         "call *%[entry]\n\t"
                         "3:\n\t"
                         : [resume] "=m"(resume_at), [esp] "=m"(resume_esp),
                           [ebp] "=m"(resume_ebp)
                         : [name] "i"(library), [entry] "m"(load_entry)
                         : "eax", "ebx", "ecx", "edx", "esi", "edi", "memory");
    __asm__ __volatile__("movl %0, %%fs:0" : : "r"(frame.next) : "memory");

    GetLastError();
    ExitProcess(0);
}
