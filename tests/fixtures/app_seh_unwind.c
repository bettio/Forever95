/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * RtlUnwind as a compiler's __except calls it (ADR-247): a frame that takes an
 * exception unwinds every newer frame and goes on in its own function, never
 * returning to the dispatch. The frame is try_call's, written below in
 * assembly as _except_handler3 would do it; the program judges what each
 * handler was told and reports the verdict as its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void __stdcall RaiseException(unsigned long dwExceptionCode,
                                                    unsigned long dwExceptionFlags,
                                                    unsigned long nNumberOfArguments,
                                                    const unsigned long *lpArguments);
__declspec(dllimport) void __stdcall RtlUnwind(void *TargetFrame, void *TargetIp,
                                               void *ExceptionRecord, void *ReturnValue);

typedef struct EXCEPTION_RECORD
{
    unsigned long ExceptionCode;
    unsigned long ExceptionFlags;
    struct EXCEPTION_RECORD *ExceptionRecord;
    void *ExceptionAddress;
    unsigned long NumberParameters;
    unsigned long ExceptionInformation[15];
} EXCEPTION_RECORD;

typedef struct Frame
{
    struct Frame *next;
    void *handler;
} Frame;

#define CONTINUE_EXECUTION 0
#define CONTINUE_SEARCH 1
#define NONCONTINUABLE 0x01
#define UNWINDING 0x02
#define EXIT_UNWIND 0x04
#define CHAIN_END ((Frame *) 0xFFFFFFFFUL)

#define STATUS_NONCONTINUABLE_EXCEPTION 0xC0000025UL
#define STATUS_INVALID_DISPOSITION 0xC0000026UL
#define STATUS_UNWIND 0xC0000027UL
#define STATUS_INVALID_UNWIND_TARGET 0xC0000029UL

#define CODE_ORDER 0xE0007A01UL
#define CODE_STUCK 0xE0007A02UL
#define CODE_ODD 0xE0007A03UL
#define CODE_COLLIDE 0xE0007A04UL

/* Read by try_call's assembly, so not static. */
void *rtl_unwind_entry;
unsigned long try_accepts(EXCEPTION_RECORD *record);
unsigned long try_call(void (*function)(void));

/*
 * try_call(function): calls function under a frame of its own and answers 0
 * when it returns, or the code of the exception its frame took. The frame
 * keeps the stack and EBP to go on with and where; its handler, taking an
 * exception try_accepts takes, unwinds the newer frames with RtlUnwind and
 * goes on there with the code in EAX.
 */
__asm__(".text\n"
        ".globl _try_call\n"
        "_try_call:\n"
        "    pushl %ebp\n"
        "    movl %esp, %ebp\n"
        "    pushl %ebx\n"
        "    pushl %esi\n"
        "    pushl %edi\n"
        "    subl $24, %esp\n"
        "    movl %fs:0, %eax\n"
        "    movl %eax, 0(%esp)\n"
        "    movl $_try_handler, 4(%esp)\n"
        "    movl %esp, 8(%esp)\n"
        "    movl %ebp, 12(%esp)\n"
        "    movl $1f, 16(%esp)\n"
        "    movl $0, 20(%esp)\n"
        "    movl %esp, %fs:0\n"
        "    call *8(%ebp)\n"
        "    xorl %eax, %eax\n"
        "1:\n"
        "    movl 0(%esp), %ecx\n"
        "    movl %ecx, %fs:0\n"
        "    addl $24, %esp\n"
        "    popl %edi\n"
        "    popl %esi\n"
        "    popl %ebx\n"
        "    popl %ebp\n"
        "    ret\n"
        "_try_handler:\n"
        "    movl 4(%esp), %eax\n"
        "    testl $6, 4(%eax)\n"
        "    jnz 2f\n"
        "    pushl %eax\n"
        "    call _try_accepts\n"
        "    addl $4, %esp\n"
        "    testl %eax, %eax\n"
        "    jz 2f\n"
        "    movl 4(%esp), %eax\n"
        "    movl 8(%esp), %edx\n"
        "    movl (%eax), %ecx\n"
        "    movl %ecx, 20(%edx)\n"
        "    pushl $0\n"
        "    pushl %eax\n"
        "    pushl $0\n"
        "    pushl %edx\n"
        "    call *_rtl_unwind_entry\n"
        "    movl 8(%esp), %edx\n"
        "    movl 20(%edx), %eax\n"
        "    movl 12(%edx), %ebp\n"
        "    movl 8(%edx), %esp\n"
        "    jmp *16(%esp)\n"
        "2:\n"
        "    movl $1, %eax\n"
        "    ret\n");

static unsigned long checks;

static int stack_balanced = 1;

static unsigned long before_call;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static Frame *chain_head(void)
{
    Frame *head;

    __asm__ __volatile__("movl %%fs:0, %0" : "=r"(head));

    return head;
}

static void set_chain_head(Frame *head)
{
    __asm__ __volatile__("movl %0, %%fs:0" : : "r"(head) : "memory");
}

static void push_frame(Frame *frame, void *handler)
{
    frame->handler = handler;
    frame->next = chain_head();
    set_chain_head(frame);
}

/* What the handlers heard, in order: frame letter, code's last byte, flags. */
static unsigned long heard[16];
static unsigned long heard_count;
static unsigned long accept_code;
static unsigned long accepted_cause;

static void hear(unsigned long letter, EXCEPTION_RECORD *record)
{
    if (heard_count < sizeof(heard) / sizeof(heard[0])) {
        heard[heard_count] = (letter << 16) | ((record->ExceptionCode & 0xFF) << 8) |
                             (record->ExceptionFlags & 0xFF);
    }
    heard_count++;
}

unsigned long try_accepts(EXCEPTION_RECORD *record)
{
    if (record->ExceptionCode != accept_code) {
        return 0;
    }
    accepted_cause = record->ExceptionRecord != 0 ? record->ExceptionRecord->ExceptionCode : 0;

    return 1;
}

static unsigned long __cdecl b_handler(EXCEPTION_RECORD *record, Frame *frame, void *context,
                                       void *dispatcher)
{
    (void) frame;
    (void) context;
    (void) dispatcher;

    hear('B', record);

    return CONTINUE_SEARCH;
}

static unsigned long __cdecl c_handler(EXCEPTION_RECORD *record, Frame *frame, void *context,
                                       void *dispatcher)
{
    (void) frame;
    (void) context;
    (void) dispatcher;

    hear('C', record);

    return CONTINUE_SEARCH;
}

/*
 * The two frames in one struct, the newer first: a stack holds a newer frame
 * below an older one, and separate locals may be laid out either way.
 */
static void raise_under_two_frames(void)
{
    struct
    {
        Frame c;
        Frame b;
    } frames;

    push_frame(&frames.b, b_handler);
    push_frame(&frames.c, c_handler);
    RaiseException(CODE_ORDER, 0, 0, 0);
}

/*
 * The frame that took it unwinds the two newer ones, newest first, each
 * told EXCEPTION_UNWINDING with the exception's own record; the chain is
 * left with try_call's frame, which try_call takes off.
 */
static void check_order(void)
{
    Frame *initial = chain_head();
    unsigned long code;

    heard_count = 0;
    accept_code = CODE_ORDER;
    CALL(code = try_call(raise_under_two_frames));

    if (code == CODE_ORDER && heard_count == 4 && heard[0] == (('C' << 16) | 0x0100) &&
        heard[1] == (('B' << 16) | 0x0100) && heard[2] == (('C' << 16) | 0x0100 | UNWINDING) &&
        heard[3] == (('B' << 16) | 0x0100 | UNWINDING) && chain_head() == initial) {
        checks |= APP_SEHU_ORDER;
    }
}

/* RtlUnwind called directly: its record, the registers it keeps and its answer. */
static struct
{
    unsigned long eax;
    unsigned long ebx;
    unsigned long esi;
    unsigned long edi;
    unsigned long ebp;
    unsigned long head;
} direct;

static unsigned long direct_code;
static unsigned long direct_flags;
static unsigned long y_heard;

static unsigned long __cdecl x_handler(EXCEPTION_RECORD *record, Frame *frame, void *context,
                                       void *dispatcher)
{
    (void) frame;
    (void) context;
    (void) dispatcher;

    direct_code = record->ExceptionCode;
    direct_flags = record->ExceptionFlags;

    return CONTINUE_SEARCH;
}

static unsigned long __cdecl y_handler(EXCEPTION_RECORD *record, Frame *frame, void *context,
                                       void *dispatcher)
{
    (void) record;
    (void) frame;
    (void) context;
    (void) dispatcher;

    y_heard++;

    return CONTINUE_SEARCH;
}

static Frame *direct_target;

/*
 * Two frames of one function, in one structure: a struct's members are laid
 * out in order, so the newer frame is the lower, as a newer function's is.
 */
static void check_direct(void)
{
    Frame *initial = chain_head();
    struct
    {
        Frame x;
        Frame y;
    } frames;

    push_frame(&frames.y, y_handler);
    push_frame(&frames.x, x_handler);
    direct_target = &frames.y;
    __asm__ __volatile__("pushl %%ebp\n\t"
                         "pushl %%ebx\n\t"
                         "pushl %%esi\n\t"
                         "pushl %%edi\n\t"
                         "movl $0x11111111, %%ebx\n\t"
                         "movl $0x22222222, %%esi\n\t"
                         "movl $0x33333333, %%edi\n\t"
                         "movl $0x44444444, %%ebp\n\t"
                         "pushl $0x12345678\n\t"
                         "pushl $0\n\t"
                         "pushl $0\n\t"
                         "pushl %[target]\n\t"
                         "call *%[entry]\n\t"
                         "movl %%eax, %[eax]\n\t"
                         "movl %%ebx, %[ebx]\n\t"
                         "movl %%esi, %[esi]\n\t"
                         "movl %%edi, %[edi]\n\t"
                         "movl %%ebp, %[ebp]\n\t"
                         "movl %%fs:0, %%eax\n\t"
                         "movl %%eax, %[head]\n\t"
                         "popl %%edi\n\t"
                         "popl %%esi\n\t"
                         "popl %%ebx\n\t"
                         "popl %%ebp\n\t"
                         : [eax] "=m"(direct.eax), [ebx] "=m"(direct.ebx), [esi] "=m"(direct.esi),
                           [edi] "=m"(direct.edi), [ebp] "=m"(direct.ebp), [head] "=m"(direct.head)
                         : [target] "m"(direct_target), [entry] "m"(rtl_unwind_entry)
                         : "eax", "ecx", "edx", "memory");
    set_chain_head(initial);

    if (direct_code == STATUS_UNWIND && direct_flags == UNWINDING && y_heard == 0 &&
        direct.head == (unsigned long) &frames.y) {
        checks |= APP_SEHU_RECORD;
    }

    if (direct.eax == 0x12345678 && direct.ebx == 0x11111111 && direct.esi == 0x22222222 &&
        direct.edi == 0x33333333 && direct.ebp == 0x44444444) {
        checks |= APP_SEHU_RETURN;
    }
}

/* With no target, every frame is unwound and told so. */
static unsigned long exit_flags;

static unsigned long __cdecl exit_handler(EXCEPTION_RECORD *record, Frame *frame, void *context,
                                          void *dispatcher)
{
    (void) frame;
    (void) context;
    (void) dispatcher;

    exit_flags = record->ExceptionFlags;

    return CONTINUE_SEARCH;
}

static void check_exit_unwind(void)
{
    Frame *initial = chain_head();
    Frame frame;
    Frame *after;

    push_frame(&frame, exit_handler);
    CALL(RtlUnwind(0, 0, 0, 0));
    after = chain_head();
    set_chain_head(initial);

    if (exit_flags == (UNWINDING | EXIT_UNWIND) && after == CHAIN_END && initial == CHAIN_END) {
        checks |= APP_SEHU_EXIT;
    }
}

/* A handler continuing a noncontinuable exception, or answering nonsense. */
static unsigned long stubborn_answer;

static unsigned long __cdecl stubborn_handler(EXCEPTION_RECORD *record, Frame *frame,
                                              void *context, void *dispatcher)
{
    (void) frame;
    (void) context;
    (void) dispatcher;

    if (record->ExceptionCode == CODE_STUCK || record->ExceptionCode == CODE_ODD) {
        return stubborn_answer;
    }

    return CONTINUE_SEARCH;
}

static void raise_stuck(void)
{
    Frame frame;

    push_frame(&frame, stubborn_handler);
    RaiseException(CODE_STUCK, NONCONTINUABLE, 0, 0);
}

static void raise_odd(void)
{
    Frame frame;

    push_frame(&frame, stubborn_handler);
    RaiseException(CODE_ODD, 0, 0, 0);
}

static void check_raised_over(void)
{
    unsigned long code;

    stubborn_answer = CONTINUE_EXECUTION;
    accept_code = STATUS_NONCONTINUABLE_EXCEPTION;
    accepted_cause = 0;
    CALL(code = try_call(raise_stuck));
    if (code == STATUS_NONCONTINUABLE_EXCEPTION && accepted_cause == CODE_STUCK) {
        checks |= APP_SEHU_NONCONTINUABLE;
    }

    stubborn_answer = 7;
    accept_code = STATUS_INVALID_DISPOSITION;
    accepted_cause = 0;
    CALL(code = try_call(raise_odd));
    if (code == STATUS_INVALID_DISPOSITION && accepted_cause == CODE_ODD) {
        checks |= APP_SEHU_DISPOSITION;
    }
}

/*
 * An unwind started from inside a handler that is itself being unwound
 * collides with the first: it goes on from that handler's frame instead of
 * asking the handler again.
 */
static Frame *collide_target;
static unsigned long collide_calls;

static unsigned long __cdecl colliding_handler(EXCEPTION_RECORD *record, Frame *frame,
                                               void *context, void *dispatcher)
{
    (void) frame;
    (void) context;
    (void) dispatcher;

    if ((record->ExceptionFlags & UNWINDING) == 0) {
        return CONTINUE_SEARCH;
    }

    collide_calls++;
    if (collide_calls == 1) {
        RtlUnwind(collide_target, 0, 0, 0);
    }

    return CONTINUE_SEARCH;
}

static void raise_colliding(void)
{
    Frame frame;

    collide_target = chain_head();
    push_frame(&frame, colliding_handler);
    RaiseException(CODE_COLLIDE, 0, 0, 0);
}

static void check_collided(void)
{
    unsigned long code;

    collide_calls = 0;
    accept_code = CODE_COLLIDE;
    CALL(code = try_call(raise_colliding));

    if (code == CODE_COLLIDE && collide_calls == 1) {
        checks |= APP_SEHU_COLLIDED;
    }
}

/* A target newer than a frame still on the chain is no target. */
static void unwind_past_nothing(void)
{
    Frame frame;

    push_frame(&frame, b_handler);
    RtlUnwind((Frame *) (app_stack_pointer() - 256), 0, 0, 0);
}

static void check_target(void)
{
    unsigned long code;

    heard_count = 0;
    accept_code = STATUS_INVALID_UNWIND_TARGET;
    CALL(code = try_call(unwind_past_nothing));

    if (code == STATUS_INVALID_UNWIND_TARGET) {
        checks |= APP_SEHU_TARGET;
    }
}

void mainCRTStartup(void)
{
    Frame *initial = chain_head();

    rtl_unwind_entry = (void *) RtlUnwind;

    check_order();
    check_direct();
    check_exit_unwind();
    check_raised_over();
    check_collided();
    check_target();

    if (chain_head() == initial) {
        checks |= APP_SEHU_CHAIN_KEPT;
    }

    if (stack_balanced) {
        checks |= APP_SEHU_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
