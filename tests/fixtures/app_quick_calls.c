/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The calls that KERNEL32 does in the program's own ring: what they leave in the
 * registers, and what becomes of a structure that is no section, or of a pointer
 * to nothing, when the program has a frame of its own. But for three of our
 * own, each line is one that Windows 95 gave to such a question (Q133, Q135,
 * Q42SYS). Of the registers that it changes itself nothing is said: nothing can
 * go by what those hold afterwards.
 */

#include "app_support.h"

#define SECTION_WAIT 0xF150UL
#define NO_SECTION 0x80018005UL
/* What marks a structure that was set up, in DebugInfo. */
#define SET_UP 4UL

#define MARK_ECX 0xC1C1C1C1UL
#define MARK_EDX 0xD2D2D2D2UL
#define MARK_EBX 0xB3B3B3B3UL
#define MARK_ESI 0x54545454UL
#define MARK_EDI 0xD1D1D1D1UL

/* Free in a process of a few threads, whose blocks lie just below. */
#define NOWHERE ((CRITICAL_SECTION *) 0x7FFF0000UL)

#define TLS_SLOTS 64UL
#define OLD_ERROR 0x55UL

#define CONTINUE_EXECUTION 0
#define CONTINUE_SEARCH 1
#define UNWINDING 6UL

typedef struct
{
    void *DebugInfo;
    long LockCount;
    long RecursionCount;
    unsigned long OwningThread;
    void *LockSemaphore;
    unsigned long SpinCount;
} CRITICAL_SECTION;

typedef struct
{
    unsigned long ExceptionCode;
    unsigned long ExceptionFlags;
    void *ExceptionRecord;
    void *ExceptionAddress;
    unsigned long NumberParameters;
    unsigned long ExceptionInformation[15];
} EXCEPTION_RECORD;

/* Only the fields written: Windows 95's CONTEXT up to ESP. */
typedef struct
{
    unsigned char before[0xB4];
    unsigned long Ebp;
    unsigned long Eip;
    unsigned long SegCs;
    unsigned long EFlags;
    unsigned long Esp;
} CONTEXT;

__declspec(dllimport) void __stdcall DeleteCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) void __stdcall EnterCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall InitializeCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) long __stdcall InterlockedDecrement(long *lpAddend);
__declspec(dllimport) long __stdcall InterlockedExchange(long *Target, long Value);
__declspec(dllimport) long __stdcall InterlockedIncrement(long *lpAddend);
__declspec(dllimport) void __stdcall LeaveCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned long __stdcall TlsAlloc(void);
__declspec(dllimport) void *__stdcall TlsGetValue(unsigned long dwTlsIndex);
__declspec(dllimport) int __stdcall TlsSetValue(unsigned long dwTlsIndex, void *lpTlsValue);

/* What a call is given, and what Windows 95 leaves alone beside EBX, ESI, EDI and ESP. */
typedef struct
{
    void *function;
    unsigned long count;
    unsigned long arguments[2];
    unsigned long keeps;
} Call;

#define KEEPS_ECX 1UL
#define KEEPS_EDX 2UL
/* What it answers is the same there and here. */
#define ANSWERS 4UL

/* Read and written by the assembly below. */
static Call called;
static unsigned long resume_esp;
static unsigned long resume_ebp;
static struct
{
    unsigned long eax;
    unsigned long ecx;
    unsigned long edx;
    unsigned long ebx;
    unsigned long esi;
    unsigned long edi;
    unsigned long esp;
} after;

static struct
{
    unsigned long times;
    unsigned long code;
    unsigned long flags;
    unsigned long parameters;
    unsigned long information[2];
} raised;

static void *output;

extern char call_gone_on[] __asm__("call_gone_on");

/* Notes the exception and goes on behind the call. */
static unsigned long __cdecl noting_handler(const EXCEPTION_RECORD *record, void *frame,
                                            CONTEXT *context, void *dispatcher)
{
    (void) frame;
    (void) dispatcher;

    if (record->ExceptionFlags & UNWINDING) {
        return CONTINUE_SEARCH;
    }
    raised.times++;
    raised.code = record->ExceptionCode;
    raised.flags = record->ExceptionFlags;
    raised.parameters = record->NumberParameters;
    raised.information[0] = record->ExceptionInformation[0];
    raised.information[1] = record->ExceptionInformation[1];
    context->Eip = (unsigned long) call_gone_on;
    context->Esp = resume_esp;
    context->Ebp = resume_ebp;

    return CONTINUE_EXECUTION;
}

/* One call with a mark in every register, under a frame of the program's own. */
static __attribute__((noinline)) void call_marked(void)
{
    raised.times = 0;

    __asm__ __volatile__("pushal\n\t"
                         "pushl %[handler]\n\t"
                         "pushl %%fs:0\n\t"
                         "movl %%esp, %%fs:0\n\t"
                         "movl %%esp, %[resume_esp]\n\t"
                         "movl %%ebp, %[resume_ebp]\n\t"
                         "cmpl $2, %[count]\n\t"
                         "jb 1f\n\t"
                         "pushl %[second]\n\t"
                         "1: cmpl $1, %[count]\n\t"
                         "jb 2f\n\t"
                         "pushl %[first]\n\t"
                         "2:\n\t"
                         "movl %[mark_ecx], %%ecx\n\t"
                         "movl %[mark_edx], %%edx\n\t"
                         "movl %[mark_ebx], %%ebx\n\t"
                         "movl %[mark_esi], %%esi\n\t"
                         "movl %[mark_edi], %%edi\n\t"
                         "call *%[called]\n"
                         "call_gone_on:\n\t"
                         "movl %%eax, %[eax]\n\t"
                         "movl %%ecx, %[ecx]\n\t"
                         "movl %%edx, %[edx]\n\t"
                         "movl %%ebx, %[ebx]\n\t"
                         "movl %%esi, %[esi]\n\t"
                         "movl %%edi, %[edi]\n\t"
                         "movl %%esp, %[esp]\n\t"
                         "movl %[resume_esp], %%esp\n\t"
                         "popl %%fs:0\n\t"
                         "addl $4, %%esp\n\t"
                         "popal"
                         : [eax] "=m"(after.eax), [ecx] "=m"(after.ecx), [edx] "=m"(after.edx),
                           [ebx] "=m"(after.ebx), [esi] "=m"(after.esi), [edi] "=m"(after.edi),
                           [esp] "=m"(after.esp),
                           [resume_esp] "=m"(resume_esp), [resume_ebp] "=m"(resume_ebp)
                         : [handler] "i"(noting_handler), [called] "m"(called.function),
                           [count] "m"(called.count), [first] "m"(called.arguments[0]),
                           [second] "m"(called.arguments[1]), [mark_ecx] "i"(MARK_ECX),
                           [mark_edx] "i"(MARK_EDX), [mark_ebx] "i"(MARK_EBX),
                           [mark_esi] "i"(MARK_ESI), [mark_edi] "i"(MARK_EDI)
                         : "memory", "cc");
}

static void put(const char *text)
{
    (void) app_write_text(output, text);
}

static void put_field(const char *name, unsigned long value)
{
    char text[9];

    app_hex8(value, text);
    put(name);
    put(text);
}

/* The exception that came of it, or whether the registers are as Windows 95 leaves them. */
static void ask(const char *name)
{
    call_marked();
    put(name);
    if (raised.times != 0) {
        put_field("|raised=", raised.code);
        put_field("|flags=", raised.flags);
        put_field("|np=", raised.parameters);
        if (raised.parameters != 0) {
            put_field("|at=", raised.information[1]);
            put_field("|write=", raised.information[0]);
        }
        put("\n");
        return;
    }
    if (called.keeps & ANSWERS) {
        put_field("|eax=", after.eax);
    }
    if (called.keeps & KEEPS_ECX) {
        put(after.ecx == MARK_ECX ? "|ecx=kept" : "|ecx=changed");
    }
    if (called.keeps & KEEPS_EDX) {
        put(after.edx == MARK_EDX ? "|edx=kept" : "|edx=changed");
    }
    put(after.ebx == MARK_EBX && after.esi == MARK_ESI && after.edi == MARK_EDI &&
                after.esp == resume_esp
            ? "|rest=kept\n"
            : "|rest=changed\n");
}

static void ask_enter(const char *name, CRITICAL_SECTION *section)
{
    called = (Call) {EnterCriticalSection, 1, {(unsigned long) section, 0}, KEEPS_EDX};
    ask(name);
}

static void ask_leave(const char *name, CRITICAL_SECTION *section)
{
    called = (Call) {LeaveCriticalSection, 1, {(unsigned long) section, 0}, KEEPS_ECX | KEEPS_EDX};
    ask(name);
}

/* Enter's own way into the kernel, asked by hand for a section that there is not. */
static unsigned long wait_for_none(void)
{
    unsigned long id = SECTION_WAIT;

    __asm__ __volatile__("int $0x30" : "+a"(id) : "d"(NO_SECTION) : "memory", "cc");

    return id;
}

static void ask_locks(void)
{
    static CRITICAL_SECTION section;
    static CRITICAL_SECTION never;
    static CRITICAL_SECTION copy;
    static CRITICAL_SECTION nameless;

    InitializeCriticalSection(&section);
    ask_enter("enter_free", &section);
    ask_enter("enter_again", &section);
    ask_leave("leave_inner", &section);
    ask_leave("leave_last", &section);
    ask_leave("leave_not_owned", &section);
    ask_enter("enter_never", &never);
    ask_leave("leave_never", &never);
    ask_enter("enter_null", 0);
    ask_leave("leave_null", 0);
    ask_enter("enter_wild", NOWHERE);
    ask_leave("leave_wild", NOWHERE);
    copy = section;
    DeleteCriticalSection(&section);
    ask_enter("enter_deleted", &section);
    ask_leave("leave_deleted", &section);
    /*
     * Two that have the mark of a section and are none. These answers are ours:
     * for the nameless one Windows 95 raises a read of no address (Q133).
     */
    ask_enter("enter_old_copy", &copy);
    nameless.DebugInfo = (void *) SET_UP;
    ask_enter("enter_nameless", &nameless);
    put_field("wait_for_none=", wait_for_none());
    put("\n");
}

static void ask_words(void)
{
    called = (Call) {SetLastError, 1, {0x1234UL, 0}, ANSWERS | KEEPS_EDX};
    ask("set_last_error");
    called = (Call) {GetLastError, 0, {0, 0}, ANSWERS | KEEPS_ECX | KEEPS_EDX};
    ask("get_last_error");
    /* Windows 95's IDs are not ours. */
    called = (Call) {GetCurrentThreadId, 0, {0, 0}, KEEPS_ECX | KEEPS_EDX};
    ask("thread_id");
}

/* A call of its own, and what it did to a last error that was there before. */
static void ask_slot(const char *name, void *function, unsigned long count, unsigned long slot,
                     unsigned long value)
{
    called = (Call) {function, count, {slot, value}, ANSWERS};
    SetLastError(OLD_ERROR);
    ask(name);
    put_field("  error=", GetLastError());
    put("\n");
}

static void ask_slots(void)
{
    unsigned long slot = TlsAlloc();

    ask_slot("tls_set", TlsSetValue, 2, slot, 0x7777UL);
    ask_slot("tls_get", TlsGetValue, 1, slot, 0);
    ask_slot("tls_get_free", TlsGetValue, 1, slot + 5, 0);
    ask_slot("tls_set_free", TlsSetValue, 2, TLS_SLOTS - 1, 0x1234UL);
    ask_slot("tls_get_last", TlsGetValue, 1, TLS_SLOTS - 1, 0);
    ask_slot("tls_get_none", TlsGetValue, 1, TLS_SLOTS, 0);
    ask_slot("tls_set_none", TlsSetValue, 2, TLS_SLOTS, 1);
}

static void ask_number(const char *name, void *function, unsigned long count, long before)
{
    static long number;

    number = before;
    called = (Call) {function, count, {(unsigned long) &number, 5}, ANSWERS | KEEPS_EDX};
    ask(name);
    put_field("  now=", (unsigned long) number);
    put("\n");
}

static void ask_nowhere(const char *name, void *function, unsigned long count, void *place)
{
    called = (Call) {function, count, {(unsigned long) place, 1}, 0};
    ask(name);
}

static void ask_numbers(void)
{
    ask_number("increment", InterlockedIncrement, 1, 6);
    ask_number("increment_to_0", InterlockedIncrement, 1, -1);
    ask_number("increment_below_0", InterlockedIncrement, 1, -6);
    ask_number("decrement", InterlockedDecrement, 1, 6);
    ask_number("decrement_to_0", InterlockedDecrement, 1, 1);
    ask_number("decrement_below_0", InterlockedDecrement, 1, 0);
    ask_number("exchange", InterlockedExchange, 2, 9);
    ask_nowhere("increment_null", InterlockedIncrement, 1, 0);
    ask_nowhere("decrement_wild", InterlockedDecrement, 1, NOWHERE);
    ask_nowhere("exchange_wild", InterlockedExchange, 2, NOWHERE);
}

void mainCRTStartup(void)
{
    output = GetStdHandle(STD_OUTPUT_HANDLE);
    ask_locks();
    ask_words();
    ask_slots();
    ask_numbers();

    ExitProcess(0);
}
