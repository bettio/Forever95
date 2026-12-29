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
 * privilege 3 what a program may not do or the processor does not know.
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
}
