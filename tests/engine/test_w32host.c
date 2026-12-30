/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * W32HOST (programs/w32host/) with this test for its kernel, which begins it anew
 * after each stop, as the real one does: where the program begins, what the
 * kernel is told, what W32HOST does with each thing that the kernel can say, a
 * call into the program in the middle of one of its own, what the processor
 * refuses, a page that goes under an instruction, and two threads. What a real
 * kernel makes of it all is run.engine_w32_*'s to show.
 */

/* The signals and the memory calls are not in standard C. */
#define _GNU_SOURCE

#include <setjmp.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#include "engine.h"
#include "engine_test.h"
#include "host_test.h"

/* The engine that W32HOST has here, which can be one that makes no processor. */
static Engine used_engine;
static const Engine *const whole_engine = &tiny386_engine;

/* Its C files, under names that this process can have beside its own. */
#define malloc w32host_malloc
#define free w32host_free
#include "../../programs/w32host/memory.c"
#undef malloc
#undef free
#define tiny386_engine used_engine
#include "../../programs/w32host/w32host.c"
#undef tiny386_engine

/* The program's memory, at addresses of 32 bits. */
#define MEMORY 0x20000000U
#define MEMORY_SIZE 0x00010000U
#define CODE_AT (MEMORY + 0x1000U)
#define DATA_AT (MEMORY + 0x2000U)
#define GOING_AT (MEMORY + 0x3000U)
#define READ_ONLY_AT (MEMORY + 0x4000U)
#define STACK_TOP (MEMORY + 0x6000U)
#define BLOCK_AT (MEMORY + 0x7000U)
/* The block of the thread that runs. */
#define HANDED_AT (MEMORY + 0x8000U)
#define NOWHERE (MEMORY + MEMORY_SIZE)
/* A page more, which an engine cannot remember beside the one at GOING_AT. */
#define FAR_AT (GOING_AT + 0x00200000U)

#define AREA_SIZE (W32HOST_OWN_END - W32HOST_OWN_AT)
#define FLAGS_START 0x202U
#define USER_CODE 0x1BU
#define USER_DATA 0x23U
#define THREAD_DATA 0x33U
#define BLOCK_BYTES 16U

/* int 30h. */
#define CALL 0xCD, 0x30

static _Alignas(16) uint8_t areas[2][AREA_SIZE];
static uint32_t thread_number;
static uint8_t *memory;
/* How often the kernel was asked about a page, and which one was the last. */
static uint32_t asked;
static uint32_t asked_at;
/* Whether the page that goes is there, and whether the one to read can be written to. */
static bool is_gone;
static bool is_open;

/* What the kernel does at each stop of the program's, one after the other, up to NULL. */
typedef void (*Serve)(W32HostBlock *block);

/* Why W32HOST is out of its beginning again: nothing that it had there is of use after that. */
typedef enum
{
    Stopped = 1,
    Refused,
    Faulted
} leave_t;

static sigjmp_buf left;
static uint32_t fault_at;

void *w32host_thread(void)
{
    return areas[thread_number];
}

uint32_t w32host_call(uint32_t number, uint32_t argument)
{
    if (number == W32HOST_CALL_PAGE) {
        host_expect("a page's first byte", argument % ENGINE_PAGE_SIZE == 0);
        asked++;
        asked_at = argument;
        if (argument == GOING_AT) {
            return is_gone ? W32HOST_PAGE_NONE : W32HOST_PAGE_WRITE;
        }
        if (argument == READ_ONLY_AT) {
            return is_open ? W32HOST_PAGE_WRITE : W32HOST_PAGE_READ;
        }
        return argument - MEMORY < MEMORY_SIZE ? W32HOST_PAGE_WRITE : W32HOST_PAGE_NONE;
    }
    siglongjmp(left, number == W32HOST_CALL_STOPPED ? Stopped : Refused);
}

static void leave_emulator(int number, siginfo_t *info, void *context)
{
    (void) number;
    (void) context;
    fault_at = (uint32_t) (uintptr_t) info->si_addr;
    siglongjmp(left, Faulted);
}

static W32HostBlock *handed(void)
{
    return (W32HostBlock *) (uintptr_t) HANDED_AT;
}

/* The block as the kernel gives it: the program at @p eip, its flat segments, no word beside it. */
static W32HostBlock *new_block(uint32_t eip, uint32_t esp)
{
    W32HostBlock *block = handed();

    memset(block, 0xA5, sizeof(*block));
    *block = (W32HostBlock) {.esp = esp,
                             .eip = eip,
                             .eflags = FLAGS_START,
                             .cs = USER_CODE,
                             .ss = USER_DATA,
                             .ds = USER_DATA,
                             .es = USER_DATA,
                             .fs = THREAD_DATA,
                             .gs = USER_DATA};

    return block;
}

/* A new thread, whose area is as the kernel gives it. */
static void new_thread(uint32_t number)
{
    const W32HostThread given = {BLOCK_AT + number * BLOCK_BYTES, BLOCK_BYTES};

    memset(areas[number], 0, AREA_SIZE);
    memcpy(areas[number], &given, sizeof(given));
    thread_number = number;
}

static void put_code(const uint8_t *code, size_t size)
{
    memset(&memory[CODE_AT - MEMORY], 0xF4, ENGINE_PAGE_SIZE);
    memcpy(&memory[CODE_AT - MEMORY], code, size);
}

/*
 * The program runs from the block, and at each stop the next of @p serve has its
 * turn. False where W32HOST gave up.
 */
static bool run_program(const Serve *serve)
{
    W32HostBlock *block = handed();
    const Serve *volatile next = serve;

    for (;;) {
        switch (sigsetjmp(left, 1)) {
        case 0:
            w32host_begin(block);

        case Refused:
            return false;

        case Faulted:
            /* The registers are the engine's to say: these are from before. */
            memset(block, 0xA5, offsetof(W32HostBlock, vector));
            block->address = fault_at;
            block->told = W32HOST_TOLD_LEFT;
            break;

        default:
            if (*next == NULL) {
                return true;
            }
            block->told = 0;
            (*next++)(block);
            break;
        }
    }
}

static void expect_call(const W32HostBlock *block, uint32_t eip)
{
    host_expect_u32("the program calls", block->vector, W32HOST_VECTOR_CALL);
    host_expect_u32("and is behind the instruction", block->eip, eip);
}

static void serve_first_call(W32HostBlock *block)
{
    expect_call(block, CODE_AT + 24U);
    host_expect_u32("a number from its thread's block", block->eax, 0x11223344U);
    host_expect("the segments", block->cs == USER_CODE && block->ss == USER_DATA &&
                                    block->ds == USER_DATA && block->fs == THREAD_DATA);
    host_expect_u32("the stack", block->esp, STACK_TOP - 4U);
    host_expect_u32("the control word that it was to start with",
                    memory[DATA_AT - MEMORY] | memory[DATA_AT - MEMORY + 1U] << 8, 0x027FU);
    block->eax = 0x55667788U;
    block->esp += 4U;
}

static void serve_past_block(W32HostBlock *block)
{
    host_expect_u32("a fault", block->vector, GENERAL_PROTECTION);
    host_expect_u32("its error code", block->error, 0);
    host_expect_u32("at the instruction", block->eip, CODE_AT + 30U);
    host_expect_u32("what the kernel answered was there", block->ebx, 0x55667788U);
    host_expect_u32("and where it put the stack", block->esp, STACK_TOP);
    host_expect_u32("the x87 beside it", block->x87[0] | block->x87[1] << 8, 0x027FU);
    block->eip = CODE_AT + 36U;
}

static void serve_no_page(W32HostBlock *block)
{
    host_expect_u32("a page fault", block->vector, 14);
    host_expect_u32("for a write", block->error, 6);
    host_expect_u32("where", block->address, NOWHERE + 0x10U);
    host_expect_u32("at it", block->eip, CODE_AT + 36U);
}

/* From a thread's first instruction on: a call, a fault past the thread's block, a page fault. */
static void test_stops(void)
{
    static const uint8_t code[] = {
        0xD9, 0x3D, 0x00, 0x20, 0x00, 0x20, /* 0: fnstcw [DATA_AT] */
        0x64, 0xA1, 0x0C, 0x00, 0x00, 0x00, /* 6: mov eax, fs:[12] */
        0x68, 0x01, 0x00, 0x00, 0x00,       /* 12: push 1 */
        0x90, 0x90, 0x90, 0x90, 0x90,       /* 17 */
        CALL,                               /* 22 */
        0x89, 0xC3, 0x90, 0x90, 0x90, 0x90, /* 24: mov ebx, eax */
        0x64, 0xA0, 0x10, 0x00, 0x00, 0x00, /* 30: mov al, fs:[16] */
        0xA3, 0x10, 0x00, 0x01, 0x20,       /* 36: mov [NOWHERE + 10h], eax */
    };
    static const Serve serve[] = {serve_first_call, serve_past_block, serve_no_page, NULL};
    W32HostBlock *block = new_block(CODE_AT, STACK_TOP);

    new_thread(0);
    put_code(code, sizeof(code));
    memcpy(&memory[BLOCK_AT - MEMORY + 12U], "\x44\x33\x22\x11", 4);
    block->told = W32HOST_TOLD_X87;
    memcpy(block->x87, "\x7F\x02\xFF\xFF\x00\x00\xFF\xFF\xFF\xFF\xFF\xFF", 12);
    host_expect("all of it", run_program(serve));
}

static void serve_bios(W32HostBlock *block)
{
    host_expect_u32("the BIOS's data, where there is none", block->vector, 14);
    host_expect_u32("for a load", block->error, 4);
    host_expect_u32("at 400h", block->address, 0x400U);
}

/* A selector that programs for Windows 95 know by its number. */
static void test_bios(void)
{
    static const uint8_t code[] = {
        0x66, 0xB8, 0x43, 0x00, 0x8E, 0xC0, /* mov ax, 43h; mov es, ax */
        0x26, 0xA0, 0x00, 0x00, 0x00, 0x00, /* mov al, es:[0] */
    };
    static const Serve serve[] = {serve_bios, NULL};

    new_thread(0);
    put_code(code, sizeof(code));
    (void) new_block(CODE_AT, STACK_TOP);
    host_expect("all of it", run_program(serve));
}

static void serve_none_asked(W32HostBlock *block)
{
    expect_call(block, CODE_AT + 13U);
    host_expect_u32("no page is asked about that the processor lets the program have", asked, 0);
}

/* Two pages in turn, which take each other's place in the engine's memory. */
static void test_pages(void)
{
    static const uint8_t code[] = {
        0xA1, 0x00, 0x30, 0x00, 0x20,       /* 0: mov eax, [GOING_AT] */
        0x89, 0x05, 0x00, 0x30, 0x20, 0x20, /* 5: mov [FAR_AT], eax */
        CALL, 0xEB, 0xF1,                   /* 11: and back to the start */
    };
    static const Serve serve[] = {serve_none_asked, serve_none_asked, serve_none_asked, NULL};

    new_thread(0);
    put_code(code, sizeof(code));
    (void) new_block(CODE_AT, STACK_TOP);
    asked = 0;
    host_expect("all of it", run_program(serve));
}

/* The program does not get what it wanted at @p address, for @p error, and the kernel was asked. */
static void expect_refused(const W32HostBlock *block, uint32_t address, uint32_t error,
                           uint32_t askings)
{
    host_expect_u32("a page fault", block->vector, 14);
    host_expect_u32("where", block->address, address);
    host_expect_u32("what it did there", block->error, error);
    host_expect_u32("the kernel was asked", asked, askings);
}

static void serve_not_there(W32HostBlock *block)
{
    expect_refused(block, NOWHERE + 4U, 4U, 1);
    host_expect_u32("about that page", asked_at, NOWHERE);
    block->eip += 5U;
}

static void serve_not_to_write(W32HostBlock *block)
{
    expect_refused(block, READ_ONLY_AT + 8U, 7U, 2);
    host_expect_u32("about that page", asked_at, READ_ONLY_AT);
    host_expect_u32("behind a load from it, which was let through", block->ecx, 0x5A5A5A5AU);
    /* What an exception handler does that mends it and goes on. */
    is_open = true;
    (void) mprotect(&memory[READ_ONLY_AT - MEMORY], ENGINE_PAGE_SIZE, PROT_READ | PROT_WRITE);
}

static void serve_emulators(W32HostBlock *block)
{
    host_expect_u32("the store, begun again, is done",
                    memory[READ_ONLY_AT - MEMORY + 8U] | memory[READ_ONLY_AT - MEMORY + 9U] << 8,
                    0x4321U);
    /* The third asking was about the page that could be written to by then. */
    expect_refused(block, W32HOST_BASE + 0x10U, 4U, 3);
    is_open = false;
}

/*
 * What the processor refuses is asked about, once, and is the program's fault:
 * a page that is not there, and one that is only to be read. The emulator's own
 * memory the processor would let it have: it is no memory of the program's.
 */
static void test_refusals(void)
{
    static const uint8_t code[] = {
        0xA1, 0x04, 0x00, 0x01, 0x20,       /* 0: mov eax, [NOWHERE + 4] */
        0x8B, 0x0D, 0x00, 0x40, 0x00, 0x20, /* 5: mov ecx, [READ_ONLY_AT] */
        0x89, 0x15, 0x08, 0x40, 0x00, 0x20, /* 11: mov [READ_ONLY_AT + 8], edx */
        0xA1, 0x10, 0x00, 0x00, 0xA0,       /* 17: mov eax, [W32HOST_BASE + 10h] */
    };
    static const Serve serve[] = {serve_not_there, serve_not_to_write, serve_emulators, NULL};

    new_thread(0);
    put_code(code, sizeof(code));
    memset(&memory[READ_ONLY_AT - MEMORY], 0x5A, 4);
    (void) mprotect(&memory[READ_ONLY_AT - MEMORY], ENGINE_PAGE_SIZE, PROT_READ);
    new_block(CODE_AT, STACK_TOP)->edx = 0x87654321U;
    asked = 0;
    host_expect("all of it", run_program(serve));
}

/* An engine that does three instructions at a time, however many it is asked for. */
static engine_end_t run_three(EngineProcessor *processor, CpuDescriptor *table, GuestRegs *regs,
                              uint32_t instructions, CpuEvent *event)
{
    (void) instructions;

    return whole_engine->run(processor, table, regs, 3, event);
}

static void serve_counted_down(W32HostBlock *block)
{
    expect_call(block, CODE_AT + 10U);
    host_expect_u32("all of the loop is done", block->ecx, 0);
}

/* The kernel hears nothing of an engine's own rests. */
static void test_rests(void)
{
    static const uint8_t code[] = {
        0xB9, 0x64, 0x00, 0x00, 0x00, /* 0: mov ecx, 100 */
        0x49, 0x75, 0xFD,             /* 5: dec ecx; jnz 5 */
        CALL,                         /* 8 */
    };
    static const Serve serve[] = {serve_counted_down, NULL};

    new_thread(0);
    put_code(code, sizeof(code));
    (void) new_block(CODE_AT, STACK_TOP);
    used_engine.run = run_three;
    host_expect("all of it", run_program(serve));
    used_engine = *whole_engine;
}

static void serve_inner(W32HostBlock *block)
{
    expect_call(block, CODE_AT + 20U);
    host_expect_u32("what it was given", block->ecx, 0x77U);
}

/* The kernel has the program called at CODE_AT + 10h before it answers. */
static void serve_outer(W32HostBlock *block)
{
    static const Serve inner[] = {serve_inner, NULL};
    W32HostBlock own = *block;

    expect_call(block, CODE_AT + 4U);
    new_block(CODE_AT + 0x10U, own.esp - 0x40U)->ecx = 0x77U;
    host_expect("the call into the program", run_program(inner));
    own.eax = 0x99U;
    *block = own;
}

static void serve_after(W32HostBlock *block)
{
    expect_call(block, CODE_AT + 12U);
    host_expect_u32("the answer", block->eax, 0x99U);
    host_expect_u32("its own registers, as it had them", block->ecx, 0x01U);
    host_expect_u32("and the x87 that the inner one left",
                    memory[DATA_AT - MEMORY] | memory[DATA_AT - MEMORY + 1U] << 8, 0x3800U);
}

/* A call into the program while it waits for the answer to one of its own. */
static void test_nested(void)
{
    static const uint8_t code[] = {
        0xB1, 0x01, CALL,                   /* 0: mov cl, 1 */
        0xDD, 0x3D, 0x00, 0x20, 0x00, 0x20, /* 4: fnstsw [DATA_AT] */
        CALL, 0xF4, 0xF4, 0xF4, 0xF4,       /* 10 */
        0xD9, 0xE8, CALL, CALL,             /* 16: fld1, what is called in between, and its end */
    };
    static const Serve serve[] = {serve_outer, serve_after, NULL};

    new_thread(0);
    put_code(code, sizeof(code));
    (void) new_block(CODE_AT, STACK_TOP);
    host_expect("all of it", run_program(serve));
}

static void serve_taken(W32HostBlock *block)
{
    (void) block;
    is_gone = true;
    (void) mprotect(&memory[GOING_AT - MEMORY], ENGINE_PAGE_SIZE, PROT_NONE);
}

static void serve_gone(W32HostBlock *block)
{
    host_expect_u32("the engine asks, and the fault is the program's", block->vector, 14);
    host_expect_u32("for a write", block->error, 6);
    host_expect_u32("where it was", block->address, GOING_AT);
    host_expect_u32("at the instruction", block->eip, CODE_AT + 8U);
    host_expect_u32("with its registers", block->edx, 0x12345678U);
    is_gone = false;
    (void) mprotect(&memory[GOING_AT - MEMORY], ENGINE_PAGE_SIZE, PROT_READ | PROT_WRITE);
}

static void serve_counted(W32HostBlock *block)
{
    expect_call(block, CODE_AT + 8U);
    host_expect_u32("an addition that was begun three times is done once", block->ecx, 2);
}

/* The page goes and nobody says so: the processor refuses, and the kernel hears that first. */
static void test_left(void)
{
    static const uint8_t code[] = {
        0xFF, 0x05, 0x00, 0x30, 0x00, 0x20, /* 0: inc dword [GOING_AT] */
        CALL,                               /* 6 */
        0xFF, 0x05, 0x00, 0x30, 0x00, 0x20, /* 8: the same */
        0x8B, 0x0D, 0x00, 0x30, 0x00, 0x20, /* 14: mov ecx, [GOING_AT] */
        0xEB, 0xF0,                         /* 20: jmp 6 */
    };
    static const Serve serve[] = {serve_taken, serve_gone, serve_counted, NULL};

    new_thread(0);
    put_code(code, sizeof(code));
    memset(&memory[GOING_AT - MEMORY], 0, 4);
    new_block(CODE_AT, STACK_TOP)->edx = 0x12345678U;
    host_expect("all of it", run_program(serve));
}

/* The x87's status word that each thread starts with: another top. */
static const uint16_t first_status[2] = {0x3800U, 0x3000U};

static void serve_word(W32HostBlock *block)
{
    uint16_t status;

    memcpy(&status, &memory[DATA_AT - MEMORY], sizeof(status));
    expect_call(block, CODE_AT + 14U);
    host_expect_u32("each thread's own block", block->eax, 0x1000U + thread_number);
    host_expect_u32("and its own x87", status, first_status[thread_number]);
    block->eip = CODE_AT;
}

/* A second thread of the program has a processor of its own, and the first one keeps its. */
static void test_two_threads(void)
{
    static const uint8_t code[] = {
        0x64, 0xA1, 0x00, 0x00, 0x00, 0x00, /* 0: mov eax, fs:[0] */
        0xDD, 0x3D, 0x00, 0x20, 0x00, 0x20, /* 6: fnstsw [DATA_AT] */
        CALL,                               /* 12 */
    };
    static const Serve serve[] = {serve_word, serve_word, NULL};

    put_code(code, sizeof(code));
    for (uint32_t number = 0; number < 2; number++) {
        W32HostBlock *block = new_block(CODE_AT, STACK_TOP);
        uint32_t word = 0x1000U + number;

        new_thread(number);
        memcpy(&memory[BLOCK_AT - MEMORY + number * BLOCK_BYTES], &word, sizeof(word));
        block->told = W32HOST_TOLD_X87;
        memcpy(block->x87, "\x7F\x03\xFF\xFF\x00\x00\xFF\xFF\xFF\xFF\xFF\xFF", 12);
        memcpy(&block->x87[4], &first_status[number], sizeof(first_status[number]));
        host_expect("all of it", run_program(serve));
    }
    thread_number = 0;
    (void) new_block(CODE_AT, STACK_TOP);
    host_expect("the first one goes on", run_program(serve));
}

static EngineProcessor *make_none(const EngineHost *host)
{
    (void) host;

    return NULL;
}

/* An area that is full. Without a processor the kernel hears of a call that there is not. */
static void test_no_memory(void)
{
    static const Serve serve[] = {NULL};
    uint8_t *first;
    uint8_t *second;

    new_thread(0);
    first = w32host_malloc(1);
    second = w32host_malloc(17);
    host_expect("memory is given sixteen bytes at a time",
                first != NULL && second == first + 16U && (uintptr_t) first % 16U == 0);
    host_expect("behind what the thread has of its own",
                first >= &areas[0][W32HOST_THREAD_SIZE + sizeof(uint32_t)]);
    host_expect("not more than there is",
                w32host_malloc(AREA_SIZE) == NULL && w32host_malloc((size_t) 0U - 8U) == NULL);
    host_expect("but all of it",
                w32host_malloc((size_t) (&areas[0][AREA_SIZE] - (second + 32U))) == second + 32U);
    host_expect("and then none", w32host_malloc(1) == NULL);
    used_engine.make = make_none;
    (void) new_block(CODE_AT, STACK_TOP);
    host_expect("no processor, and the kernel hears of it", !run_program(serve));
    used_engine = *whole_engine;
}

/* Memory at an address that a program or the emulator has in Forever95. */
static bool map_at(uint32_t address, uint32_t size)
{
    void *wanted = (void *) (uintptr_t) address;

    return mmap(wanted, size, PROT_READ | PROT_WRITE,
                MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == wanted;
}

void test_engine_w32host(void)
{
    struct sigaction action = {.sa_sigaction = leave_emulator, .sa_flags = SA_SIGINFO};
    struct sigaction before;
    bool is_there = map_at(MEMORY, MEMORY_SIZE) && map_at(FAR_AT, ENGINE_PAGE_SIZE) &&
                    map_at(W32HOST_BASE, ENGINE_PAGE_SIZE);

    host_expect("the program's memory, and some of the emulator's", is_there);
    if (!is_there) {
        return;
    }
    memory = (uint8_t *) (uintptr_t) MEMORY;
    used_engine = *whole_engine;
    /* The processor's refusals, which the kernel hears of first. */
    sigaction(SIGSEGV, &action, &before);
    test_stops();
    test_bios();
    test_pages();
    test_refusals();
    test_rests();
    test_nested();
    test_left();
    test_two_threads();
    test_no_memory();
    sigaction(SIGSEGV, &before, NULL);
    munmap(memory, MEMORY_SIZE);
    munmap((void *) (uintptr_t) FAR_AT, ENGINE_PAGE_SIZE);
    munmap((void *) (uintptr_t) W32HOST_BASE, ENGINE_PAGE_SIZE);
}
