/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Tiny386's processor in real mode: a few small programs, each to its HLT, so
 * that a tree without the results recorded from a real 386 still runs it.
 * Arithmetic and a loop, a string copied, a divide error that its handler
 * takes, and the x87. Then a divide error that nobody can take, and at
 * privilege 3 what a program may not do or the processor does not know, memory
 * that a host keeps in place of page tables, and the way to a system inside the
 * guest and back.
 */
#include <string.h>
#include <stdint.h>

#include "engine_test.h"
#include "host_test.h"
#include "i386.h"

#define MEMORY_SIZE 0x110000U
#define CODE_SEGMENT 0x0100U
#define CODE_AT (CODE_SEGMENT << 4)
#define STACK_TOP 0x0800U
#define HALT 0xF4U
#define STEPS_MOST 1000

/* Tiny386's order of the registers. */
typedef enum
{
    RegisterAx,
    RegisterCx,
    RegisterDx,
    RegisterBx,
    RegisterSp
} register_index_t;
#define SEGMENT_CS 1
#define SEGMENT_DS 3

static uint8_t memory[MEMORY_SIZE];

/* What @p code leaves in the registers once it has come to a HLT. */
static CPUI386_State run_to_halt(const uint8_t *code, uint32_t size)
{
    CPUI386 *cpu = cpui386_new(3, (char *) memory, MEMORY_SIZE, NULL);
    CPUI386_State state = {.flags = 2, .cr0 = 0x10, .idt_limit = 0x3FF};

    memset(memory, 0, sizeof(memory));
    memcpy(&memory[CODE_AT], code, size);
    /* INT 0's handler, behind the program: a mark in DX, then a HLT. */
    memcpy(&memory[CODE_AT + 0x200U], "\xBA\xDE\xC0\xF4", 4);
    memcpy(memory, "\x00\x02\x00\x01", 4);
    state.gpr[RegisterSp] = STACK_TOP;
    cpui386_enable_fpu(cpu);
    cpui386_set_state(cpu, &state);
    for (int segment = 0; segment < 6; segment++) {
        cpui386_load_seg(cpu, segment, CODE_SEGMENT);
    }
    for (int step = 0; step < STEPS_MOST; step++) {
        cpui386_step(cpu, 1);
        cpui386_get_state(cpu, &state);
        if (memory[(state.seg[SEGMENT_CS] << 4) + state.ip] == HALT) {
            cpui386_delete(cpu);
            return state;
        }
    }
    host_expect("a program that comes to its HLT", false);
    cpui386_delete(cpu);

    return state;
}

static void test_arithmetic(void)
{
    static const uint8_t code[] = {
        0xB9, 0x0A, 0x00, /* mov cx, 10 */
        0x31, 0xC0,       /* xor ax, ax */
        0x01, 0xC8,       /* add ax, cx */
        0xE2, 0xFC,       /* loop back to the add */
        0x89, 0xC3,       /* mov bx, ax */
        0xF7, 0xDB,       /* neg bx */
        HALT,
    };
    CPUI386_State state = run_to_halt(code, sizeof(code));

    host_expect_u32("the sum of 1 to 10", state.gpr[RegisterAx], 55);
    host_expect_u32("the count run down", state.gpr[RegisterCx], 0);
    host_expect_u32("its negative", state.gpr[RegisterBx], 0xFFC9U);
    host_expect_u32("the carry and the sign it leaves", state.flags & 0x81U, 0x81U);
}

static void test_string(void)
{
    static const uint8_t code[] = {
        0xBE, 0x0C, 0x00, /* mov si, the text below */
        0xBF, 0x00, 0x03, /* mov di, 300h */
        0xB9, 0x05, 0x00, /* mov cx, 5 */
        0xF3, 0xA4,       /* rep movsb */
        HALT, 'h',  'e',  'l', 'l', 'o',
    };

    run_to_halt(code, sizeof(code));
    host_expect("a string copied", memcmp(&memory[CODE_AT + 0x300U], "hello", 6) == 0);
}

static void test_divide_error(void)
{
    static const uint8_t code[] = {
        0xB3, 0x00, /* mov bl, 0 */
        0xF6, 0xF3, /* div bl */
        HALT,
    };
    CPUI386_State state = run_to_halt(code, sizeof(code));

    host_expect_u32("the handler's mark", state.gpr[RegisterDx], 0xC0DEU);
    host_expect_u32("three words on the stack", state.gpr[RegisterSp], STACK_TOP - 6U);
    host_expect_u32("the divide's own address", memory[CODE_AT + STACK_TOP - 6U], 2);
}

static void test_x87(void)
{
    static const uint8_t code[] = {
        0xD9, 0xE8,             /* fld1 */
        0xDE, 0x06, 0x0D, 0x00, /* fiadd word [the 6 below] */
        0xD9, 0xFA,             /* fsqrt */
        0xDF, 0x1E, 0x00, 0x03, /* fistp word [300h] */
        HALT, 6,    0,
    };

    run_to_halt(code, sizeof(code));
    host_expect_u32("the square root of 7, to the nearest", memory[CODE_AT + 0x300U], 3);
}

/* What stops @p code, flat and at privilege 3, with no gate for any interrupt: vector and error
 * code. */
static uint32_t stopped_by(int generation, const uint8_t *code, uint32_t size)
{
    CPUI386 *cpu = cpui386_new(generation, (char *) memory, MEMORY_SIZE, NULL);
    CPUI386_State state = {.seg = {[SEGMENT_CS] = 3}, .ip = CODE_AT, .flags = 2, .cr0 = 1};
    uint32_t fault;

    memset(&memory[CODE_AT], HALT, 32);
    memcpy(&memory[CODE_AT], code, size);
    cpui386_set_state(cpu, &state);
    host_expect("a fault", !cpui386_exec(cpu, STEPS_MOST));
    cpui386_get_state(cpu, &state);
    fault = ((uint32_t) cpui386_get_excno(cpu) << 16) |
            (cpui386_get_excno(cpu) == 13 ? cpui386_get_excerr(cpu) : 0);
    host_expect_u32("at the last instruction", state.ip, CODE_AT + size - 1U);
    cpui386_delete(cpu);

    return fault;
}

/* An INT is refused at its gate, whichever way it is written, and named by it. */
static void test_gates(void)
{
    static const uint8_t int3[] = {0xF8, 0xCC};
    static const uint8_t into_without[] = {0x31, 0xC0, 0xCE, HALT};
    static const uint8_t into[] = {0xB0, 0x7F, 0xFE, 0xC0, 0xCE};

    host_expect_u32("INT 3", stopped_by(4, int3, sizeof(int3)), 0x000D001AU);
    host_expect_u32("INTO with nothing over", stopped_by(4, into_without, sizeof(into_without)),
                    0x000D0000U);
    host_expect_u32("INTO", stopped_by(4, into, sizeof(into)), 0x000D0022U);
}

/* Each on every processor that came before it. */
static void test_later_instructions(void)
{
    static const struct
    {
        const char *what;
        int since;
        uint8_t code[4];
        uint32_t size;
    } later[] = {
        {"BSWAP", 4, {0x0F, 0xC8}, 2},
        {"XADD", 4, {0x0F, 0xC0, 0xC0}, 3},
        {"CPUID", 5, {0x0F, 0xA2}, 2},
        {"RDTSC", 5, {0x0F, 0x31}, 2},
        {"CMOV over memory that is not there", 6, {0x0F, 0x44, 0x05}, 3},
    };

    for (size_t at = 0; at < sizeof(later) / sizeof(later[0]); at++) {
        for (int generation = 3; generation < later[at].since; generation++) {
            CPUI386 *cpu = cpui386_new(generation, (char *) memory, MEMORY_SIZE, NULL);
            CPUI386_State state = {.seg = {[SEGMENT_CS] = 3}, .ip = CODE_AT, .flags = 2, .cr0 = 1};

            memset(&memory[CODE_AT], HALT, 32);
            memcpy(&memory[CODE_AT], later[at].code, later[at].size);
            cpui386_set_state(cpu, &state);
            cpui386_exec(cpu, 1);
            host_expect_u32(later[at].what, (uint32_t) cpui386_get_excno(cpu), 6);
            cpui386_delete(cpu);
        }
    }
}

/* The guest's page at HOST_LINEAR is the memory's first; what may be done with it is the host's. */
#define HOST_LINEAR 0x40000000U

typedef struct
{
    int rights;
    uint32_t asked;
} HostPage;

static int host_page(void *host, uint32_t linear, uint32_t *at_out)
{
    HostPage *page = host;

    page->asked++;
    *at_out = 0;

    return linear == HOST_LINEAR ? page->rights : 0;
}

/* Asked for once, and again when the host has said that it has changed. */
static void test_memory_of_a_host(void)
{
    static const uint8_t code[] = {
        0xA1, 0x00, 0x03, 0x00, 0x00, /* mov eax, [300h] */
        0xA3, 0x04, 0x03, 0x00, 0x00, /* mov [304h], eax */
        HALT,
    };
    /* Null, then code and data of a page from HOST_LINEAR on, for privilege 3. */
    static uint32_t table[] = {0, 0, 0x00000FFFU, 0x4040FB00U, 0x00000FFFU, 0x4040F300U};
    CPU_CB *calls;
    CPUI386 *cpu = cpui386_new(4, (char *) memory, MEMORY_SIZE, &calls);
    CPUI386_State state = {.flags = 2, .cr0 = 0x80000001U};
    HostPage page = {.rights = 1};

    memset(memory, 0x5A, 0x1000U);
    memcpy(memory, code, sizeof(code));
    memset(&memory[0x304], 0, 4);
    calls->host = &page;
    calls->page = host_page;
    calls->tables[1] = table;
    calls->table_limits[1] = sizeof(table) - 9U;
    cpui386_set_state(cpu, &state);
    host_expect("no DS past the table's end", !cpui386_load_seg(cpu, SEGMENT_DS, 0x17));
    calls->table_limits[1] = sizeof(table) - 1U;
    host_expect("a CS from the host's table", cpui386_load_seg(cpu, SEGMENT_CS, 0x0F));
    host_expect("a DS from it", cpui386_load_seg(cpu, SEGMENT_DS, 0x17));

    host_expect("a store into a page to read", !cpui386_exec(cpu, STEPS_MOST));
    cpui386_get_state(cpu, &state);
    host_expect_u32("is a page fault", (uint32_t) cpui386_get_excno(cpu), 14);
    host_expect_u32("of a program's write", cpui386_get_excerr(cpu), 7);
    host_expect_u32("where it wrote", state.cr2, HOST_LINEAR + 0x304U);
    host_expect_u32("at the store", state.ip, 5);
    host_expect_u32("behind the load", state.gpr[RegisterAx], 0x5A5A5A5AU);
    host_expect_u32("a page is asked for once", page.asked, 1);

    page.rights = 3;
    cpui386_forget(cpu, HOST_LINEAR + 0xFFFU, 1);
    host_expect("once it can be written, the HLT", !cpui386_exec(cpu, STEPS_MOST));
    host_expect_u32("which a program may not", (uint32_t) cpui386_get_excno(cpu), 13);
    host_expect_u32("the page is asked for again", page.asked, 2);
    host_expect("the store has come through", memcmp(&memory[0x304], "ZZZZ", 4) == 0);

    page.rights = 0;
    cpui386_forget(cpu, HOST_LINEAR, 0x1000U);
    host_expect("code that is gone", !cpui386_exec(cpu, 1));
    host_expect_u32("cannot be read on", (uint32_t) cpui386_get_excno(cpu), 14);
    cpui386_delete(cpu);
}

/* The same mark in a table that is the guest's own memory. */
static void test_accessed(void)
{
    static const uint8_t code[] = {0x8E, 0xD8, HALT}; /* mov ds, eax; hlt */
    static const uint8_t data[8] = {0xFF, 0xFF, 0x00, 0x00, 0x00, 0x92, 0x00, 0x00};
    CPUI386 *cpu = cpui386_new(4, (char *) memory, MEMORY_SIZE, NULL);
    CPUI386_State state = {
        .ip = CODE_AT, .flags = 2, .cr0 = 1, .gdt_base = 0x2000U, .gdt_limit = 0x0F};

    memcpy(&memory[CODE_AT], code, sizeof(code));
    memcpy(&memory[0x2008], data, sizeof(data));
    state.gpr[RegisterAx] = 8;
    cpui386_set_state(cpu, &state);
    cpui386_step(cpu, 1);
    host_expect_u32("a segment of the guest's own table", memory[0x200D], 0x93);
    cpui386_delete(cpu);
}

/* Where the system of test_inner_privilege() has what is its own. */
#define SYSTEM_GDT 0x2000U
#define SYSTEM_IDT 0x2800U
#define SYSTEM_TASK 0x3000U
#define SYSTEM_STACK 0x8000U
#define SYSTEM_CODE 0x1800U
#define SEGMENT_SS 2
#define SEGMENT_TASK 7
#define FLAG_IOPL 0x3000U
#define FLAG_VIRTUAL_8086 0x20000U

static void put(uint32_t at, uint32_t low, uint32_t high)
{
    memcpy(&memory[at], &low, sizeof(low));
    memcpy(&memory[at + 4U], &high, sizeof(high));
}

/*
 * A program that calls its own system, by an INT and through a call gate, with
 * the 386's kind of task state segment or the 286's: the inner stack is of the
 * inner privilege, and the way back has the program's own again. None of our
 * hosts has a system inside the guest, but the processor is whole.
 */
static void test_inner_privilege(void)
{
    static const uint8_t program[] = {
        0xCD, 0x40,                               /* int 40h */
        0x9A, 0x00, 0x00, 0x00, 0x00, 0x33, 0x00, /* call through the gate */
        HALT,
    };
    static const uint8_t handlers[] = {
        0x89, 0xE2, 0x43, 0xCF, /* mov edx, esp; inc ebx; iretd */
        0x89, 0xE1, 0x43, 0xCB, /* mov ecx, esp; inc ebx; retf */
    };

    for (uint32_t is_286 = 0; is_286 < 2; is_286++) {
        CPUI386 *cpu = cpui386_new(4, (char *) memory, MEMORY_SIZE, NULL);
        CPUI386_State state = {.seg = {[SEGMENT_CS] = 3},
                               .ip = CODE_AT,
                               .flags = 2,
                               .cr0 = 1,
                               .gdt_base = SYSTEM_GDT,
                               .gdt_limit = 0x37,
                               .idt_base = SYSTEM_IDT,
                               .idt_limit = 0x7FF};

        memset(memory, 0, 0x9000);
        memcpy(&memory[CODE_AT], program, sizeof(program));
        memcpy(&memory[SYSTEM_CODE], handlers, sizeof(handlers));
        put(SYSTEM_GDT + 0x08, 0x0000FFFFU, 0x00CF9B00U);
        put(SYSTEM_GDT + 0x10, 0x0000FFFFU, 0x00CF9300U);
        put(SYSTEM_GDT + 0x18, 0x0000FFFFU, 0x00CFFB00U);
        put(SYSTEM_GDT + 0x20, 0x0000FFFFU, 0x00CFF300U);
        put(SYSTEM_GDT + 0x28, (SYSTEM_TASK << 16) | 0x67U, is_286 != 0 ? 0x8100U : 0x8900U);
        put(SYSTEM_GDT + 0x30, (0x08U << 16) | (SYSTEM_CODE + 4U), 0xEC00U);
        put(SYSTEM_IDT + 0x40U * 8U, (0x08U << 16) | SYSTEM_CODE, 0xEE00U);
        if (is_286 != 0) {
            put(SYSTEM_TASK + 2U, SYSTEM_STACK | (0x10U << 16), 0);
        } else {
            put(SYSTEM_TASK + 4U, SYSTEM_STACK, 0x10);
        }
        state.gpr[RegisterSp] = 0x7000;
        cpui386_set_state(cpu, &state);
        host_expect("the program's segments", cpui386_load_seg(cpu, SEGMENT_TASK, 0x28) &&
                                                  cpui386_load_seg(cpu, SEGMENT_CS, 0x1B) &&
                                                  cpui386_load_seg(cpu, SEGMENT_SS, 0x23) &&
                                                  cpui386_load_seg(cpu, SEGMENT_DS, 0x23));
        host_expect("to its HLT", !cpui386_exec(cpu, STEPS_MOST));
        cpui386_get_state(cpu, &state);
        host_expect_u32("which is refused", (uint32_t) cpui386_get_excno(cpu), 13);
        host_expect_u32("where it is", state.ip, CODE_AT + 9U);
        host_expect_u32("both have answered", state.gpr[RegisterBx], 2);
        host_expect_u32("the INT on the system's stack", state.gpr[RegisterDx], SYSTEM_STACK - 20U);
        host_expect_u32("the call on it too", state.gpr[RegisterCx], SYSTEM_STACK - 16U);
        host_expect("and the program on its own", state.gpr[RegisterSp] == 0x7000 &&
                                                      state.seg[SEGMENT_SS] == 0x23 &&
                                                      state.seg[SEGMENT_CS] == 0x1B);

        /* The same INT from virtual-8086 mode, whose way in is another; a 386's task alone. */
        if (is_286 == 0) {
            state.flags = 2;
            cpui386_set_state(cpu, &state);
            host_expect("the task", cpui386_load_seg(cpu, SEGMENT_TASK, 0x28));
            state.flags = FLAG_VIRTUAL_8086 | FLAG_IOPL | 2U;
            state.ip = 0;
            cpui386_set_registers(cpu, &state);
            for (int segment = 0; segment < 6; segment++) {
                cpui386_load_seg(cpu, segment, CODE_SEGMENT);
            }
            host_expect("one instruction", cpui386_exec(cpu, 1));
            cpui386_get_state(cpu, &state);
            host_expect_u32("into the system", state.ip, SYSTEM_CODE);
            host_expect_u32("on its stack, the segments too", state.gpr[RegisterSp],
                            SYSTEM_STACK - 36U);
        }
        cpui386_delete(cpu);
    }
}

/* A real processor shuts down for it: the program stands still, and its host goes on. */
static void test_shutdown(void)
{
    static const uint8_t code[] = {
        0x31, 0xDB, /* xor ebx, ebx */
        0xF7, 0xF3, /* div ebx */
        HALT,
    };
    CPUI386 *cpu = cpui386_new(3, (char *) memory, MEMORY_SIZE, NULL);
    CPUI386_State state = {.ip = CODE_AT, .flags = 2, .cr0 = 1};

    memcpy(&memory[CODE_AT], code, sizeof(code));
    cpui386_set_state(cpu, &state);
    for (int step = 0; step < 5; step++) {
        cpui386_step(cpu, 1);
    }
    cpui386_get_state(cpu, &state);
    host_expect_u32("a divide error in protected mode, with no table of handlers", state.ip,
                    CODE_AT + 2U);
    host_expect("ends the processor's work", cpui386_halted(cpu));
    cpui386_delete(cpu);
}

void test_engine_tiny386(void)
{
    test_arithmetic();
    test_string();
    test_divide_error();
    test_x87();
    test_shutdown();
    test_gates();
    test_later_instructions();
    test_memory_of_a_host();
    test_accessed();
    test_inner_privilege();
}
