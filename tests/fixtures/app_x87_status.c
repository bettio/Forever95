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
 * What the x87's status word says went wrong stays there until the program
 * clears it, whatever comes in between: a call of the kernel's, pages of the
 * stack that are given as they are reached, an exception, whose handler finds it in the
 * CONTEXT, and another thread that has one of its own. A bit of the exit code
 * each.
 */

#define STATUS_DIVISION 0x001U
#define STATUS_AFTER_CALL 0x002U
#define STATUS_AFTER_PAGE 0x004U
#define STATUS_IN_CONTEXT 0x008U
#define STATUS_AFTER_EXCEPTION 0x010U
#define STATUS_OTHER_THREAD 0x020U
#define STATUS_CLEARED 0x040U
#define STATUS_TOO_LARGE 0x080U
#define STATUS_EMPTY 0x100U

/* The status word's bits. */
#define X87_INVALID 0x01U
#define X87_ZERO_DIVISION 0x04U
#define X87_OVERFLOW 0x08U
#define X87_INEXACT 0x20U
#define X87_STACK 0x40U
#define X87_WRONG 0x7FU

#define FRAME_SIZE 0x1000
#define FRAMES 20
#define INFINITE 0xFFFFFFFFUL
#define CONTINUE_EXECUTION 0
/* CONTEXT's status word and EIP, by their dwords. */
#define CONTEXT_STATUS 8
#define CONTEXT_EIP 46
/* mov al, [edx]. */
#define LOAD_SIZE 2UL

typedef unsigned long(__stdcall *ThreadProc)(void *parameter);

__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   ThreadProc lpStartAddress, void *lpParameter,
                                                   unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *hThread, unsigned long *lpExitCode);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);

static volatile double one = 1.0;
static volatile double zero = 0.0;
static volatile double large = 1e300;
static volatile float narrow;
static volatile unsigned int in_context;
static unsigned int bits;

static unsigned int wrong(void)
{
    unsigned short status;

    __asm__ __volatile__("fnstsw %0" : "=m"(status));

    return status & X87_WRONG;
}

/* Down through pages that nobody has touched, a frame each. */
static __attribute__((noinline)) unsigned long reach_down(int frames)
{
    volatile unsigned char room[FRAME_SIZE];

    room[0] = (unsigned char) frames;

    return frames == 0 ? 0 : reach_down(frames - 1) + room[0];
}

static void divide(void)
{
    __asm__ __volatile__("fldl %0\n\tfdivl %1\n\tfstp %%st(0)" : : "m"(one), "m"(zero));
}

static int __cdecl on_nothing(const void *record, void *frame, unsigned long *context,
                              void *dispatcher)
{
    (void) record;
    (void) frame;
    (void) dispatcher;
    in_context = context[CONTEXT_STATUS] & X87_WRONG;
    context[CONTEXT_EIP] += LOAD_SIZE;

    return CONTINUE_EXECUTION;
}

static void load_from_nowhere(void)
{
    __asm__ __volatile__("pushl %1\n\t"
                         "pushl %%fs:0\n\t"
                         "movl %%esp, %%fs:0\n\t"
                         ".byte 0x8A, 0x02\n\t"
                         "popl %%fs:0\n\t"
                         "addl $4, %%esp"
                         :
                         : "d"(16), "c"(on_nothing)
                         : "eax", "memory", "cc");
}

/* Nothing is wrong with what it computes, and its own word says so. */
static unsigned long __stdcall other_thread(void *parameter)
{
    unsigned int before = wrong();

    (void) parameter;
    __asm__ __volatile__("fld1\n\tfld1\n\tfaddp\n\tfstp %st(0)");

    return before | wrong();
}

void mainCRTStartup(void)
{
    unsigned long reached;
    void *thread;

    divide();
    if (wrong() == X87_ZERO_DIVISION) {
        bits |= STATUS_DIVISION;
    }
    /* What was computed just before is said behind the call. */
    __asm__ __volatile__("fnclex");
    divide();
    Sleep(0);
    if (wrong() == X87_ZERO_DIVISION) {
        bits |= STATUS_AFTER_CALL;
    }
    __asm__ __volatile__("fnclex");
    divide();
    reached = reach_down(FRAMES);
    if (reached != 0 && wrong() == X87_ZERO_DIVISION) {
        bits |= STATUS_AFTER_PAGE;
    }
    __asm__ __volatile__("fnclex");
    divide();
    load_from_nowhere();
    if (in_context == X87_ZERO_DIVISION) {
        bits |= STATUS_IN_CONTEXT;
    }
    if (wrong() == X87_ZERO_DIVISION) {
        bits |= STATUS_AFTER_EXCEPTION;
    }
    thread = CreateThread(0, 0, other_thread, 0, 0, 0);
    if (thread != 0) {
        unsigned long other = 1;

        WaitForSingleObject(thread, INFINITE);
        (void) GetExitCodeThread(thread, &other);
        CloseHandle(thread);
        if (other == 0 && wrong() == X87_ZERO_DIVISION) {
            bits |= STATUS_OTHER_THREAD;
        }
    }
    __asm__ __volatile__("fnclex");
    if (wrong() == 0) {
        bits |= STATUS_CLEARED;
    }
    __asm__ __volatile__("fldl %1\n\tfstps %0" : "=m"(narrow) : "m"(large));
    if (wrong() == (X87_OVERFLOW | X87_INEXACT)) {
        bits |= STATUS_TOO_LARGE;
    }
    __asm__ __volatile__("fnclex\n\tfstps %0" : "=m"(narrow));
    if (wrong() == (X87_INVALID | X87_STACK) && narrow != narrow) {
        bits |= STATUS_EMPTY;
    }
    ExitProcess(bits);
}
