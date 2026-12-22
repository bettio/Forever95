/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ADR-267: a process's own descriptor table, as a VM host uses it. 16-bit
 * code is entered through it and comes back; what the table refuses changes
 * nothing, and it takes a program's segment over any addresses, present or not
 * (ADR-333); a frame's selectors outlive a call while their entries stand and
 * are nulled once cleared; a thread preempted in 16-bit code goes on there;
 * the table grows; and a child has none of it. Each check is a bit of the exit
 * code (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX;
    unsigned long dwY;
    unsigned long dwXSize;
    unsigned long dwYSize;
    unsigned long dwXCountChars;
    unsigned long dwYCountChars;
    unsigned long dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput;
    void *hStdOutput;
    void *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   STARTUPINFOA *lpStartupInfo,
                                                   PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *hThread, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);

#define INFINITE 0xFFFFFFFFUL
#define MEM_COMMIT 0x1000UL
#define MEM_RESERVE 0x2000UL
#define PAGE_NOACCESS 0x01UL
#define PAGE_READWRITE 0x04UL
#define PAGE_SIZE 4096UL

#define SYSCALL_LDT_SET 0xF026UL
#define SYSCALL_LDT_CLEAR 0xF027UL

#define ERROR_INVALID_PARAMETER 87UL
#define ERROR_NOACCESS 998UL

/* An entry's selector as a program loads it: the table bit and RPL 3. */
#define SELECTOR(index) (((index) << 3) | 7UL)
#define CODE_SELECTOR SELECTOR(1UL)
#define DATA_SELECTOR SELECTOR(2UL)
#define BIG_SELECTOR SELECTOR(3UL)
#define REFUSED_INDEX 4UL
#define BATCH_INDEX 5UL
#define MIDDLE_INDEX 700UL
#define HIGH_INDEX 8000UL
#define LAST_INDEX 8191UL

/* Access bytes, then the flags nibble. */
#define CODE16 0xFAUL
#define DATA16 0xF2UL
#define FLAGS_16BIT 0x0UL
#define FLAGS_GRANULAR_32BIT 0xCUL

/* What LAR reports, without the bits the 386 leaves undefined or the processor sets. */
#define RIGHTS_MASK 0x00F0FE00UL

#define MARK 0x5A5AU
#define CHILD_EXIT 0x55UL
#define SPIN_EXIT 0x16UL

typedef struct
{
    unsigned long low;
    unsigned long high;
} Descriptor;

typedef struct
{
    unsigned long selector;
    unsigned long count;
    Descriptor descriptors[3];
} SetRequest;

/*
 * The 16-bit code, in the data section: its bytes mean nothing to check-i386's
 * 32-bit reading. code16 is entered with a data selector in DX, stores a mark
 * through it and answers CS; spin16 waits, through the same selector, for the
 * word after the mark to be set.
 */
__asm__(".data\n"
        ".p2align 4\n"
        ".globl _code16\n"
        "_code16:\n"
        ".code16\n"
        "    pushw %ds\n"
        "    movw %dx, %ds\n"
        "    xorw %bx, %bx\n"
        "    movw $0x5A5A, (%bx)\n"
        "    popw %ds\n"
        "    movw %cs, %ax\n"
        "    lretl\n"
        ".globl _spin16\n"
        "_spin16:\n"
        "    pushw %ds\n"
        "    movw %dx, %ds\n"
        "    movw $2, %bx\n"
        "1:  cmpw $0, (%bx)\n"
        "    je 1b\n"
        "    popw %ds\n"
        "    movw %cs, %ax\n"
        "    lretl\n"
        ".code32\n"
        ".globl _code16_end\n"
        "_code16_end:\n"
        ".text\n");

extern const unsigned char code16[];
extern const unsigned char spin16[];
extern const unsigned char code16_end[];

/* What the data selector spans: the mark, then the flag spin16 waits for. */
static volatile unsigned short marks[8];

/* The 16-bit code answers in AX alone; the rest of EAX is whatever it was. */
static unsigned long far_call(unsigned long data_selector)
{
    unsigned long answer;
    unsigned long selector = data_selector;

    __asm__ __volatile__("lcall %2, $0"
                         : "=a"(answer), "+d"(selector)
                         : "i"(CODE_SELECTOR)
                         : "ebx", "memory", "cc");

    return answer & 0xFFFFUL;
}

static unsigned long far_call_spin(unsigned long data_selector)
{
    unsigned long answer;
    unsigned long selector = data_selector;

    __asm__ __volatile__("lcall %2, $(_spin16 - _code16)"
                         : "=a"(answer), "+d"(selector)
                         : "i"(CODE_SELECTOR)
                         : "ebx", "memory", "cc");

    return answer & 0xFFFFUL;
}

/*
 * ES and GS loaded with @p selector across two clears, of @p other's entry and
 * then of the selector's own: what each return left in them, in that order.
 */
extern void segments_across(unsigned long selector, unsigned long other, unsigned short out[4]);
__asm__(".text\n"
        ".globl _segments_across\n"
        "_segments_across:\n"
        "    pushl %ebp\n"
        "    movl %esp, %ebp\n"
        "    pushl %ebx\n"
        "    pushl %esi\n"
        "    pushl %edi\n"
        "    pushl %es\n"
        "    pushl %gs\n"
        "    movl 16(%ebp), %edi\n"
        "    movl 8(%ebp), %eax\n"
        "    movw %ax, %es\n"
        "    movw %ax, %gs\n"
        "    movl 12(%ebp), %ecx\n"
        "    movl $1, %edx\n"
        "    movl $0xF027, %eax\n"
        "    int $0x30\n"
        "    movw %es, 0(%edi)\n"
        "    movw %gs, 2(%edi)\n"
        "    movl 8(%ebp), %ecx\n"
        "    movl $1, %edx\n"
        "    movl $0xF027, %eax\n"
        "    int $0x30\n"
        "    movw %es, 4(%edi)\n"
        "    movw %gs, 6(%edi)\n"
        "    popl %gs\n"
        "    popl %es\n"
        "    popl %edi\n"
        "    popl %esi\n"
        "    popl %ebx\n"
        "    popl %ebp\n"
        "    ret\n");

static Descriptor descriptor(unsigned long base, unsigned long limit, unsigned long access,
                             unsigned long flags)
{
    Descriptor made;

    made.low = (limit & 0xFFFFUL) | (base << 16);
    made.high = ((base >> 16) & 0xFFUL) | (access << 8) | (limit & 0xF0000UL) | (flags << 20) |
                (base & 0xFF000000UL);

    return made;
}

static unsigned long ldt_set(const void *request)
{
    unsigned long answer = SYSCALL_LDT_SET;
    const void *block = request;

    __asm__ __volatile__("int $0x30" : "+a"(answer), "+c"(block) : : "edx", "memory", "cc");

    return answer;
}

static unsigned long ldt_set_one(unsigned long index, Descriptor made)
{
    SetRequest request;

    request.selector = SELECTOR(index);
    request.count = 1;
    request.descriptors[0] = made;

    return ldt_set(&request);
}

static void ldt_clear(unsigned long selector, unsigned long count)
{
    unsigned long answer = SYSCALL_LDT_CLEAR;
    unsigned long first = selector;
    unsigned long how_many = count;

    __asm__ __volatile__("int $0x30"
                         : "+a"(answer), "+c"(first), "+d"(how_many)
                         :
                         : "memory", "cc");
}

/* LAR's answer, or 0 when the selector names no descriptor ring 3 may see. */
static unsigned long rights(unsigned long selector)
{
    unsigned long value = 0;
    unsigned char valid;

    __asm__ __volatile__("larl %2, %0\n\tsetz %1" : "+r"(value), "=q"(valid) : "r"(selector) : "cc");

    return valid ? (value & RIGHTS_MASK) : 0;
}

static unsigned long limit_of(unsigned long selector)
{
    unsigned long value = 0;

    __asm__ __volatile__("lsll %1, %0" : "+r"(value) : "r"(selector) : "cc");

    return value;
}

static Descriptor code_descriptor(void)
{
    return descriptor((unsigned long) code16, (unsigned long) (code16_end - code16) - 1UL, CODE16,
                      FLAGS_16BIT);
}

static Descriptor data_descriptor(void)
{
    return descriptor((unsigned long) marks, sizeof(marks) - 1UL, DATA16, FLAGS_16BIT);
}

static int far_call_right(void)
{
    SetRequest request;

    request.selector = CODE_SELECTOR;
    request.count = 2;
    request.descriptors[0] = code_descriptor();
    request.descriptors[1] = data_descriptor();
    if (ldt_set(&request) != 0) {
        return 0;
    }

    marks[0] = 0;

    return far_call(DATA_SELECTOR) == CODE_SELECTOR && marks[0] == MARK;
}

static int rights_right(void)
{
    if (ldt_set_one(3UL, descriptor(0x400000UL, 0xFFUL, DATA16, FLAGS_GRANULAR_32BIT)) != 0) {
        return 0;
    }

    return rights(CODE_SELECTOR) == 0x0000FA00UL &&
           limit_of(CODE_SELECTOR) == (unsigned long) (code16_end - code16) - 1UL &&
           rights(DATA_SELECTOR) == 0x0000F200UL && limit_of(DATA_SELECTOR) == sizeof(marks) - 1UL &&
           rights(BIG_SELECTOR) == 0x00C0F200UL && limit_of(BIG_SELECTOR) == 0xFFFFFUL;
}

/* Each answers ERROR_INVALID_PARAMETER, and the entry stays empty. */
static int refused_right(void)
{
    static const unsigned long kinds[][4] = {
        {0x400000UL, 0xFFUL, 0x92UL, FLAGS_16BIT}, /* ring 0 */
        {0x400000UL, 0xFFUL, 0xB2UL, FLAGS_16BIT}, /* ring 1 */
        {0x400000UL, 0xFFUL, 0xE2UL, FLAGS_16BIT}, /* an LDT */
        {0x400000UL, 0xFFUL, 0xECUL, FLAGS_16BIT}, /* a call gate */
        {0, 0, 0, 0},                              /* an empty entry */
    };
    int right = 1;

    for (unsigned long kind = 0; kind < sizeof(kinds) / sizeof(kinds[0]); kind++) {
        Descriptor made = descriptor(kinds[kind][0], kinds[kind][1], kinds[kind][2], kinds[kind][3]);

        right = right && ldt_set_one(REFUSED_INDEX, made) == ERROR_INVALID_PARAMETER &&
                rights(SELECTOR(REFUSED_INDEX)) == 0;
    }

    SetRequest request;

    request.selector = SELECTOR(REFUSED_INDEX) & ~4UL;
    request.count = 1;
    request.descriptors[0] = data_descriptor();
    right = right && ldt_set(&request) == ERROR_INVALID_PARAMETER;

    request.selector = SELECTOR(REFUSED_INDEX);
    request.count = 0;
    right = right && ldt_set(&request) == ERROR_INVALID_PARAMETER;

    request.selector = SELECTOR(LAST_INDEX);
    request.count = 2;
    request.descriptors[1] = data_descriptor();
    right = right && ldt_set(&request) == ERROR_INVALID_PARAMETER;

    right = right && ldt_set((const void *) 0x10UL) == ERROR_NOACCESS;

    /* The header readable at a page's end, the descriptors on a page never committed. */
    unsigned char *pages = VirtualAlloc(0, 2UL * PAGE_SIZE, MEM_RESERVE, PAGE_NOACCESS);
    SetRequest *edge;

    if (pages == 0 || VirtualAlloc(pages, PAGE_SIZE, MEM_COMMIT, PAGE_READWRITE) == 0) {
        return 0;
    }
    edge = (SetRequest *) (pages + PAGE_SIZE - 8UL);
    edge->selector = SELECTOR(REFUSED_INDEX);
    edge->count = 1;
    right = right && ldt_set(edge) == ERROR_NOACCESS;

    return right && rights(SELECTOR(REFUSED_INDEX)) == 0;
}

/*
 * What a DPMI client may set, each put and read back by the processor: LAR's
 * answer, which a segment that is not present has too, and LSL's limit.
 */
static int taken_right(void)
{
    static const unsigned long kinds[][6] = {
        {0UL, 0xFFFFFUL, DATA16, FLAGS_GRANULAR_32BIT, 0x00C0F200UL, 0xFFFFFFFFUL}, /* 4 GiB */
        {0x400UL, 0x2FFUL, DATA16, FLAGS_16BIT, 0x0000F200UL, 0x2FFUL},      /* the low megabyte */
        {0xC0000000UL, 0xFFFFUL, DATA16, FLAGS_16BIT, 0x0000F200UL, 0xFFFFUL}, /* the kernel's */
        {0xFFFFFFFFUL, 0xFFFFUL, DATA16, FLAGS_16BIT, 0x0000F200UL, 0xFFFFUL}, /* one that wraps */
        {0x400000UL, 0xFFUL, 0x72UL, FLAGS_16BIT, 0x00007200UL, 0xFFUL},     /* not present */
        {0x400000UL, 0xFFUL, 0xFEUL, FLAGS_16BIT, 0x0000FE00UL, 0xFFUL},     /* conforming code */
        {0x400000UL, 0xFFFUL, 0xF6UL, 0x4UL, 0x0040F600UL, 0xFFFUL},         /* 32-bit expand-down */
    };
    int right = 1;

    for (unsigned long kind = 0; kind < sizeof(kinds) / sizeof(kinds[0]); kind++) {
        Descriptor made = descriptor(kinds[kind][0], kinds[kind][1], kinds[kind][2], kinds[kind][3]);

        right = right && ldt_set_one(REFUSED_INDEX, made) == 0 &&
                rights(SELECTOR(REFUSED_INDEX)) == kinds[kind][4] &&
                limit_of(SELECTOR(REFUSED_INDEX)) == kinds[kind][5];
    }
    ldt_clear(SELECTOR(REFUSED_INDEX), 1);

    return right && rights(SELECTOR(REFUSED_INDEX)) == 0;
}

static int all_or_none_right(void)
{
    SetRequest request;

    request.selector = SELECTOR(BATCH_INDEX);
    request.count = 3;
    request.descriptors[0] = data_descriptor();
    request.descriptors[1] = data_descriptor();
    request.descriptors[2] = descriptor(0x400000UL, 0xFFUL, 0x92UL, FLAGS_16BIT);
    if (ldt_set(&request) != ERROR_INVALID_PARAMETER || rights(SELECTOR(BATCH_INDEX)) != 0 ||
        rights(SELECTOR(BATCH_INDEX + 1UL)) != 0 || rights(SELECTOR(BATCH_INDEX + 2UL)) != 0) {
        return 0;
    }

    request.descriptors[2] = data_descriptor();

    return ldt_set(&request) == 0 && rights(SELECTOR(BATCH_INDEX)) == 0x0000F200UL &&
           rights(SELECTOR(BATCH_INDEX + 1UL)) == 0x0000F200UL &&
           rights(SELECTOR(BATCH_INDEX + 2UL)) == 0x0000F200UL;
}

/* ES and GS on the batch's first entry: kept across a clear of the second, nulled by their own. */
static unsigned long segments_bits(void)
{
    unsigned short seen[4];
    unsigned long bits = 0;

    segments_across(SELECTOR(BATCH_INDEX), SELECTOR(BATCH_INDEX + 1UL), seen);
    if (seen[0] == SELECTOR(BATCH_INDEX) && seen[1] == SELECTOR(BATCH_INDEX)) {
        bits |= APP_LDT_KEPT;
    }
    if (seen[2] == 0 && seen[3] == 0 && rights(SELECTOR(BATCH_INDEX)) == 0) {
        bits |= APP_LDT_NULLED;
    }

    return bits;
}

static unsigned long __stdcall spin_thread(void *unused)
{
    (void) unused;

    return far_call_spin(DATA_SELECTOR) == CODE_SELECTOR ? SPIN_EXIT : 0;
}

/*
 * The thread spins in 16-bit code, with an LDT selector in CS and DS, until
 * this one, which runs only once the spinner is preempted, sets the flag.
 */
static int preempted_right(void)
{
    unsigned long code = 0;
    void *thread;

    marks[1] = 0;
    thread = CreateThread(0, 0, spin_thread, 0, 0, 0);
    if (thread == 0) {
        return 0;
    }
    Sleep(50);
    marks[1] = 1;
    WaitForSingleObject(thread, INFINITE);
    GetExitCodeThread(thread, &code);
    CloseHandle(thread);

    return code == SPIN_EXIT;
}

/* Two moves, to two pages and to sixteen, each keeping what the table held and loaded again. */
static int grown_right(void)
{
    if (ldt_set_one(MIDDLE_INDEX, data_descriptor()) != 0 ||
        rights(SELECTOR(MIDDLE_INDEX)) != 0x0000F200UL || far_call(DATA_SELECTOR) != CODE_SELECTOR ||
        ldt_set_one(HIGH_INDEX, data_descriptor()) != 0) {
        return 0;
    }

    marks[0] = 0;

    return rights(SELECTOR(HIGH_INDEX)) == 0x0000F200UL &&
           rights(SELECTOR(MIDDLE_INDEX)) == 0x0000F200UL && far_call(DATA_SELECTOR) == CODE_SELECTOR &&
           far_call(SELECTOR(HIGH_INDEX)) == CODE_SELECTOR && marks[0] == MARK;
}

/* The child sees no entry of its parent's, and its own does not reach the parent. */
static unsigned long child(void)
{
    if (rights(CODE_SELECTOR) != 0 || rights(SELECTOR(HIGH_INDEX)) != 0 ||
        ldt_set_one(1UL, data_descriptor()) != 0 || rights(CODE_SELECTOR) != 0x0000F200UL) {
        return 1;
    }

    return CHILD_EXIT;
}

static int child_right(void)
{
    static char line[] = "\"C:\\APP.EXE\" /child";
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = 0;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process)) {
        return 0;
    }
    WaitForSingleObject(process.hProcess, INFINITE);
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    return code == CHILD_EXIT && rights(CODE_SELECTOR) == 0x0000FA00UL &&
           far_call(DATA_SELECTOR) == CODE_SELECTOR;
}

static int is_child(void)
{
    const char *line = GetCommandLineA();
    unsigned long length = app_strlen(line);

    return length >= 6 && app_text_equal(line + length - 6, "/child");
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;

    if (is_child()) {
        ExitProcess(child());
    }

    if (far_call_right()) {
        bits |= APP_LDT_FAR_CALL;
    }
    if (rights_right()) {
        bits |= APP_LDT_RIGHTS;
    }
    if (refused_right()) {
        bits |= APP_LDT_REFUSED;
    }
    if (taken_right()) {
        bits |= APP_LDT_TAKEN;
    }
    if (all_or_none_right()) {
        bits |= APP_LDT_ALL_OR_NONE;
    }
    bits |= segments_bits();
    if (preempted_right()) {
        bits |= APP_LDT_PREEMPTED;
    }
    if (grown_right()) {
        bits |= APP_LDT_GROWN;
    }
    if (child_right()) {
        bits |= APP_LDT_CHILD;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
