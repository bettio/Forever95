/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The frames Windows 95's dispatch refuses (Q100SEH's place and kid lines for
 * roles 11 and 23), one case a build, each ending the process with 1 when
 * the dispatch did as Windows 95's does:
 *
 * FRAMES_CASE 1: a frame outside the thread's stack, in static data, at the
 * head. The dispatch raises 0xC0000027, noncontinuable, naming the
 * exception, and that code alone is offered to it.
 *
 * FRAMES_CASE 2: a newer frame that lies above the older one. Once the newer
 * passes the exception on, the dispatch refuses the older, below it, and
 * raises 0xC0000027 from the head again; the older never hears of it.
 *
 * FRAMES_CASE 3: a frame two bytes off a word boundary, on the stack. It is
 * offered the exception all the same: nothing checks alignment.
 */

#include "app_support.h"

__declspec(dllimport) void __stdcall RaiseException(unsigned long dwExceptionCode,
                                                    unsigned long dwExceptionFlags,
                                                    unsigned long nNumberOfArguments,
                                                    const unsigned long *lpArguments);

typedef struct EXCEPTION_RECORD
{
    unsigned long ExceptionCode;
    unsigned long ExceptionFlags;
    struct EXCEPTION_RECORD *ExceptionRecord;
} EXCEPTION_RECORD;

typedef struct Frame
{
    struct Frame *next;
    void *handler;
} Frame;

#define CONTINUE_EXECUTION 0
#define CONTINUE_SEARCH 1
#define NONCONTINUABLE 1
#define CODE_FRAMES 0xE0005ED2UL
#define STATUS_REFUSED_FRAME 0xC0000027UL

static Frame *chain_head(void)
{
    Frame *head;

    __asm__ __volatile__("movl %%fs:0, %0" : "=r"(head));

    return head;
}

static void push_frame(Frame *frame, void *handler)
{
    frame->handler = handler;
    frame->next = chain_head();
    __asm__ __volatile__("movl %0, %%fs:0" : : "r"(frame) : "memory");
}

/* The refusal of the exception, offered from the head with the exception named. */
static int is_refusal(const EXCEPTION_RECORD *record)
{
    return record->ExceptionCode == STATUS_REFUSED_FRAME &&
           record->ExceptionFlags == NONCONTINUABLE && record->ExceptionRecord != 0 &&
           record->ExceptionRecord->ExceptionCode == CODE_FRAMES;
}

#if FRAMES_CASE == 1

static Frame outside;

static unsigned long __cdecl outside_handler(EXCEPTION_RECORD *record, Frame *frame,
                                             void *context, void *dispatcher)
{
    (void) frame;
    (void) context;
    (void) dispatcher;

    ExitProcess(is_refusal(record) ? 1 : 2);

    return CONTINUE_SEARCH;
}

void mainCRTStartup(void)
{
    push_frame(&outside, outside_handler);
    RaiseException(CODE_FRAMES, 0, 0, 0);
    ExitProcess(3);
}

#elif FRAMES_CASE == 2

static unsigned long __cdecl newer_handler(EXCEPTION_RECORD *record, Frame *frame,
                                           void *context, void *dispatcher)
{
    (void) frame;
    (void) context;
    (void) dispatcher;

    if (record->ExceptionCode == CODE_FRAMES) {
        return CONTINUE_SEARCH;
    }
    ExitProcess(is_refusal(record) ? 1 : 2);

    return CONTINUE_SEARCH;
}

static unsigned long __cdecl older_handler(EXCEPTION_RECORD *record, Frame *frame,
                                           void *context, void *dispatcher)
{
    (void) record;
    (void) frame;
    (void) context;
    (void) dispatcher;

    ExitProcess(4);

    return CONTINUE_SEARCH;
}

void mainCRTStartup(void)
{
    /* The older frame first, so the newer lies above it: the wrong way round. */
    struct
    {
        Frame older;
        Frame newer;
    } frames;

    push_frame(&frames.older, older_handler);
    push_frame(&frames.newer, newer_handler);
    RaiseException(CODE_FRAMES, 0, 0, 0);
    ExitProcess(3);
}

#elif FRAMES_CASE == 3

static unsigned long offered;

static unsigned long __cdecl offset_handler(EXCEPTION_RECORD *record, Frame *frame,
                                            void *context, void *dispatcher)
{
    (void) frame;
    (void) context;
    (void) dispatcher;

    if (record->ExceptionCode == CODE_FRAMES) {
        offered++;
    }

    return CONTINUE_EXECUTION;
}

void mainCRTStartup(void)
{
    unsigned long space[4];
    Frame *frame = (Frame *) ((char *) space + 2);
    Frame *previous = chain_head();

    push_frame(frame, offset_handler);
    RaiseException(CODE_FRAMES, 0, 0, 0);
    __asm__ __volatile__("movl %0, %%fs:0" : : "r"(previous) : "memory");
    ExitProcess(offered == 1 ? 1 : 2);
}

#else
#error "FRAMES_CASE names the case"
#endif
