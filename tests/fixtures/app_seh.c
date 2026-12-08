/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The M12 program. It does what compiler-generated SEH setup does -- read the
 * chain head at FS:[0], push a registration record, make it the head, and take
 * it off again -- and checks each step, reporting the verdict as its exit
 * status (ADR-029).
 *
 * Every read of the thread block goes through the FS selector, which is how a
 * compiled program reaches it. Knowing where the block is in memory would say
 * nothing about whether FS points at it.
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) unsigned long __stdcall GetFileType(void *hFile);

/* Declared here rather than shared with the kernel, so the two statements of
 * the layout have to agree for the code to arrive. */
typedef struct EXCEPTION_RECORD
{
    unsigned long ExceptionCode;
    unsigned long ExceptionFlags;
    struct EXCEPTION_RECORD *ExceptionRecord;
    void *ExceptionAddress;
    unsigned long NumberParameters;
    unsigned long ExceptionInformation[15];
} EXCEPTION_RECORD;

typedef struct
{
    EXCEPTION_RECORD *ExceptionRecord;
    void *ContextRecord;
} EXCEPTION_POINTERS;

__declspec(dllimport) long __stdcall UnhandledExceptionFilter(EXCEPTION_POINTERS *ExceptionInfo);

#define END_OF_CHAIN 0xFFFFFFFFUL
#define EXCEPTION_ACCESS_VIOLATION 0xC0000005UL
#define EXCEPTION_EXECUTE_HANDLER 1
#define ERROR_INVALID_HANDLE 6
#define ERROR_INVALID_PARAMETER 87

/* kernel-abi.md section 11. */
#define TEB_EXCEPTION_LIST 0
#define TEB_STACK_HIGH 4
#define TEB_STACK_LOW 8
#define TEB_LAST_ERROR 12

static unsigned long checks;

static int stack_balanced = 1;

static unsigned long before_call;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static unsigned long fs_read(unsigned long offset)
{
    unsigned long value;

    __asm__ __volatile__("movl %%fs:(%1), %0" : "=r"(value) : "r"(offset));

    return value;
}

/* Registered but never called: nothing here raises an exception. */
static int seh_handler(void)
{
    return 1;
}

typedef struct
{
    unsigned long head;
    unsigned long esp;
    unsigned long previous;
    unsigned long handler;
} Registration;

/*
 * One block, so that nothing the compiler does can move the stack between the
 * push and the reads that describe it. The record is taken off again and the
 * previous head put back before the block ends, exactly as a function's __try
 * epilogue would.
 */
static void register_and_unregister(Registration *seen)
{
    unsigned long head;
    unsigned long esp;
    unsigned long previous;
    unsigned long handler;

    __asm__ __volatile__("movl %%fs:0, %%eax\n\t"
                         "pushl %[routine]\n\t"
                         "pushl %%eax\n\t"
                         "movl %%esp, %%fs:0\n\t"
                         "movl %%fs:0, %[head]\n\t"
                         "movl %%esp, %[esp]\n\t"
                         "movl (%%esp), %[previous]\n\t"
                         "movl 4(%%esp), %[handler]\n\t"
                         "popl %%eax\n\t"
                         "movl %%eax, %%fs:0\n\t"
                         "addl $4, %%esp\n\t"
                         : [head] "=&r"(head), [esp] "=&r"(esp), [previous] "=&r"(previous),
                           [handler] "=&r"(handler)
                         : [routine] "i"(seh_handler)
                         : "eax", "memory");

    seen->head = head;
    seen->esp = esp;
    seen->previous = previous;
    seen->handler = handler;
}

static int check_stack_bounds(void)
{
    unsigned long esp = app_stack_pointer();

    return fs_read(TEB_STACK_LOW) < esp && esp <= fs_read(TEB_STACK_HIGH);
}

/*
 * Two different errors, each read both ways, so the slot is shown to follow
 * the error rather than to hold one value by coincidence.
 */
static int check_last_error_slot(void)
{
    void *bogus;
    unsigned long error;

    CALL(bogus = GetStdHandle(0));
    CALL(error = GetLastError());

    if (bogus != (void *) -1 || error != ERROR_INVALID_PARAMETER ||
        fs_read(TEB_LAST_ERROR) != ERROR_INVALID_PARAMETER) {
        return 0;
    }

    CALL(GetFileType((void *) 2));
    CALL(error = GetLastError());

    return error == ERROR_INVALID_HANDLE && fs_read(TEB_LAST_ERROR) == ERROR_INVALID_HANDLE;
}

static int check_unhandled_filter(void)
{
    EXCEPTION_RECORD record;
    EXCEPTION_POINTERS pointers;
    long with_record;
    long without_record;

    app_fill(&record, 0, sizeof(record));
    record.ExceptionCode = EXCEPTION_ACCESS_VIOLATION;
    pointers.ExceptionRecord = &record;
    pointers.ContextRecord = 0;

    CALL(with_record = UnhandledExceptionFilter(&pointers));
    CALL(without_record = UnhandledExceptionFilter(0));

    return with_record == EXCEPTION_EXECUTE_HANDLER && without_record == EXCEPTION_EXECUTE_HANDLER;
}

/* The link a frame holds, or the chain's end when there is no frame to read. */
static unsigned long beyond(unsigned long frame)
{
    return frame == END_OF_CHAIN ? END_OF_CHAIN : *(const unsigned long *) frame;
}

void mainCRTStartup(void)
{
    void *out;
    char text[9];
    Registration seen;
    unsigned long initial = fs_read(TEB_EXCEPTION_LIST);

    CALL(out = GetStdHandle(STD_OUTPUT_HANDLE));

    /* KERNEL32's base frame heads the chain, on the stack, and ends it. */
    if (fs_read(TEB_STACK_LOW) <= initial && initial <= fs_read(TEB_STACK_HIGH) - 8 &&
        *(const unsigned long *) initial == END_OF_CHAIN) {
        checks |= APP_SEH_FS_INITIAL;
    }

    register_and_unregister(&seen);

    /* The new head is the record just pushed, and the record links to the head
     * it replaced and names the handler that was pushed with it. */
    if (seen.head == seen.esp && seen.previous == initial &&
        seen.handler == (unsigned long) seh_handler) {
        checks |= APP_SEH_PUSH;
    }

    if (fs_read(TEB_EXCEPTION_LIST) == initial) {
        checks |= APP_SEH_RESTORE;
    }

    if (check_stack_bounds()) {
        checks |= APP_SEH_STACK_BOUNDS;
    }

    if (check_last_error_slot()) {
        checks |= APP_SEH_LAST_ERROR_SLOT;
    }

    if (check_unhandled_filter()) {
        checks |= APP_SEH_UNHANDLED_FILTER;
    }

    /* What lies beyond the base frame, before and after: the chain's end. */
    app_hex8(beyond(initial), text);
    app_report(out, "SEH=", text);

    app_hex8(beyond(fs_read(TEB_EXCEPTION_LIST)), text);
    app_report(out, "SEH-AFTER=", text);

    if (stack_balanced) {
        checks |= APP_SEH_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
