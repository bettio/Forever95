/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DebugBreak is an INT 3 and a RET in KERNEL32, so the breakpoint is offered
 * to the program's frames, its address the byte after the INT 3, which is
 * DebugBreak's own address plus one. The frame goes on from there, and
 * DebugBreak returns. The program ends with 1 when all of that held.
 */

#include "app_support.h"

__declspec(dllimport) void __stdcall DebugBreak(void);

typedef struct
{
    unsigned long ExceptionCode;
    unsigned long ExceptionFlags;
    void *ExceptionRecord;
    void *ExceptionAddress;
    unsigned long NumberParameters;
} EXCEPTION_RECORD;

typedef struct Frame
{
    struct Frame *next;
    void *handler;
} Frame;

#define CONTINUE_EXECUTION 0
#define EXCEPTION_BREAKPOINT 0x80000003UL

static unsigned long seen_code;
static unsigned long seen_address;
static unsigned long seen_parameters;

static unsigned long __cdecl breakpoint_handler(EXCEPTION_RECORD *record, Frame *frame,
                                                void *context, void *dispatcher)
{
    (void) frame;
    (void) context;
    (void) dispatcher;

    seen_code = record->ExceptionCode;
    seen_address = (unsigned long) record->ExceptionAddress;
    seen_parameters = record->NumberParameters;

    return CONTINUE_EXECUTION;
}

void mainCRTStartup(void)
{
    Frame frame;
    unsigned long entry = (unsigned long) DebugBreak;

    frame.handler = breakpoint_handler;
    __asm__ __volatile__("movl %%fs:0, %0" : "=r"(frame.next));
    __asm__ __volatile__("movl %0, %%fs:0" : : "r"(&frame) : "memory");
    DebugBreak();
    __asm__ __volatile__("movl %0, %%fs:0" : : "r"(frame.next) : "memory");

    ExitProcess(seen_code == EXCEPTION_BREAKPOINT && seen_address == entry + 1 &&
                        seen_parameters == 1
                    ? 1
                    : 2);
}
