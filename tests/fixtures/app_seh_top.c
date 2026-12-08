/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The top of the chain as Windows 95 keeps it (Q100SEH's bind, tset, tf and
 * uef lines): UnhandledExceptionFilter answers what the filter
 * SetUnhandledExceptionFilter keeps answers, and "execute handler" when it
 * passes; every thread, a CreateThread thread too, starts under KERNEL32's
 * base frame, on its own stack, with nothing below it in the chain.
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall SetUnhandledExceptionFilter(void *lpTopLevelExceptionFilter);
__declspec(dllimport) long __stdcall UnhandledExceptionFilter(void *ExceptionInfo);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   void *lpStartAddress, void *lpParameter,
                                                   unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);

typedef struct
{
    unsigned long ExceptionCode;
    unsigned long ExceptionFlags;
    void *ExceptionRecord;
    void *ExceptionAddress;
    unsigned long NumberParameters;
    unsigned long ExceptionInformation[15];
} EXCEPTION_RECORD;

typedef struct
{
    EXCEPTION_RECORD *ExceptionRecord;
    void *ContextRecord;
} EXCEPTION_POINTERS;

typedef struct Frame
{
    struct Frame *next;
    void *handler;
} Frame;

#define EXCEPTION_EXECUTE_HANDLER 1
#define EXCEPTION_CONTINUE_SEARCH 0
#define EXCEPTION_CONTINUE_EXECUTION (-1)
#define CHAIN_END 0xFFFFFFFFUL
#define KERNEL32_BASE 0xBFF70000UL
#define KERNEL32_LIMIT 0xBFF80000UL
#define INFINITE 0xFFFFFFFFUL

static unsigned long thread_block(unsigned long offset)
{
    unsigned long value;

    __asm__ __volatile__("movl %%fs:(%1), %0" : "=r"(value) : "r"(offset));

    return value;
}

/* The head a thread starts with: on its own stack, ending the chain, its handler in KERNEL32. */
static int is_base_frame(void)
{
    const Frame *head = (const Frame *) thread_block(0x00);
    unsigned long at = (unsigned long) head;

    return at >= thread_block(0x08) && at <= thread_block(0x04) - sizeof(Frame) &&
           (unsigned long) head->next == CHAIN_END &&
           (unsigned long) head->handler >= KERNEL32_BASE &&
           (unsigned long) head->handler < KERNEL32_LIMIT;
}

static long answer;
static unsigned long filter_calls;

static long __stdcall answering_filter(EXCEPTION_POINTERS *pointers)
{
    (void) pointers;
    filter_calls++;

    return answer;
}

static unsigned long thread_base;

static unsigned long __stdcall thread_start(void *parameter)
{
    (void) parameter;
    thread_base = is_base_frame() ? 1 : 2;

    return 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    EXCEPTION_RECORD record = {0xE0005ED3UL, 0, 0, 0, 0, {0}};
    EXCEPTION_POINTERS pointers = {&record, 0};
    void *thread;

    if (is_base_frame()) {
        checks |= APP_SEHT_BASE_FRAME;
    }

    SetUnhandledExceptionFilter(answering_filter);
    answer = EXCEPTION_CONTINUE_EXECUTION;
    if (UnhandledExceptionFilter(&pointers) == EXCEPTION_CONTINUE_EXECUTION &&
        filter_calls == 1) {
        checks |= APP_SEHT_FILTER_CONTINUES;
    }
    answer = EXCEPTION_EXECUTE_HANDLER;
    if (UnhandledExceptionFilter(&pointers) == EXCEPTION_EXECUTE_HANDLER && filter_calls == 2) {
        checks |= APP_SEHT_FILTER_EXECUTES;
    }
    answer = EXCEPTION_CONTINUE_SEARCH;
    if (UnhandledExceptionFilter(&pointers) == EXCEPTION_EXECUTE_HANDLER && filter_calls == 3) {
        checks |= APP_SEHT_FILTER_PASSES;
    }
    SetUnhandledExceptionFilter(0);

    thread = CreateThread(0, 0, (void *) thread_start, 0, 0, 0);
    if (thread != 0 && WaitForSingleObject(thread, INFINITE) == 0 && thread_base == 1) {
        checks |= APP_SEHT_THREAD_BASE_FRAME;
    }
    if (thread != 0) {
        CloseHandle(thread);
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
