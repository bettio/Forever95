/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * An engine for a flat program (engine.h, system()): its segments are its
 * system's, with the numbers that our kernel gives them, and its thread's block
 * is what FS reaches. Then a page that goes after the engine was told that it is
 * there: the access is a fault of the host's own, and each instruction that was
 * left so has to be as good as never begun.
 */

/* The signals and the memory calls are not in standard C. */
#define _GNU_SOURCE

#include <setjmp.h>
#include <signal.h>
#include <stddef.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/mman.h>

#include "cpu.h"
#include "engine.h"
#include "engine_test.h"
#include "host_test.h"

/* The guest's memory from address 0 on, a page for each thing. */
#define MEMORY_SIZE 0x00010000U
#define CODE_AT 0x00001000U
#define DATA_AT 0x00002000U
/* The one that goes: its own end is the program's stack, 80h bytes from the top. */
#define GOING_AT 0x00003000U
#define STACK_AT (GOING_AT + 0xF80U)
#define BLOCK_AT 0x00005000U
#define BLOCK_SIZE 16U
#define MANY 100U

#define GENERAL_PROTECTION 13U
#define PAGE_FAULT 14U
/* INT 30h's gate in an error code. */
#define GATE_30 0x182U

/* Our kernel's (gdt.h). */
#define USER_CODE 0x1BU
#define USER_DATA 0x23U
#define THREAD_DATA 0x33U
#define SYSTEM_ENTRIES 9U
#define DESCRIPTOR_ACCESSED 0x100U

/* Every page of 4 GB, privilege 3 and 32 bits, not marked as used yet. */
#define FLAT_CODE ((CpuDescriptor) {0x0000FFFFU, 0x00CFFA00U})
#define FLAT_DATA ((CpuDescriptor) {0x0000FFFFU, 0x00CFF200U})

static uint8_t *memory;
/* One more than the engine is told of. */
static CpuDescriptor system_entries[SYSTEM_ENTRIES + 1U];
static const Engine *engine;
static EngineProcessor *processor;
static GuestRegs regs;
static CpuEvent event;
/* What the guest is told of the page that goes. */
static engine_page_t going = EnginePageWrite;

static engine_page_t page(void *context, uint32_t linear, uint8_t **place_out)
{
    (void) context;
    if (linear == 0 || linear >= MEMORY_SIZE) {
        return EnginePageNone;
    }
    *place_out = &memory[linear];

    return linear == GOING_AT ? going : EnginePageWrite;
}

static void begin(const uint8_t *code, uint32_t size)
{
    memset(&memory[CODE_AT], 0xF4, ENGINE_PAGE_SIZE);
    memcpy(&memory[CODE_AT], code, size);
    regs = (GuestRegs) {.esp = STACK_AT,
                        .eip = CODE_AT,
                        .eflags = CPU_FLAG_INTERRUPT | 2U,
                        .cs = USER_CODE,
                        .ss = USER_DATA,
                        .ds = USER_DATA,
                        .es = USER_DATA,
                        .fs = THREAD_DATA};
    event = (CpuEvent) {0xFFU, 0xFFU, 0xFFU};
}

static void run_to_fault(const char *what, uint32_t vector, uint32_t error, uint32_t eip)
{
    host_expect(what, engine->run(processor, NULL, &regs, MANY, &event) == EngineFaulted);
    host_expect_u32(what, event.vector, vector);
    host_expect_u32(what, event.error, error);
    host_expect_u32(what, regs.eip, CODE_AT + eip);
}

static void test_segments(void)
{
    static const uint8_t call[] = {
        0x68, 0x78, 0x56, 0x34, 0x12,             /* push 12345678h */
        0x58,                                     /* pop eax */
        0x64, 0x8B, 0x0D, 0x00, 0x00, 0x00, 0x00, /* mov ecx, fs:[0] */
        0x64, 0x8B, 0x15, 0x0C, 0x00, 0x00, 0x00, /* mov edx, fs:[12] */
        0xCD, 0x30,                               /* int 30h */
    };
    static const uint8_t past[] = {0x64, 0xA1, 0x0D, 0x00, 0x00, 0x00}; /* mov eax, fs:[13] */
    static const uint8_t code[] = {0xA2, 0x00, 0x20, 0x00, 0x00,        /* mov [2000h], al */
                                   0x2E, 0xA2, 0x00, 0x20, 0x00, 0x00}; /* mov cs:[2000h], al */
    static const uint8_t own[] = {0x66, 0xB8, 0x0F, 0x00, 0x8E, 0xC0}; /* mov ax, 0Fh; mov es, ax */
    static const uint8_t bios[] = {0x66, 0xB8, 0x43, 0x00, 0x8E, 0xC0, /* mov ax, 43h; mov es, ax */
                                   0x26, 0xA0, 0x00, 0x00, 0x00, 0x00}; /* mov al, es:[0] */

    memcpy(&memory[BLOCK_AT], "\xFF\xFF\xFF\xFF", 4);
    memcpy(&memory[BLOCK_AT + 12U], "\x57\x00\x00\x00", 4);
    begin(call, sizeof(call));
    run_to_fault("INT 30h, at it", GENERAL_PROTECTION, GATE_30, sizeof(call) - 2U);
    host_expect_u32("what was pushed", regs.eax, 0x12345678U);
    host_expect_u32("FS:[0]", regs.ecx, 0xFFFFFFFFU);
    host_expect_u32("FS:[12]", regs.edx, 0x57);
    host_expect("the segments stay", regs.cs == USER_CODE && regs.ss == USER_DATA &&
                                         regs.ds == USER_DATA && regs.fs == THREAD_DATA);
    host_expect("each is marked in the host's own table",
                (system_entries[3].high & system_entries[4].high & system_entries[6].high &
                 DESCRIPTOR_ACCESSED) != 0);

    begin(past, sizeof(past));
    run_to_fault("a dword past the thread's block", GENERAL_PROTECTION, 0, 0);
    begin(code, sizeof(code));
    run_to_fault("a store through the code's segment", GENERAL_PROTECTION, 0, 5);
    begin(own, sizeof(own));
    run_to_fault("a table of its own, which it has not", GENERAL_PROTECTION, 0x0C, 4);
    begin(own, sizeof(own));
    regs.ds = 0x0F;
    regs.gs = 0x4B;
    run_to_fault("the same", GENERAL_PROTECTION, 0x0C, 4);
    host_expect("one of it is null from the start, and one past the system's end",
                regs.ds == 0 && regs.gs == 0);
    begin(own, sizeof(own));
    regs.cs = 0x0F;
    run_to_fault("and code there does not begin", GENERAL_PROTECTION, 0x0C, 0);

    begin(bios, sizeof(bios));
    run_to_fault("the BIOS's data, where there is none", PAGE_FAULT, 4, 6);
    host_expect_u32("at 400h", event.address, 0x400U);
}

static sigjmp_buf outside;

static void leave_run(int number)
{
    (void) number;
    siglongjmp(outside, 1);
}

/* Each reads the page that goes, at GOING_AT or on the stack there, and some write it. */
static const struct
{
    const char *what;
    bool stores;
    uint8_t code[8];
} accesses[] = {
    {"a load", false, {0xA1, 0x10, 0x30, 0x00, 0x00}},
    {"a store", true, {0xA3, 0x10, 0x30, 0x00, 0x00}},
    {"a load of a byte into a word", false, {0x0F, 0xB6, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"an addition to memory", true, {0x01, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"an addition from memory", false, {0x03, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"an addition with carry to memory", true, {0x11, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"an addition with carry from memory", false, {0x13, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"a subtraction with borrow of a byte", true, {0x18, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"a logical AND", true, {0x21, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"a comparison", false, {0x3B, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"a comparison of bits", false, {0x85, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"an increment", true, {0xFF, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"a negation", true, {0xF7, 0x1D, 0x10, 0x30, 0x00, 0x00}},
    {"a shift", true, {0xD1, 0x25, 0x10, 0x30, 0x00, 0x00}},
    {"a shift to the right", true, {0xD1, 0x2D, 0x10, 0x30, 0x00, 0x00}},
    {"a shift with the sign", true, {0xD1, 0x3D, 0x10, 0x30, 0x00, 0x00}},
    {"a shift of two", true, {0x0F, 0xA5, 0x15, 0x10, 0x30, 0x00, 0x00}},
    {"a shift of two to the right", true, {0x0F, 0xAD, 0x15, 0x10, 0x30, 0x00, 0x00}},
    {"a rotation", true, {0xD1, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"a rotation to the right", true, {0xD1, 0x0D, 0x10, 0x30, 0x00, 0x00}},
    /* Out of these two comes no carry. */
    {"a rotation through the carry", true, {0xD1, 0x15, 0x0D, 0x30, 0x00, 0x00}},
    {"a rotation through it to the right", true, {0xD1, 0x1D, 0x11, 0x30, 0x00, 0x00}},
    {"a bit's test and change", true, {0x0F, 0xBA, 0x3D, 0x10, 0x30, 0x00, 0x00, 0x05}},
    {"an exchange", true, {0x87, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"an exchange and addition", true, {0x0F, 0xC1, 0x05, 0x10, 0x30, 0x00, 0x00}},
    /* EAX is what is there, and the last is not. */
    {"a compare and exchange", true, {0x0F, 0xB1, 0x0D, 0x20, 0x30, 0x00, 0x00}},
    {"one that does not exchange", false, {0x0F, 0xB1, 0x0D, 0x10, 0x30, 0x00, 0x00}},
    {"a multiplication", false, {0xF7, 0x25, 0x10, 0x30, 0x00, 0x00}},
    {"a multiplication of 16 bits", false, {0x66, 0xF7, 0x25, 0x10, 0x30, 0x00, 0x00}},
    {"a multiplication of a byte", false, {0xF6, 0x25, 0x10, 0x30, 0x00, 0x00}},
    {"one with a sign", false, {0xF7, 0x2D, 0x10, 0x30, 0x00, 0x00}},
    {"one with a sign of 16 bits", false, {0x66, 0xF7, 0x2D, 0x10, 0x30, 0x00, 0x00}},
    {"one with a sign of a byte", false, {0xF6, 0x2D, 0x10, 0x30, 0x00, 0x00}},
    {"one into a register", false, {0x0F, 0xAF, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"one of 16 bits into one", false, {0x66, 0x0F, 0xAF, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"a push", true, {0x50}},
    {"a push of 16 bits", true, {0x66, 0x50}},
    {"a push of the flags", true, {0x9C}},
    {"a push of a segment", true, {0x1E}},
    {"a push of all", true, {0x60}},
    {"a push from memory", true, {0xFF, 0x35, 0x10, 0x30, 0x00, 0x00}},
    {"a pop", false, {0x58}},
    {"a pop of the flags", false, {0x9D}},
    {"a pop of all", false, {0x61}},
    {"a pop into memory", true, {0x8F, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"a call", true, {0xE8, 0x00, 0x00, 0x00, 0x00}},
    {"a call through a register", true, {0xFF, 0xD0}},
    {"a far call", true, {0x9A, 0x00, 0x10, 0x00, 0x00, USER_CODE, 0x00}},
    {"a return", false, {0xC3}},
    {"an ENTER", true, {0xC8, 0x08, 0x00, 0x00}},
    {"a LEAVE", false, {0xC9}},
    {"a string store", true, {0xAA}},
    {"a string load", false, {0xAC}},
    {"a string copy", true, {0xA5}},
    {"a string comparison", false, {0xA7}},
    {"a jump through memory", false, {0xFF, 0x25, 0x10, 0x30, 0x00, 0x00}},
    {"an x87 load", false, {0xDD, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"an x87 addition", false, {0xD8, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"an x87 store and pop", true, {0xDD, 0x1D, 0x10, 0x30, 0x00, 0x00}},
    {"one of 80 bits", true, {0xDB, 0x3D, 0x10, 0x30, 0x00, 0x00}},
    {"one of an integer", true, {0xDB, 0x1D, 0x10, 0x30, 0x00, 0x00}},
    {"one of a decimal", true, {0xDF, 0x35, 0x10, 0x30, 0x00, 0x00}},
    {"an x87 environment's store", true, {0xD9, 0x35, 0x10, 0x30, 0x00, 0x00}},
    {"an x87 state's store", true, {0xDD, 0x35, 0x10, 0x30, 0x00, 0x00}},
    {"an x87 state's load", false, {0xDD, 0x25, 0x10, 0x30, 0x00, 0x00}},
};

/* What an access finds and leaves. */
typedef struct
{
    GuestRegs regs;
    EngineX87 x87;
    uint8_t page[ENGINE_PAGE_SIZE];
} State;

/* Two numbers, and rounding up. */
static EngineX87 x87_before;

static void make_x87(void)
{
    static const uint8_t code[] = {
        0x9B, 0xDB, 0xE3,             /* finit */
        0xD9, 0xEB, 0xD9, 0xE8,       /* fldpi; fld1 */
        0x68, 0x7F, 0x0B, 0x00, 0x00, /* push 0B7Fh */
        0xD9, 0x2C, 0x24,             /* fldcw [esp] */
        0xCD, 0x30,                   /* int 30h */
    };

    begin(code, sizeof(code));
    run_to_fault("the x87's start", GENERAL_PROTECTION, GATE_30, sizeof(code) - 2U);
    engine->x87_give(processor, &x87_before);
}

/* An access, and before it an instruction whose flags nobody has asked for by then: a carry. */
static void begin_access(size_t number)
{
    uint8_t code[2U + sizeof(accesses[number].code)] = {0x38, 0xD9}; /* cmp cl, bl */

    memcpy(&code[2], accesses[number].code, sizeof(accesses[number].code));
    begin(code, sizeof(code));
    regs.eax = 0x01020304U;
    regs.ecx = 0x11121314U;
    regs.edx = 0x21222324U;
    regs.ebx = 0x31323334U;
    regs.ebp = STACK_AT + 0x20U;
    regs.esi = GOING_AT + 0x40U;
    regs.edi = GOING_AT + 0x60U;
    for (uint32_t at = 0; at < ENGINE_PAGE_SIZE; at++) {
        memory[GOING_AT + at] = (uint8_t) (at * 7U + 1U);
    }
    memcpy(&memory[GOING_AT + 0x20U], &regs.eax, sizeof(regs.eax));
    engine->x87_take(processor, &x87_before);
}

static void keep(State *state_out)
{
    memset(state_out, 0, sizeof(*state_out));
    state_out->regs = regs;
    engine->x87_give(processor, &state_out->x87);
    memcpy(state_out->page, &memory[GOING_AT], ENGINE_PAGE_SIZE);
}

static void expect_state(const char *what, const State *expected)
{
    static State now;

    keep(&now);
    host_expect(what, memcmp(&now.regs, &expected->regs, sizeof(now.regs)) == 0);
    host_expect(what, memcmp(&now.x87, &expected->x87, sizeof(now.x87)) == 0);
    host_expect(what, memcmp(now.page, expected->page, sizeof(now.page)) == 0);
}

/* The page is as ever, by all that the engine knows, and the host's own access to it faults. */
static bool run_without_page(int left_of_it)
{
    volatile bool came_back = false;

    (void) mprotect(&memory[GOING_AT], ENGINE_PAGE_SIZE, left_of_it);
    if (sigsetjmp(outside, 1) == 0) {
        (void) engine->run(processor, NULL, &regs, 2, &event);
        came_back = true;
    }
    (void) mprotect(&memory[GOING_AT], ENGINE_PAGE_SIZE, PROT_READ | PROT_WRITE);

    return !came_back;
}

static void test_access_left(size_t number, int left_of_it, engine_page_t told)
{
    static State start;
    static State after;
    const char *what = accesses[number].what;

    begin_access(number);
    host_expect(what, engine->run(processor, NULL, &regs, 1, &event) == EngineRan);
    keep(&start);
    begin_access(number);
    host_expect(what, engine->run(processor, NULL, &regs, 2, &event) == EngineRan);
    keep(&after);

    begin_access(number);
    host_expect("its access faults in the host", run_without_page(left_of_it));
    memset(&regs, 0xA5, sizeof(regs));
    engine->left(processor, &regs);
    expect_state(what, &start);
    host_expect(what, engine->run(processor, NULL, &regs, 1, &event) == EngineRan);
    expect_state("begun again it does the same", &after);

    /* Once the engine hears of it, the fault is the guest's. */
    begin_access(number);
    going = told;
    engine->changed(processor, GOING_AT, ENGINE_PAGE_SIZE);
    host_expect(what, engine->run(processor, NULL, &regs, 2, &event) == EngineFaulted);
    host_expect_u32(what, event.vector, PAGE_FAULT);
    expect_state("with nothing done", &start);
    going = EnginePageWrite;
    engine->changed(processor, GOING_AT, ENGINE_PAGE_SIZE);
}

static void test_left(void)
{
    struct sigaction action = {.sa_handler = leave_run};
    struct sigaction before;

    make_x87();
    sigaction(SIGSEGV, &action, &before);
    for (size_t number = 0; number < sizeof(accesses) / sizeof(accesses[0]); number++) {
        test_access_left(number, PROT_NONE, EnginePageNone);
        if (accesses[number].stores) {
            test_access_left(number, PROT_READ, EnginePageRead);
        }
    }
    sigaction(SIGSEGV, &before, NULL);
}

void test_engine_flat(void)
{
    engine = &tiny386_engine;
    memory = mmap(NULL, MEMORY_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    host_expect("the guest's memory", memory != MAP_FAILED);
    system_entries[3] = FLAT_CODE;
    system_entries[4] = FLAT_DATA;
    system_entries[6] = (CpuDescriptor) {(BLOCK_AT << 16) | (BLOCK_SIZE - 1U), 0x0040F200U};
    system_entries[8] = (CpuDescriptor) {0x040002FFU, 0x0000F300U};
    system_entries[SYSTEM_ENTRIES] = FLAT_DATA;
    processor = engine->make(&(EngineHost) {memory, page, NULL});
    host_expect("a processor", processor != NULL);
    engine->system(processor, system_entries, SYSTEM_ENTRIES);
    test_segments();
    test_left();
    engine->end(processor);
    munmap(memory, MEMORY_SIZE);
}
