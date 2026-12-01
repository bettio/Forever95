/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * An exception every frame passes on: each handler is asked, newest first,
 * and says so on its output, and then the process ends as unhandled, with
 * the code it raised (ADR-247). Reaching the ExitProcess below is the
 * failure.
 */

#include "app_support.h"

__declspec(dllimport) void __stdcall RaiseException(unsigned long dwExceptionCode,
                                                    unsigned long dwExceptionFlags,
                                                    unsigned long nNumberOfArguments,
                                                    const unsigned long *lpArguments);

typedef struct Frame
{
    struct Frame *next;
    void *handler;
} Frame;

#define CONTINUE_SEARCH 1

static void *out;

static void push_frame(Frame *frame, void *handler)
{
    Frame *head;

    __asm__ __volatile__("movl %%fs:0, %0" : "=r"(head));
    frame->handler = handler;
    frame->next = head;
    __asm__ __volatile__("movl %0, %%fs:0" : : "r"(frame) : "memory");
}

static unsigned long __cdecl inner_handler(void *record, Frame *frame, void *context,
                                           void *dispatcher)
{
    (void) record;
    (void) frame;
    (void) context;
    (void) dispatcher;

    app_report(out, "OFFERED=", "inner");

    return CONTINUE_SEARCH;
}

static unsigned long __cdecl outer_handler(void *record, Frame *frame, void *context,
                                           void *dispatcher)
{
    (void) record;
    (void) frame;
    (void) context;
    (void) dispatcher;

    app_report(out, "OFFERED=", "outer");

    return CONTINUE_SEARCH;
}

void mainCRTStartup(void)
{
    Frame outer;
    Frame inner;

    out = GetStdHandle(STD_OUTPUT_HANDLE);
    push_frame(&outer, outer_handler);
    push_frame(&inner, inner_handler);
    RaiseException(0xE0005EB7UL, 0, 0, 0);

    ExitProcess(1);
}
