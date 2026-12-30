/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling
 * of the API it calls.
 */

/*
 * A fault in a call that the kernel made into the program, and what its handler
 * sees and changes of the x87: the control word and two numbers have to be in
 * the exception's CONTEXT as the program left them, and the one that the handler
 * puts in the place of the first is there once it has the program go on. After a
 * second fault, whose handler says that its CONTEXT is without the x87, all of
 * it is as it was. And a sine is the same after them as before. A bit of the
 * exit code each.
 */

#define FAULT_AS_RAISED 0x01U
#define FAULT_X87_SEEN 0x02U
#define FAULT_X87_TAKEN 0x04U
#define FAULT_CALL_ENDED 0x08U
#define FAULT_X87_LEFT 0x10U
#define FAULT_SINE_KEPT 0x20U

#define EXCEPTION_ACCESS_VIOLATION 0xC0000005UL
#define CONTINUE_EXECUTION 0
#define LOCALE_ENGLISH 0x0409UL
#define DATE_SHORTDATE 1UL
/* mov [0], eax. */
#define STORE_SIZE 5UL
/* To 24 bits, and down: no program starts so. */
#define CONTROL_WORD 0x047FU
#define NUMBER_SIZE 10
/* A fault leaves the resume flag in what it saves. */
#define FLAG_RESUME 0x00010000UL
#define CONTEXT_FLOATING_POINT 0x00000008UL

typedef int(__stdcall *FormatProc)(char *format);

__declspec(dllimport) int __stdcall EnumDateFormatsA(FormatProc lpDateFmtEnumProc,
                                                     unsigned long Locale, unsigned long dwFlags);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

typedef struct
{
    unsigned long code;
    unsigned long flags;
    void *record;
    unsigned long address;
    unsigned long parameters;
    unsigned long information[15];
} Record;

/* Win32's CONTEXT, as far as it is looked at here. */
typedef struct
{
    unsigned long flags;
    unsigned long debug[6];
    unsigned long control;
    unsigned long status;
    unsigned long tags;
    unsigned long last[4];
    unsigned char numbers[80];
    unsigned long npx_state;
    unsigned long segments[4];
    unsigned long general[7];
    unsigned long eip;
    unsigned long code_segment;
    unsigned long eflags;
} Context;

/* 2.5, 1.5 and 10 in 80 bits. */
static const unsigned char first[NUMBER_SIZE] = {0, 0, 0, 0, 0, 0, 0, 0xA0, 0x00, 0x40};
static const unsigned char second[NUMBER_SIZE] = {0, 0, 0, 0, 0, 0, 0, 0xC0, 0xFF, 0x3F};
static const unsigned char other[NUMBER_SIZE] = {0, 0, 0, 0, 0, 0, 0, 0xA0, 0x02, 0x40};

static unsigned int bits;
static int faults;

static int is_same(const unsigned char *left, const unsigned char *right)
{
    int at = 0;

    while (at < NUMBER_SIZE && left[at] == right[at]) {
        at++;
    }

    return at == NUMBER_SIZE;
}

static int __cdecl on_fault(const Record *record, void *frame, Context *context, void *dispatcher)
{
    (void) frame;
    (void) dispatcher;
    if (record->code == EXCEPTION_ACCESS_VIOLATION && record->parameters == 2 &&
        record->information[0] == 1 && record->information[1] == 0 &&
        record->address == context->eip && (context->eflags & FLAG_RESUME) != 0) {
        bits |= FAULT_AS_RAISED;
    }
    context->eip += STORE_SIZE;
    if (faults++ != 0) {
        context->flags &= ~CONTEXT_FLOATING_POINT;
        context->control = 0;
        return CONTINUE_EXECUTION;
    }
    if ((context->control & 0xFFFFUL) == CONTROL_WORD && is_same(&context->numbers[0], first) &&
        is_same(&context->numbers[NUMBER_SIZE], second)) {
        bits |= FAULT_X87_SEEN;
    }
    for (int at = 0; at < NUMBER_SIZE; at++) {
        context->numbers[at] = other[at];
    }

    return CONTINUE_EXECUTION;
}

static void sine_of(const unsigned char *number, unsigned char *sine_out)
{
    __asm__ __volatile__("fninit\n\t"
                         "fldt %1\n\t"
                         "fsin\n\t"
                         "fstpt %0\n\t"
                         "fninit"
                         : "=m"(*(unsigned char(*)[NUMBER_SIZE]) sine_out)
                         : "m"(*(const unsigned char(*)[NUMBER_SIZE]) number));
}

/* What the faults leave is stored with a handler's frame on the stack, so none of it lies there. */
static int __stdcall fault(char *format)
{
    static const unsigned short control = CONTROL_WORD;
    static unsigned char top[NUMBER_SIZE];
    static unsigned char next[NUMBER_SIZE];
    static unsigned short after;
    static unsigned short last;

    (void) format;
    __asm__ __volatile__("fninit\n\t"
                         "fldcw %4\n\t"
                         "fldt %5\n\t"
                         "fldt %6\n\t"
                         "pushl %7\n\t"
                         "pushl %%fs:0\n\t"
                         "movl %%esp, %%fs:0\n\t"
                         ".byte 0xA3, 0, 0, 0, 0\n\t"
                         "fnstcw %2\n\t"
                         "fstpt %0\n\t"
                         ".byte 0xA3, 0, 0, 0, 0\n\t"
                         "popl %%fs:0\n\t"
                         "addl $4, %%esp\n\t"
                         "fnstcw %3\n\t"
                         "fstpt %1\n\t"
                         "fninit"
                         : "=m"(top), "=m"(next), "=m"(after), "=m"(last)
                         : "m"(control), "m"(second), "m"(first), "r"(on_fault)
                         : "memory", "cc");
    if (is_same(top, other) && after == CONTROL_WORD) {
        bits |= FAULT_X87_TAKEN;
    }
    if (is_same(next, second) && last == CONTROL_WORD) {
        bits |= FAULT_X87_LEFT;
    }

    return 0;
}

void mainCRTStartup(void)
{
    unsigned char before[NUMBER_SIZE];
    unsigned char after[NUMBER_SIZE];

    sine_of(second, before);
    if (EnumDateFormatsA(fault, LOCALE_ENGLISH, DATE_SHORTDATE) != 0) {
        bits |= FAULT_CALL_ENDED;
    }
    sine_of(second, after);
    if (is_same(before, after) && !is_same(before, second)) {
        bits |= FAULT_SINE_KEPT;
    }
    ExitProcess(bits);
}
