/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * W32HOST (programs/w32host/) with this test for its kernel: where the program
 * begins, what the kernel is told when it stops, what W32HOST does with each
 * thing that the kernel can say, a call into the program in the middle of one of
 * its own, a page that goes under an instruction, and two threads. What a real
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
#define STACK_TOP (MEMORY + 0x6000U)
#define BLOCK_AT (MEMORY + 0x7000U)
/* The blocks, which a kernel puts on the emulator's stack. */
#define FIRST_AT (MEMORY + 0x8000U)
#define SECOND_AT (MEMORY + 0x8400U)
#define NOWHERE (MEMORY + MEMORY_SIZE)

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
/* How often the page that goes was asked for, and whether it is there. */
static uint32_t asked;
static bool is_gone;

/* What the kernel does when the program has stopped: the next one of a test's, or it is over. */
typedef void (*Serve)(W32HostBlock *block);

static const Serve *serves;
static jmp_buf over;
static uint32_t refused;

void *w32host_thread(void)
{
    return areas[thread_number];
}

uint32_t w32host_call(uint32_t number, uint32_t argument)
{
    if (number == W32HOST_CALL_PAGE) {
        host_expect("a page's first byte", argument % ENGINE_PAGE_SIZE == 0);
        if (argument == GOING_AT) {
            asked++;
            return is_gone ? W32HOST_PAGE_NONE : W32HOST_PAGE_WRITE;
        }
        return argument - MEMORY < MEMORY_SIZE ? W32HOST_PAGE_WRITE : W32HOST_PAGE_NONE;
    }
    if (number != W32HOST_CALL_STOPPED) {
        refused++;
        longjmp(over, 1);
    }

    W32HostBlock *block = (W32HostBlock *) (uintptr_t) argument;
    Serve serve = *serves++;

    if (serve == NULL) {
        longjmp(over, 1);
    }
    block->told = 0;
    serve(block);

    return 0;
}

static W32HostBlock *block_at(uint32_t address)
{
    return (W32HostBlock *) (uintptr_t) address;
}

/* A block as the kernel gives one: the program at @p eip, its flat segments, no word beside it. */
static W32HostBlock *new_block(uint32_t address, uint32_t eip, uint32_t esp)
{
    W32HostBlock *block = block_at(address);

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

/* The program runs from @p block until @p serve, a list that NULL ends, has been gone through. */
static void begin(W32HostBlock *block, const Serve *serve)
{
    serves = serve;
    if (setjmp(over) == 0) {
        w32host_begin(block);
    }
}

static void expect_call(const W32HostBlock *block, uint32_t eip)
{
    host_expect_u32("the program calls", block->vector, W32HOST_VECTOR_CALL);
    host_expect_u32("with no error code", block->error, 0);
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
        0x64, 0xA1, 0x10, 0x00, 0x00, 0x00, /* 30: mov eax, fs:[16] */
        0xA3, 0x10, 0x00, 0x01, 0x20,       /* 36: mov [NOWHERE + 10h], eax */
    };
    static const Serve serve[] = {serve_first_call, serve_past_block, serve_no_page, NULL};
    W32HostBlock *block = new_block(FIRST_AT, CODE_AT, STACK_TOP);

    new_thread(0);
    put_code(code, sizeof(code));
    memcpy(&memory[BLOCK_AT - MEMORY + 12U], "\x44\x33\x22\x11", 4);
    block->told = W32HOST_TOLD_X87;
    memcpy(block->x87, "\x7F\x02\xFF\xFF\x00\x00\xFF\xFF\xFF\xFF\xFF\xFF", 12);
    begin(block, serve);
    host_expect("all of it", *(serves - 1) == NULL);
}

static uint32_t asked_before;

static void serve_and_remember(W32HostBlock *block)
{
    (void) block;
    asked_before = asked;
}

static void serve_with_pages(W32HostBlock *block)
{
    host_expect_u32("a page is asked for once", asked, asked_before);
    block->told = W32HOST_TOLD_PAGES;
}

static void serve_asked_again(W32HostBlock *block)
{
    (void) block;
    host_expect_u32("and again when something has changed", asked, asked_before + 1U);
    is_gone = true;
    block->told = W32HOST_TOLD_PAGES;
}

static void serve_gone(W32HostBlock *block)
{
    host_expect_u32("a page that has gone is a fault", block->vector, 14);
    host_expect_u32("where it was", block->address, GOING_AT);
    is_gone = false;
}

static void test_pages(void)
{
    static const uint8_t code[] = {
        0xA1, 0x00, 0x30, 0x00, 0x20, /* mov eax, [GOING_AT] */
        CALL, 0xEB, 0xF7,             /* jmp to the start */
    };
    static const Serve serve[] = {serve_and_remember, serve_with_pages, serve_asked_again,
                                  serve_gone, NULL};

    new_thread(0);
    put_code(code, sizeof(code));
    begin(new_block(FIRST_AT, CODE_AT, STACK_TOP), serve);
    host_expect("all of it", *(serves - 1) == NULL);
}

static uint32_t turns;

static void serve_nothing(W32HostBlock *block)
{
    host_expect_u32("only to ask", block->vector, W32HOST_VECTOR_NONE);
    host_expect("the program is in its loop", block->eip == CODE_AT || block->eip == CODE_AT + 1U);
    host_expect("and gets on", block->ecx > turns);
    turns = block->ecx;
}

/* One that never calls: the kernel is asked all the same whether something has changed. */
static void test_endless(void)
{
    static const uint8_t code[] = {0x41, 0xEB, 0xFD}; /* inc ecx; jmp to the start */
    static const Serve serve[] = {serve_nothing, serve_nothing, serve_nothing, NULL};

    turns = 0;
    new_thread(0);
    put_code(code, sizeof(code));
    begin(new_block(FIRST_AT, CODE_AT, STACK_TOP), serve);
    host_expect("all of it", *(serves - 1) == NULL);
}

static jmp_buf outer_over;

static void serve_inner(W32HostBlock *block)
{
    host_expect("the inner one's own block", block == block_at(SECOND_AT));
    expect_call(block, CODE_AT + 20U);
    host_expect_u32("what it was given", block->ecx, 0x77U);
    /* The call into the program is over: nothing goes back into what ran it. */
    longjmp(outer_over, 1);
}

/* The kernel has the program called at CODE_AT + 10h before it answers. */
static void serve_outer(W32HostBlock *block)
{
    static const Serve inner[] = {serve_inner, NULL};
    const Serve *rest = serves;
    W32HostBlock *second = new_block(SECOND_AT, CODE_AT + 0x10U, block->esp - 0x40U);

    expect_call(block, CODE_AT + 4U);
    second->ecx = 0x77U;
    serves = inner;
    if (setjmp(outer_over) == 0) {
        w32host_begin(second);
    }
    serves = rest;
    block->eax = 0x99U;
}

static void serve_after(W32HostBlock *block)
{
    host_expect("the outer one's block again", block == block_at(FIRST_AT));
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
        0xD9, 0xE8, CALL,                   /* 16: fld1, what is called in between */
    };
    static const Serve serve[] = {serve_outer, serve_after, NULL};

    new_thread(0);
    put_code(code, sizeof(code));
    begin(new_block(FIRST_AT, CODE_AT, STACK_TOP), serve);
    host_expect("all of it", *(serves - 1) == NULL);
}

static sigjmp_buf faulted;

static void leave_program(int number)
{
    (void) number;
    siglongjmp(faulted, 1);
}

static void serve_taken(W32HostBlock *block)
{
    (void) block;
    (void) mprotect(&memory[GOING_AT - MEMORY], ENGINE_PAGE_SIZE, PROT_NONE);
}

static void serve_counted(W32HostBlock *block)
{
    expect_call(block, CODE_AT + 8U);
    host_expect_u32("an addition that was begun twice is done once", block->ecx, 2);
}

/* The page goes and the engine has not heard of it: the kernel begins the emulator again. */
static void test_left(void)
{
    static const uint8_t code[] = {
        0xFF, 0x05, 0x00, 0x30, 0x00, 0x20, /* 0: inc dword [GOING_AT] */
        CALL,                               /* 6 */
        0xFF, 0x05, 0x00, 0x30, 0x00, 0x20, /* 8: the same */
        0x8B, 0x0D, 0x00, 0x30, 0x00, 0x20, /* 14: mov ecx, [GOING_AT] */
        0xEB, 0xF0,                         /* 20: jmp 6 */
    };
    static const Serve serve[] = {serve_taken, serve_counted, NULL};
    struct sigaction action = {.sa_handler = leave_program};
    struct sigaction before;
    W32HostBlock *block = new_block(FIRST_AT, CODE_AT, STACK_TOP);

    new_thread(0);
    put_code(code, sizeof(code));
    memset(&memory[GOING_AT - MEMORY], 0, 4);
    sigaction(SIGSEGV, &action, &before);
    serves = serve;
    if (setjmp(over) == 0) {
        if (sigsetjmp(faulted, 1) == 0) {
            w32host_begin(block);
        }
        (void) mprotect(&memory[GOING_AT - MEMORY], ENGINE_PAGE_SIZE, PROT_READ | PROT_WRITE);
        /* Its registers are the engine's to say: these are from before. */
        memset(block, 0xA5, offsetof(W32HostBlock, vector));
        block->told = W32HOST_TOLD_LEFT | W32HOST_TOLD_PAGES;
        w32host_begin(block);
    }
    sigaction(SIGSEGV, &before, NULL);
    host_expect("all of it", *(serves - 1) == NULL);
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
        W32HostBlock *block = new_block(FIRST_AT, CODE_AT, STACK_TOP);
        uint32_t word = 0x1000U + number;

        new_thread(number);
        memcpy(&memory[BLOCK_AT - MEMORY + number * BLOCK_BYTES], &word, sizeof(word));
        block->told = W32HOST_TOLD_X87;
        memcpy(block->x87, "\x7F\x03\xFF\xFF\x00\x00\xFF\xFF\xFF\xFF\xFF\xFF", 12);
        memcpy(&block->x87[4], &first_status[number], sizeof(first_status[number]));
        begin(block, serve);
        host_expect("all of it", *(serves - 1) == NULL);
    }
    thread_number = 0;
    begin(new_block(FIRST_AT, CODE_AT, STACK_TOP), serve);
    host_expect("the first one goes on", *(serves - 1) == NULL);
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
    refused = 0;
    used_engine.make = make_none;
    begin(new_block(FIRST_AT, CODE_AT, STACK_TOP), serve);
    host_expect_u32("no processor, and the kernel hears of it", refused, 1);
    used_engine = *whole_engine;
}

void test_engine_w32host(void)
{
    memory = mmap((void *) (uintptr_t) MEMORY, MEMORY_SIZE, PROT_READ | PROT_WRITE,
                  MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    host_expect("the program's memory", memory == (void *) (uintptr_t) MEMORY);
    if (memory != (void *) (uintptr_t) MEMORY) {
        return;
    }
    used_engine = *whole_engine;
    test_stops();
    test_pages();
    test_endless();
    test_nested();
    test_left();
    test_two_threads();
    test_no_memory();
    munmap(memory, MEMORY_SIZE);
}
