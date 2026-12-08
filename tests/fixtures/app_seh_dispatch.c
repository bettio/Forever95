/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * RaiseException offered to the frames this program registers at FS:[0], as a
 * compiler's __try registers them (ADR-247). Each handler writes down what it
 * was handed; the program judges it after the call and reports the verdict as
 * its exit status (ADR-029). There is no C runtime, so no frame is registered
 * but the ones built here.
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void __stdcall RaiseException(unsigned long dwExceptionCode,
                                                    unsigned long dwExceptionFlags,
                                                    unsigned long nNumberOfArguments,
                                                    const unsigned long *lpArguments);

/* Declared here rather than shared with the kernel, so two statements of each layout meet. */
typedef struct EXCEPTION_RECORD
{
    unsigned long ExceptionCode;
    unsigned long ExceptionFlags;
    struct EXCEPTION_RECORD *ExceptionRecord;
    void *ExceptionAddress;
    unsigned long NumberParameters;
    unsigned long ExceptionInformation[15];
} EXCEPTION_RECORD;

/* Windows 95's i386 CONTEXT: 0xCC bytes, the floating point area unread here. */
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
#define CONTINUE_SEARCH 1
#define NESTED_CALL 0x10
#define CONTEXT_RAISED 0x0001001FUL
#define KERNEL32_BASE 0xBFF70000UL

#define CODE_PROBE 0xE0005EB1UL
#define CODE_RESUME 0xE0005EB2UL
#define CODE_SEARCH 0xE0005EB3UL
#define CODE_FIRST 0xE0005EB4UL
#define CODE_SECOND 0xE0005EB5UL
#define CODE_ARGUMENTS 0xE0005EB6UL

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

static void push_frame(Frame *frame, void *handler)
{
    frame->handler = handler;
    frame->next = chain_head();
    __asm__ __volatile__("movl %0, %%fs:0" : : "r"(frame) : "memory");
}

static void pop_frame(Frame *frame)
{
    __asm__ __volatile__("movl %0, %%fs:0" : : "r"(frame->next) : "memory");
}

/* What the probing handler was handed. */
static EXCEPTION_RECORD seen_record;
static CONTEXT seen_context;
static EXCEPTION_RECORD *seen_record_at;

/* A struct copy would be a call to memcpy, which no C runtime here provides. */
static void copy_bytes(void *to, const void *from, unsigned long count)
{
    unsigned char *out = (unsigned char *) to;
    const unsigned char *in = (const unsigned char *) from;

    for (unsigned long index = 0; index < count; index++) {
        out[index] = in[index];
    }
}

static unsigned long __cdecl probe_handler(EXCEPTION_RECORD *record, Frame *frame,
                                           CONTEXT *context, void *dispatcher)
{
    (void) frame;
    (void) dispatcher;

    seen_record_at = record;
    copy_bytes(&seen_record, record, sizeof(seen_record));
    copy_bytes(&seen_context, context, sizeof(seen_context));

    return CONTINUE_EXECUTION;
}

/* The registers and the place the probe's call came back with. */
static struct
{
    unsigned long ebx;
    unsigned long esi;
    unsigned long edi;
    unsigned long ebp;
    unsigned long esp;
    unsigned long eip;
} after;

static void *raise_entry;
static unsigned long probe_arguments[2] = {0xA1, 0xA2};

/*
 * The call in assembly, so the registers it is made with are known and the
 * place it returns to has a name. Everything the block reads or writes is
 * static, never relative to a stack the pushes move.
 */
static void raise_with_known_registers(void)
{
    __asm__ __volatile__("pushl %%ebp\n\t"
                         "pushl %%ebx\n\t"
                         "pushl %%esi\n\t"
                         "pushl %%edi\n\t"
                         "movl $0x11111111, %%ebx\n\t"
                         "movl $0x22222222, %%esi\n\t"
                         "movl $0x33333333, %%edi\n\t"
                         "movl $0x44444444, %%ebp\n\t"
                         "pushl %[arguments]\n\t"
                         "pushl $2\n\t"
                         "pushl $0x80000000\n\t"
                         "pushl %[code]\n\t"
                         "call *%[entry]\n\t"
                         "1:\n\t"
                         "movl %%ebx, %[ebx]\n\t"
                         "movl %%esi, %[esi]\n\t"
                         "movl %%edi, %[edi]\n\t"
                         "movl %%ebp, %[ebp]\n\t"
                         "movl %%esp, %[esp]\n\t"
                         "movl $1b, %[eip]\n\t"
                         "popl %%edi\n\t"
                         "popl %%esi\n\t"
                         "popl %%ebx\n\t"
                         "popl %%ebp\n\t"
                         : [ebx] "=m"(after.ebx), [esi] "=m"(after.esi), [edi] "=m"(after.edi),
                           [ebp] "=m"(after.ebp), [esp] "=m"(after.esp), [eip] "=m"(after.eip)
                         : [arguments] "i"(probe_arguments), [code] "i"(CODE_PROBE),
                           [entry] "m"(raise_entry)
                         : "eax", "ecx", "edx", "memory");
}

/*
 * The handler hears Windows 95's record and CONTEXT (Q100SEH's rec, ctx and
 * ctx2 lines in its REF trace). The CONTEXT is RaiseException's own state at
 * the call that raises: EIP, which is the exception's address too, a place in
 * KERNEL32 below the export; ESP 108 bytes below where the caller goes on; the
 * record in EAX, with RaiseException's frame 0x50 above it; ESI and EDX just
 * past the copied arguments, ECX -1, the flags 246h; the caller's EBX and EDI
 * kept. The record has only EXCEPTION_NONCONTINUABLE of the flags.
 */
static void check_probe(void)
{
    Frame frame;
    unsigned long record_at;

    push_frame(&frame, probe_handler);
    CALL(raise_with_known_registers());
    pop_frame(&frame);

    if (seen_record.ExceptionCode == CODE_PROBE && seen_record.ExceptionFlags == 0 &&
        seen_record.ExceptionRecord == 0 && seen_record.NumberParameters == 2 &&
        seen_record.ExceptionInformation[0] == 0xA1 &&
        seen_record.ExceptionInformation[1] == 0xA2 &&
        (unsigned long) seen_record.ExceptionAddress == seen_context.Eip) {
        checks |= APP_SEHD_RECORD;
    }

    record_at = seen_context.Eax;
    if (seen_context.ContextFlags == CONTEXT_RAISED && seen_context.Eip >= KERNEL32_BASE &&
        seen_context.Eip < (unsigned long) raise_entry && seen_context.Esp == after.esp - 108 &&
        seen_context.Ebx == 0x11111111 && seen_context.Edi == 0x33333333 &&
        seen_context.Esi == record_at + 0x1C && seen_context.Ebp == record_at + 0x50 &&
        seen_context.Ecx == 0xFFFFFFFFUL &&
        seen_context.Edx == (unsigned long) probe_arguments + 8 && seen_context.EFlags == 0x246 &&
        seen_context.SegCs == 0x1B && seen_context.SegSs == 0x23) {
        checks |= APP_SEHD_CONTEXT;
    }

    if (after.ebx == 0x11111111 && after.esi == 0x22222222 && after.edi == 0x33333333 &&
        after.ebp == 0x44444444) {
        checks |= APP_SEHD_RETURN;
    }
}

/*
 * A handler that moves where execution goes on, and what EAX holds there. The
 * CONTEXT is RaiseException's own, so going on in the caller's code takes
 * the caller's stack and frame too, and leaves the other registers
 * RaiseException's.
 */
static unsigned long resume_at;
static unsigned long resume_esp;
static unsigned long resume_ebp;

static unsigned long __cdecl resume_handler(EXCEPTION_RECORD *record, Frame *frame,
                                            CONTEXT *context, void *dispatcher)
{
    (void) record;
    (void) frame;
    (void) dispatcher;

    context->Eip = resume_at;
    context->Esp = resume_esp;
    context->Ebp = resume_ebp;
    context->Eax = 0x5EB05EB0;

    return CONTINUE_EXECUTION;
}

static void check_resume(void)
{
    Frame frame;
    unsigned long landed = 0;
    unsigned long eax = 0;

    push_frame(&frame, resume_handler);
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
                         "movl %%eax, %[eax]\n\t"
                         "movl $1, %[landed]\n\t"
                         "4:\n\t"
                         : [resume] "=m"(resume_at), [esp] "=m"(resume_esp),
                           [ebp] "=m"(resume_ebp), [landed] "+m"(landed), [eax] "+m"(eax)
                         : [code] "i"(CODE_RESUME), [entry] "m"(raise_entry)
                         : "eax", "ebx", "ecx", "edx", "esi", "edi", "memory");
    pop_frame(&frame);

    if (landed == 1 && eax == 0x5EB05EB0) {
        checks |= APP_SEHD_RESUME;
    }
}

/* The order frames are offered in, and the frame each was handed. */
static unsigned long offered[8];
static unsigned long offered_count;

static void note(unsigned long value)
{
    if (offered_count < sizeof(offered) / sizeof(offered[0])) {
        offered[offered_count] = value;
    }
    offered_count++;
}

/*
 * Two frames of one function, kept in the order a stack gives frames: the
 * newer, which is pushed last, below the older. Separate locals may be laid
 * out either way, and Windows 95's dispatch refuses a next frame below the
 * last.
 */
typedef struct
{
    Frame inner;
    Frame outer;
} FramePair;

static Frame *outer_frame;
static Frame *inner_frame;

static unsigned long __cdecl outer_handler(EXCEPTION_RECORD *record, Frame *frame,
                                           CONTEXT *context, void *dispatcher)
{
    (void) context;
    (void) dispatcher;

    note(frame == outer_frame ? 0x0E00 | (record->ExceptionCode & 0xFF) : 0xBAD);

    return CONTINUE_EXECUTION;
}

static unsigned long __cdecl searching_handler(EXCEPTION_RECORD *record, Frame *frame,
                                               CONTEXT *context, void *dispatcher)
{
    (void) context;
    (void) dispatcher;

    note(frame == inner_frame ? 0x1100 | (record->ExceptionCode & 0xFF) : 0xBAD);

    return CONTINUE_SEARCH;
}

static void check_search_order(void)
{
    FramePair frames;

    outer_frame = &frames.outer;
    inner_frame = &frames.inner;
    offered_count = 0;
    push_frame(&frames.outer, outer_handler);
    push_frame(&frames.inner, searching_handler);
    CALL(RaiseException(CODE_SEARCH, 0, 0, 0));
    pop_frame(&frames.inner);
    pop_frame(&frames.outer);

    if (offered_count == 2 && offered[0] == (0x1100 | (CODE_SEARCH & 0xFF)) &&
        offered[1] == (0x0E00 | (CODE_SEARCH & 0xFF))) {
        checks |= APP_SEHD_SEARCH_ORDER;
    }
}

/*
 * An exception raised while a handler runs reaches that handler's frame
 * again, marked as nested, and is settled there: the frames beyond it never
 * see it.
 */
static unsigned long nested_flags;

static unsigned long __cdecl nesting_handler(EXCEPTION_RECORD *record, Frame *frame,
                                             CONTEXT *context, void *dispatcher)
{
    (void) context;
    (void) dispatcher;

    note(frame == inner_frame ? 0x2200 | (record->ExceptionCode & 0xFF) : 0xBAD);

    if (record->ExceptionCode == CODE_FIRST) {
        RaiseException(CODE_SECOND, 0, 0, 0);
    } else {
        nested_flags = record->ExceptionFlags;
    }

    return CONTINUE_EXECUTION;
}

static void check_nested(void)
{
    FramePair frames;

    outer_frame = &frames.outer;
    inner_frame = &frames.inner;
    offered_count = 0;
    nested_flags = 0;
    push_frame(&frames.outer, outer_handler);
    push_frame(&frames.inner, nesting_handler);
    CALL(RaiseException(CODE_FIRST, 0, 0, 0));
    pop_frame(&frames.inner);
    pop_frame(&frames.outer);

    if (offered_count == 2 && offered[0] == (0x2200 | (CODE_FIRST & 0xFF)) &&
        offered[1] == (0x2200 | (CODE_SECOND & 0xFF)) && (nested_flags & NESTED_CALL) != 0) {
        checks |= APP_SEHD_NESTED;
    }
}

/*
 * At most fifteen arguments are kept, and none without an array to read them
 * from. Which call raised is noted beside: a slot past NumberParameters holds
 * whatever the stack held, as Windows 95's does.
 */
static unsigned long argument_counts[2];
static unsigned long argument_case;

static unsigned long __cdecl counting_handler(EXCEPTION_RECORD *record, Frame *frame,
                                              CONTEXT *context, void *dispatcher)
{
    (void) frame;
    (void) context;
    (void) dispatcher;

    argument_counts[argument_case] = record->NumberParameters;

    return CONTINUE_EXECUTION;
}

static void check_arguments(void)
{
    static unsigned long many[20];
    Frame frame;

    for (unsigned long index = 0; index < 20; index++) {
        many[index] = 1000 + index;
    }
    push_frame(&frame, counting_handler);
    argument_case = 0;
    CALL(RaiseException(CODE_ARGUMENTS, 0, 20, many));
    argument_case = 1;
    CALL(RaiseException(CODE_ARGUMENTS, 0, 3, 0));
    pop_frame(&frame);

    if (argument_counts[0] == 15 && argument_counts[1] == 0) {
        checks |= APP_SEHD_ARGUMENTS;
    }
}

void mainCRTStartup(void)
{
    Frame *initial = chain_head();

    raise_entry = (void *) RaiseException;

    check_probe();
    check_resume();
    check_search_order();
    check_nested();
    check_arguments();

    /* Every dispatch took its own frames off again. */
    if (chain_head() == initial) {
        checks |= APP_SEHD_CHAIN_KEPT;
    }

    if (stack_balanced) {
        checks |= APP_SEHD_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
