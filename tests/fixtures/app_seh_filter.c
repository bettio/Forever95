/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The filter SetUnhandledExceptionFilter keeps, shown an exception no frame
 * took (ADR-247): continuing it returns from RaiseException where the
 * context says, and "execute handler" ends the process with the exception's
 * code as its exit code. What it heard goes to the output; reaching the last
 * line is the failure.
 */

#include "app_support.h"

__declspec(dllimport) void __stdcall RaiseException(unsigned long dwExceptionCode,
                                                    unsigned long dwExceptionFlags,
                                                    unsigned long nNumberOfArguments,
                                                    const unsigned long *lpArguments);
__declspec(dllimport) void *__stdcall SetUnhandledExceptionFilter(void *lpTopLevelExceptionFilter);

typedef struct
{
    unsigned long ExceptionCode;
} EXCEPTION_RECORD;

/* Only the fields read: EIP at 0xB8 of Windows 95's CONTEXT. */
typedef struct
{
    unsigned char before[0xB8];
    unsigned long Eip;
} CONTEXT;

typedef struct
{
    EXCEPTION_RECORD *ExceptionRecord;
    CONTEXT *ContextRecord;
} EXCEPTION_POINTERS;

#define EXCEPTION_EXECUTE_HANDLER 1
#define EXCEPTION_CONTINUE_EXECUTION (-1)

static void *out;
static unsigned long continue_calls;
static unsigned long continue_code;
static unsigned long continue_eip;
static unsigned long returned_to;

static long __stdcall continuing_filter(EXCEPTION_POINTERS *pointers)
{
    continue_calls++;
    continue_code = pointers->ExceptionRecord->ExceptionCode;
    continue_eip = pointers->ContextRecord->Eip;

    return EXCEPTION_CONTINUE_EXECUTION;
}

static long __stdcall ending_filter(EXCEPTION_POINTERS *pointers)
{
    (void) pointers;

    app_report(out, "FILTER=", "ending");

    return EXCEPTION_EXECUTE_HANDLER;
}

static void *raise_entry;

void mainCRTStartup(void)
{
    void *first;
    void *second;

    out = GetStdHandle(STD_OUTPUT_HANDLE);
    raise_entry = (void *) RaiseException;

    first = SetUnhandledExceptionFilter(continuing_filter);
    __asm__ __volatile__("pushl $0\n\t"
                         "pushl $0\n\t"
                         "pushl $0\n\t"
                         "pushl $0xE0005EC1\n\t"
                         "call *%[entry]\n\t"
                         "1:\n\t"
                         "movl $1b, %[returned]\n\t"
                         : [returned] "=m"(returned_to)
                         : [entry] "m"(raise_entry)
                         : "eax", "ecx", "edx", "memory");
    /*
     * The filter was handed RaiseException's own CONTEXT, whose EIP lies in
     * KERNEL32 below the export, as Windows 95's does; going on from it
     * returned to the caller.
     */
    if (first == 0 && continue_calls == 1 && continue_code == 0xE0005EC1UL &&
        continue_eip >= 0xBFF70000UL && continue_eip < (unsigned long) raise_entry &&
        returned_to != 0) {
        app_report(out, "FILTER=", "continued");
    }

    second = SetUnhandledExceptionFilter(ending_filter);
    if (second == (void *) continuing_filter) {
        app_report(out, "PREVIOUS=", "continuing");
    }

    RaiseException(0xE0005EC2UL, 0, 0, 0);

    app_report(out, "FILTER=", "not-ended");
    ExitProcess(1);
}
