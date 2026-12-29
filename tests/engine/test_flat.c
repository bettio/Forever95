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

/* Each reads or writes the page that goes, at GOING_AT or on the stack there. */
static const struct
{
    const char *what;
    uint8_t code[8];
} accesses[] = {
    {"a load", {0xA1, 0x10, 0x30, 0x00, 0x00}},
    {"a store", {0xA3, 0x10, 0x30, 0x00, 0x00}},
    {"a load of a byte into a word", {0x0F, 0xB6, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"an addition to memory", {0x01, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"an addition from memory", {0x03, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"an increment", {0xFF, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"a shift", {0xD1, 0x25, 0x10, 0x30, 0x00, 0x00}},
    {"an exchange", {0x87, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"a compare and exchange", {0x0F, 0xB1, 0x0D, 0x10, 0x30, 0x00, 0x00}},
    {"a multiplication", {0xF7, 0x25, 0x10, 0x30, 0x00, 0x00}},
    {"a push", {0x50}},
    {"a push of 16 bits", {0x66, 0x50}},
    {"a push of the flags", {0x9C}},
    {"a push of a segment", {0x1E}},
    {"a push of all", {0x60}},
    {"a push from memory", {0xFF, 0x35, 0x10, 0x30, 0x00, 0x00}},
    {"a pop", {0x58}},
    {"a pop of the flags", {0x9D}},
    {"a pop of all", {0x61}},
    {"a pop into memory", {0x8F, 0x05, 0x10, 0x30, 0x00, 0x00}},
    {"a call", {0xE8, 0x00, 0x00, 0x00, 0x00}},
    {"a call through a register", {0xFF, 0xD0}},
    {"a far call", {0x9A, 0x00, 0x10, 0x00, 0x00, USER_CODE, 0x00}},
    {"a return", {0xC3}},
    {"an ENTER", {0xC8, 0x08, 0x00, 0x00}},
    {"a LEAVE", {0xC9}},
    {"a string store", {0xAA}},
    {"a string load", {0xAC}},
    {"a string copy", {0xA5}},
    {"a jump through memory", {0xFF, 0x25, 0x10, 0x30, 0x00, 0x00}},
};

static void begin_access(size_t number)
{
    begin(accesses[number].code, sizeof(accesses[number].code));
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
}

static bool is_same(const GuestRegs *left, const GuestRegs *right)
{
    return memcmp(left, right, sizeof(*left)) == 0;
}

/* The page is there, by all that the engine knows, and the host's own access to it faults. */
static bool run_without_page(void)
{
    volatile bool came_back = false;

    (void) mprotect(&memory[GOING_AT], ENGINE_PAGE_SIZE, PROT_NONE);
    if (sigsetjmp(outside, 1) == 0) {
        (void) engine->run(processor, NULL, &regs, 1, &event);
        came_back = true;
    }
    (void) mprotect(&memory[GOING_AT], ENGINE_PAGE_SIZE, PROT_READ | PROT_WRITE);

    return !came_back;
}

static void test_left(void)
{
    static uint8_t page_after[ENGINE_PAGE_SIZE];
    struct sigaction action = {.sa_handler = leave_run};
    struct sigaction before;

    sigaction(SIGSEGV, &action, &before);
    for (size_t number = 0; number < sizeof(accesses) / sizeof(accesses[0]); number++) {
        const char *what = accesses[number].what;
        GuestRegs start;
        GuestRegs after;
        GuestRegs left;

        begin_access(number);
        start = regs;
        host_expect(what, engine->run(processor, NULL, &regs, 1, &event) == EngineRan);
        after = regs;
        memcpy(page_after, &memory[GOING_AT], ENGINE_PAGE_SIZE);

        begin_access(number);
        host_expect("its access faults in the host", run_without_page());
        memset(&left, 0xA5, sizeof(left));
        engine->left(processor, &left);
        host_expect(what, is_same(&left, &start));

        regs = left;
        host_expect(what, engine->run(processor, NULL, &regs, 1, &event) == EngineRan);
        host_expect("begun again it does the same", is_same(&regs, &after));
        host_expect("in memory too", memcmp(page_after, &memory[GOING_AT], ENGINE_PAGE_SIZE) == 0);

        /* Once the engine hears of it, the fault is the guest's. */
        begin_access(number);
        going = EnginePageNone;
        engine->changed(processor, GOING_AT, ENGINE_PAGE_SIZE);
        host_expect(what, engine->run(processor, NULL, &regs, 1, &event) == EngineFaulted);
        host_expect_u32(what, event.vector, PAGE_FAULT);
        host_expect("with nothing done", is_same(&regs, &start));
        going = EnginePageWrite;
        engine->changed(processor, GOING_AT, ENGINE_PAGE_SIZE);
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
