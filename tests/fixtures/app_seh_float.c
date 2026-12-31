/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The coprocessor's errors that a program does not mask, as its own handler is
 * told them: each kind once, then the ways to go on from one, one that comes
 * after another that is masked, which is the one told, and last a thread that
 * ends with one. Every line has what the record and the CONTEXT hold,
 * addresses as offsets into the case's code; Windows 95 prints the same
 * (Q132X87). Where the program was as it was told is left out: there it is at
 * the coprocessor's next instruction, for the error comes as an interrupt. A
 * machine of QEMU's tells Windows 95 of the first one alone, so there each has
 * a machine of its own.
 */

#include "app_support.h"

__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall CreateThread(void *security, unsigned long stack,
                                                   unsigned long(__stdcall *start)(void *),
                                                   void *argument, unsigned long flags,
                                                   unsigned long *id);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *object,
                                                                  unsigned long milliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *object);

typedef struct
{
    unsigned long ExceptionCode;
    unsigned long ExceptionFlags;
    void *ExceptionRecord;
    unsigned long ExceptionAddress;
    unsigned long NumberParameters;
    unsigned long ExceptionInformation[15];
} EXCEPTION_RECORD;

typedef struct
{
    unsigned long ContextFlags;
    unsigned long Dr[6];
    unsigned long ControlWord;
    unsigned long StatusWord;
    unsigned long TagWord;
    unsigned long ErrorOffset;
    unsigned long ErrorSelector;
    unsigned long DataOffset;
    unsigned long DataSelector;
    unsigned char RegisterArea[80];
    unsigned long Cr0NpxState;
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

#define EXCEPTION_UNWINDING 6UL
#define CONTINUE_EXECUTION 0
#define CONTINUE_SEARCH 1
#define ERRORS 0x3FUL
/* An unmasked error's summary and the busy bit, which only the processor sets and clears. */
#define ERROR_WAITS 0x8080UL
#define STATUS_CLEARED 0x80FFUL
#define UNMASKED 0x0240
#define MASKED 0x027F
#define INVALID_MASKED 0x0241
#define DENORMAL_MASKED 0x0242
#define DIVISION_MASKED 0x0244
#define OVERFLOW_MASKED 0x0248
#define TRIES 4

/* What the handler does about an error. */
typedef enum
{
    LeavesTheCase,
    MasksIt,
    ClearsIt,
    ChangesNothing
} Way;

/* Named by the cases' code. */
volatile double zero_ = 0.0;
volatile double five_ = 5.0;
volatile double three_ = 3.0;
volatile double minus_ = -1.0;
volatile double big_ = 1.0e300;
volatile double small_ = 1.0e-300;
volatile unsigned long denormal_[2] = {1, 0};
volatile double result_;

static EXCEPTION_RECORD record;
static CONTEXT context;
static unsigned short live_status;
static int times;
static Way way;
static unsigned long back_esp;
static unsigned long back_ebp;
extern char went_on[] __asm__("went_on");

static char line[200];
static unsigned int line_length;

static void put(const char *text)
{
    unsigned long written;

    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, app_strlen(text), &written, 0);
}

static void add(const char *text)
{
    while (*text != '\0' && line_length + 3 < sizeof(line)) {
        line[line_length++] = *text++;
    }
}

static void add_hex(const char *what, unsigned long value, int digits)
{
    char text[9];
    int place;

    for (place = 0; place < digits; place++) {
        text[place] = "0123456789ABCDEF"[value >> (4 * (digits - 1 - place)) & 15UL];
    }
    text[digits] = '\0';
    add(what);
    add(text);
}

static void end_line(void)
{
    line[line_length++] = '\r';
    line[line_length++] = '\n';
    line[line_length] = '\0';
    put(line);
    line_length = 0;
}

static void copy_words(volatile unsigned long *to, const unsigned long *from, unsigned long bytes)
{
    unsigned long index;

    for (index = 0; index < bytes / sizeof(*from); index++) {
        to[index] = from[index];
    }
}

static int __cdecl handler(const EXCEPTION_RECORD *told, void *frame, CONTEXT *at, void *dispatcher)
{
    (void) frame;
    (void) dispatcher;
    if ((told->ExceptionFlags & EXCEPTION_UNWINDING) != 0) {
        return CONTINUE_SEARCH;
    }
    if (times++ == 0) {
        __asm__ __volatile__("fnstsw %0" : "=m"(live_status));
        copy_words((unsigned long *) &record, (const unsigned long *) told, sizeof(record));
        copy_words((unsigned long *) &context, (const unsigned long *) at, sizeof(context));
    }
    if (times < TRIES && way != LeavesTheCase) {
        at->ControlWord |= way == MasksIt ? ERRORS : 0;
        at->StatusWord &= way == ClearsIt ? ~STATUS_CLEARED : ~0UL;
        return CONTINUE_EXECUTION;
    }
    at->ControlWord |= ERRORS;
    at->StatusWord &= ~STATUS_CLEARED;
    at->Eip = (unsigned long) went_on;
    at->Esp = back_esp;
    at->Ebp = back_ebp;

    return CONTINUE_EXECUTION;
}

/* The case's code run with the handler in place and that control word. */
static __attribute__((noinline)) void attempt(void (*what)(void), unsigned short word)
{
    static unsigned short control;
    static void (*target)(void);

    control = word;
    target = what;
    times = 0;
    result_ = 0;
    __asm__ __volatile__("pushal\n\t"
                         "pushl %[handler]\n\t"
                         "pushl %%fs:0\n\t"
                         "movl %%esp, %%fs:0\n\t"
                         "movl %%esp, %[esp]\n\t"
                         "movl %%ebp, %[ebp]\n\t"
                         "fninit\n\t"
                         "fldcw %[control]\n\t"
                         "call *%[target]\n\t"
                         "nop\n"
                         ".globl went_on\n"
                         "went_on:\n\t"
                         "movl %[esp], %%esp\n\t"
                         "popl %%fs:0\n\t"
                         "addl $4, %%esp\n\t"
                         "popal"
                         : [esp] "=m"(back_esp), [ebp] "=m"(back_ebp)
                         : [handler] "i"(handler), [target] "m"(target), [control] "m"(control)
                         : "memory", "cc");
}

/* The error is made, the instruction after it waits, and the result is stored. */
#define CASE(name, body)                                                                           \
    __attribute__((naked)) static void name(void)                                                  \
    {                                                                                              \
        __asm__(body "\n\tret");                                                                   \
    }
#define WAITS "\n\tnop\n\tfwait\n\tnop\n\t"
#define STORES WAITS "fstpl _result_"
CASE(divides_by_zero, "fldl _five_\n\tfdivl _zero_" STORES)
CASE(zero_by_zero, "fldz\n\tfdivl _zero_" STORES)
CASE(root_of_minus_one, "fldl _minus_\n\tfsqrt" STORES)
CASE(loads_a_denormal, "fldl _denormal_" STORES)
CASE(overflows, "fldl _big_\n\tfmull _big_\n\tfstpl _result_" WAITS "fldl _three_")
CASE(underflows, "fldl _small_\n\tfmull _small_\n\tfstpl _result_" WAITS "fldl _three_")
CASE(is_inexact, "fld1\n\tfdivl _three_" STORES)
CASE(divides_after_a_root,
     "fldl _minus_\n\tfsqrt\n\tfstp %st(0)\n\tfldl _five_\n\tfdivl _zero_" STORES)
CASE(divides_after_a_denormal,
     "fldl _denormal_\n\tfstp %st(0)\n\tfldl _five_\n\tfdivl _zero_" STORES)
CASE(overflows_after_a_denormal, "fldl _denormal_\n\tfstp %st(0)\n\tfldl _big_\n\tfmull _big_\n\t"
                                 "fstpl _result_" WAITS "fldl _three_")
CASE(overflows_after_a_division, "fldl _five_\n\tfdivl _zero_\n\tfstp %st(0)\n\tfldl _big_\n\t"
                                 "fmull _big_\n\tfstpl _result_" WAITS "fldl _three_")
CASE(underflows_after_an_overflow,
     "fldl _big_\n\tfmull _big_\n\tfstpl _result_\n\tfldl _small_\n\tfmull _small_\n\t"
     "fstpl _result_" WAITS "fldl _three_")

static void one(const char *name, void (*what)(void), Way how, unsigned short word)
{
    unsigned long code = (unsigned long) what;
    unsigned short status;
    unsigned short control;

    way = how;
    attempt(what, word);
    __asm__ __volatile__("fnstsw %0\n\t"
                         "fnstcw %1"
                         : "=m"(status), "=m"(control));
    add(name);
    if (times == 0) {
        add(": not told");
    } else {
        add_hex(": ", record.ExceptionCode, 8);
        add_hex(" flags ", record.ExceptionFlags, 1);
        add_hex(" parameters ", record.NumberParameters, 1);
        add_hex(" ", record.ExceptionInformation[0], 1);
        add_hex(" at ", record.ExceptionAddress - code, 2);
        add_hex(" ", context.ErrorOffset - code, 2);
        add_hex(", cw ", context.ControlWord, 4);
        add_hex(" sw ", context.StatusWord, 4);
        add_hex(" tw ", context.TagWord, 4);
        add_hex(" cr0 ", context.Cr0NpxState, 2);
        add_hex(" live ", live_status, 4);
    }
    end_line();
    add_hex("   told ", (unsigned long) times, 1);
    add_hex(", result ", ((volatile unsigned long *) &result_)[1], 8);
    if (how != ChangesNothing) {
        add_hex(" sw ", status & ~ERROR_WAITS, 4);
    }
    add_hex(" cw ", control, 4);
    end_line();
}

typedef struct
{
    const char *name;
    void (*what)(void);
    Way how;
    unsigned short word;
} Attempt;

static const Attempt attempts[] = {
    {"x/0", divides_by_zero, LeavesTheCase, UNMASKED},
    {"0/0", zero_by_zero, LeavesTheCase, UNMASKED},
    {"root", root_of_minus_one, LeavesTheCase, UNMASKED},
    {"denormal", loads_a_denormal, LeavesTheCase, UNMASKED},
    {"overflow", overflows, LeavesTheCase, UNMASKED},
    {"underflow", underflows, LeavesTheCase, UNMASKED},
    {"inexact", is_inexact, LeavesTheCase, UNMASKED},
    {"x/0 masked by it", divides_by_zero, MasksIt, UNMASKED},
    {"x/0 cleared by it", divides_by_zero, ClearsIt, UNMASKED},
    {"x/0 left as it is", divides_by_zero, ChangesNothing, UNMASKED},
    {"x/0 masked", divides_by_zero, LeavesTheCase, MASKED},
    {"x/0 after a root, that masked", divides_after_a_root, LeavesTheCase, INVALID_MASKED},
    {"x/0 after a denormal, that masked", divides_after_a_denormal, LeavesTheCase, DENORMAL_MASKED},
    {"overflow after a denormal, that masked", overflows_after_a_denormal, LeavesTheCase,
     DENORMAL_MASKED},
    {"overflow after x/0, that masked", overflows_after_a_division, LeavesTheCase, DIVISION_MASKED},
    {"underflow after overflow, that masked", underflows_after_an_overflow, LeavesTheCase,
     OVERFLOW_MASKED},
};

/* A thread that ends with an error that nothing has waited for. */
static unsigned long __stdcall ends_with_one(void *unused)
{
    unsigned short word = UNMASKED;

    (void) unused;
    __asm__ __volatile__("fninit\n\t"
                         "fldcw %0\n\t"
                         "fld1\n\t"
                         "fldz\n\t"
                         "fdivrp %%st, %%st(1)"
                         :
                         : "m"(word));

    return 0;
}

/* The next thread has its own coprocessor: 1 and 1 added across the other's end. */
static void after_a_thread(void)
{
    double sum = 0;
    unsigned long id;
    void *thread;

    __asm__ __volatile__("fninit\n\t"
                         "fld1");
    thread = CreateThread(0, 0, ends_with_one, 0, 0, &id);
    WaitForSingleObject(thread, 0xFFFFFFFFUL);
    CloseHandle(thread);
    __asm__ __volatile__("fld1\n\t"
                         "faddp\n\t"
                         "fstpl %0"
                         : "=m"(sum));
    add("after a thread that ended with one: ");
    add_hex("", ((volatile unsigned long *) &sum)[1], 8);
    end_line();
}

/* All of them, or the one that "=" and a letter from a on name on the command line. */
void mainCRTStartup(void)
{
    const char *at = GetCommandLineA();
    unsigned int index;

    while (*at != '\0' && *at != '=') {
        at++;
    }
    for (index = 0; index < sizeof(attempts) / sizeof(attempts[0]); index++) {
        const Attempt *attempted = &attempts[index];

        if (*at == '\0' || at[1] == (char) ('a' + index)) {
            one(attempted->name, attempted->what, attempted->how, attempted->word);
        }
    }
    if (*at == '\0' || at[1] == (char) ('a' + index)) {
        after_a_thread();
    }
    ExitProcess(0);
}
