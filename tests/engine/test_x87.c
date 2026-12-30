/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The x87's state in memory, held to this machine's own processor: programs of
 * a few instructions, drawn at random but always the same ones, that fill,
 * exchange and empty registers, turn the stack, and store all of it in each of
 * the ways that there are. The control word, the top, the tags and every
 * register that is not empty have to be the same from both.
 *
 * No program takes from an empty register or fills a full one, for an engine
 * says nothing of that yet; numbers are a double's, which is what it computes
 * in. Nor is it asked where the last instruction was, or for what exceptions
 * the status word would say there were.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "engine.h"
#include "engine_test.h"
#include "host_test.h"
#include "native.h"
#include "segments.h"

#define PROGRAMS 4000U
#define STEPS_MOST 14U
#define CODE_MOST 512U
#define SEED 0x2545F491U

#define CODE CPU_SELECTOR(20)
#define DATA CPU_SELECTOR(21)
/* Where a program finds its numbers and leaves its states, by their offsets. */
#define NUMBERS_AT 0x00012000U
#define NUMBERS 16U
#define STATES_AT 0x00013000U
#define STATE_SPACE 0x80U
#define STATES_MOST 8U
#define STACK_TOP 0x00020000U

#define GENERAL_PROTECTION 13U
#define REGISTERS 8U
#define REGISTER_SIZE 10U
#define EMPTY 3U
#define TOP_MASK 0x3800U

typedef enum
{
    StateSaved,
    StateSaved16,
    StateEnvironment,
    StateEnvironment16
} state_kind_t;

static const uint32_t environment_size[] = {28, 14, 28, 14};
static const bool has_registers[] = {true, true, false, false};
/* FNSAVE and FNSTENV with a 32-bit address, and the same for operands of 16 bits. */
static const uint8_t store_codes[][3] = {
    {0xDD, 0x35}, {0x66, 0xDD, 0x35}, {0xD9, 0x35}, {0x66, 0xD9, 0x35}};
static const uint8_t load_codes[][3] = {
    {0xDD, 0x25}, {0x66, 0xDD, 0x25}, {0xD9, 0x25}, {0x66, 0xD9, 0x25}};
static const uint32_t code_sizes[] = {2, 3, 2, 3};

/* Which registers have a number, by their own numbers, and which of them is the top. */
typedef struct
{
    bool full[REGISTERS];
    uint32_t top;
} Stack;

/* A program as it is drawn, with what its stack will be then and was at each state it stored. */
typedef struct
{
    uint8_t code[CODE_MOST];
    uint32_t size;
    state_kind_t states[STATES_MOST];
    Stack stacks[STATES_MOST];
    uint32_t states_len;
    Stack stack;
} Program;

static uint32_t random_state;
static uint8_t engine_memory[NATIVE_SIZE];
static CpuDescriptor table[CPU_SELECTORS];

static uint32_t draw(uint32_t below)
{
    random_state ^= random_state << 13;
    random_state ^= random_state >> 17;
    random_state ^= random_state << 5;

    return random_state % below;
}

static void add(Program *program, const uint8_t *bytes, uint32_t size)
{
    memcpy(&program->code[program->size], bytes, size);
    program->size += size;
}

static void add_pair(Program *program, uint32_t first, uint32_t second)
{
    add(program, (const uint8_t[]) {(uint8_t) first, (uint8_t) second}, 2);
}

static void add_address(Program *program, const uint8_t *code, uint32_t size, uint32_t address)
{
    add(program, code, size);
    add(program, (const uint8_t *) &address, sizeof(address));
}

static bool *at(Program *program, uint32_t place)
{
    return &program->stack.full[(program->stack.top + place) % REGISTERS];
}

static uint32_t state_place(uint32_t number)
{
    return STATES_AT + number * STATE_SPACE;
}

/* A double's, until an FNINIT or an FNSAVE. */
static void set_precision(Program *program)
{
    static const uint8_t fldcw[] = {0xD9, 0x2D};

    add_address(program, fldcw, sizeof(fldcw), NUMBERS_AT + 4U * NUMBERS * 8U);
}

static void turn(Program *program, uint32_t places)
{
    program->stack.top = (program->stack.top + places) % REGISTERS;
}

/* The state goes on from memory, the last one or one from before. */
static void load(Program *program)
{
    uint32_t number = draw(2) == 0 ? program->states_len - 1U : draw(program->states_len);
    state_kind_t kind = program->states[number];

    add_address(program, load_codes[kind], code_sizes[kind], state_place(number));
    program->stack = program->stacks[number];
}

static void store(Program *program)
{
    state_kind_t kind = (state_kind_t) draw(4);

    if (program->states_len == STATES_MOST) {
        return;
    }
    add_address(program, store_codes[kind], code_sizes[kind], state_place(program->states_len));
    program->states[program->states_len] = kind;
    program->stacks[program->states_len++] = program->stack;
    if (has_registers[kind]) {
        program->stack = (Stack) {0};
        set_precision(program);
    }
    if (draw(2) == 0) {
        load(program);
    }
}

static void push(Program *program)
{
    static const uint8_t loads[][2] = {
        {0xD9, 0x05}, /* fld dword */
        {0xDD, 0x05}, /* fld qword */
        {0xDB, 0x05}, /* fild dword */
        {0xDF, 0x2D}, /* fild qword */
    };
    uint32_t what = draw(6);

    if (*at(program, REGISTERS - 1U)) {
        return;
    }
    if (what < 4) {
        add_address(program, loads[what], 2, NUMBERS_AT + what * NUMBERS * 8U + draw(NUMBERS) * 8U);
    } else {
        add_pair(program, 0xD9, what == 4 ? 0xE8 : 0xEE); /* fld1, fldz */
    }
    turn(program, REGISTERS - 1U);
    *at(program, 0) = true;
}

/* What needs the top and one more, @p other, to have a number each. */
static void with_two(Program *program, uint32_t other)
{
    static const uint8_t codes[][2] = {
        {0xD9, 0xC8}, /* fxch */
        {0xD8, 0xC0}, /* fadd st, st(i) */
        {0xDC, 0xC8}, /* fmul st(i), st */
        {0xD8, 0xE0}, /* fsub st, st(i) */
        {0xDE, 0xC0}, /* faddp st(i), st */
        {0xDD, 0xD8}, /* fstp st(i) */
        {0xDF, 0xC0}, /* ffreep st(i) */
    };
    uint32_t what = draw(7);

    add_pair(program, codes[what][0], codes[what][1] + other);
    if (what == 6) {
        *at(program, other) = false;
    }
    if (what >= 4) {
        *at(program, 0) = false;
        turn(program, 1);
    }
}

static void step(Program *program)
{
    uint32_t other = draw(REGISTERS - 1U) + 1U;

    switch (draw(8)) {
    case 0:
    case 1:
    case 2:
        push(program);
        return;
    case 3:
    case 4:
        if (*at(program, 0) && *at(program, other)) {
            with_two(program, other);
        }
        return;
    case 5:
        add_pair(program, 0xDD, 0xC0 + other); /* ffree st(i) */
        *at(program, other) = false;
        return;
    case 6:
        if (draw(2) == 0) {
            add_pair(program, 0xD9, 0xF7); /* fincstp */
            turn(program, 1);
        } else if (*at(program, 0)) {
            add_pair(program, 0xD9, draw(2) == 0 ? 0xE0 : 0xE1); /* fchs, fabs */
        }
        return;
    default:
        store(program);
        return;
    }
}

static void draw_program(Program *program)
{
    memset(program, 0, sizeof(*program));
    add_pair(program, 0xDB, 0xE3); /* fninit */
    set_precision(program);
    for (uint32_t number = 0; number < STEPS_MOST; number++) {
        step(program);
    }
    store(program);
    add(program, (const uint8_t[]) {0xF4}, 1);
}

/* Four tables of numbers, one for each kind of load, and a control word of a double's precision. */
static void put_numbers(uint8_t *memory)
{
    static const double numbers[NUMBERS] = {0.0,   -0.0,    1.5,   -2.25,    1e10,     -1e-10,
                                            3.0,   0.1,     -7e20, 1.0 / 3,  INFINITY, 1e100,
                                            -1e99, 0x1p-20, NAN,   -INFINITY};
    /*
     * Each bit that is nobody's the other way round than it reads, 0279h; and
     * two exceptions let through that no program here comes to, for FNSTENV
     * stops them all.
     */
    uint16_t control = 0xA2B9U;

    for (uint32_t number = 0; number < NUMBERS; number++) {
        float narrow = (float) (number == 11 || number == 12 ? 2.0 : numbers[number]);
        int32_t whole = (int32_t) (number * 0x01234567U) * (number % 2U == 0 ? 1 : -1);
        int64_t wide = (int64_t) whole * 0x10001;

        memcpy(&memory[NUMBERS_AT + number * 8U], &narrow, sizeof(narrow));
        memcpy(&memory[NUMBERS_AT + (NUMBERS + number) * 8U], &numbers[number], sizeof(double));
        memcpy(&memory[NUMBERS_AT + (2U * NUMBERS + number) * 8U], &whole, sizeof(whole));
        memcpy(&memory[NUMBERS_AT + (3U * NUMBERS + number) * 8U], &wide, sizeof(wide));
    }
    memcpy(&memory[NUMBERS_AT + 4U * NUMBERS * 8U], &control, sizeof(control));
}

/* A dword or a word of an environment, as wide as it was stored. */
static uint32_t environment_at(const uint8_t *state, state_kind_t kind, uint32_t number)
{
    uint32_t width = environment_size[kind] / 7U;
    uint32_t value = 0;

    memcpy(&value, &state[number * width], width);

    return value;
}

static bool is_same(const uint8_t *native, const uint8_t *ours, state_kind_t kind)
{
    uint32_t tags = environment_at(native, kind, 2);
    uint32_t top = environment_at(native, kind, 1) >> 11 & 7U;
    uint32_t high = environment_size[kind] == 28 ? 0xFFFF0000U : 0;

    if (environment_at(native, kind, 0) != environment_at(ours, kind, 0) ||
        ((environment_at(native, kind, 1) ^ environment_at(ours, kind, 1)) & (high | TOP_MASK)) !=
            0 ||
        tags != environment_at(ours, kind, 2) ||
        ((environment_at(native, kind, 6) ^ environment_at(ours, kind, 6)) & high) != 0) {
        return false;
    }
    for (uint32_t place = 0; has_registers[kind] && place < REGISTERS; place++) {
        uint32_t offset = environment_size[kind] + place * REGISTER_SIZE;

        if ((tags >> (2U * ((top + place) % REGISTERS)) & 3U) != EMPTY &&
            memcmp(&native[offset], &ours[offset], REGISTER_SIZE) != 0) {
            return false;
        }
    }

    return true;
}

static void print_bytes(const char *what, const uint8_t *bytes, uint32_t size)
{
    printf("  %s", what);
    for (uint32_t place = 0; place < size; place++) {
        printf(" %02X", bytes[place]);
    }
    printf("\n");
}

static engine_page_t page(void *context, uint32_t linear, uint8_t **place_out)
{
    uint32_t place = linear - NATIVE_BASE;

    (void) context;
    if (place >= NATIVE_SIZE) {
        return EnginePageNone;
    }
    *place_out = &engine_memory[place];

    return EnginePageWrite;
}

/* A host's own look at the state, and what it gives back, against what the guest stores. */
static void test_given_and_taken(EngineProcessor *processor)
{
    static const uint8_t code[] = {
        0xD9, 0xE8,                         /* fld1 */
        0xD9, 0xEE,                         /* fldz */
        0xDB, 0x05, 0x10, 0x21, 0x01, 0x00, /* fild dword [12110h] */
        0xF4,                               /* hlt */
        0xDD, 0x35, 0x00, 0x30, 0x01, 0x00, /* fnsave [13000h] */
        0xF4,
    };
    GuestRegs regs = {.esp = STACK_TOP, .cs = CODE, .ss = DATA, .ds = DATA, .es = DATA};
    const uint8_t *stored = &engine_memory[STATES_AT];
    EngineX87 state;
    EngineX87 again;
    CpuEvent event;

    tiny386_engine.x87_give(processor, &state);
    host_expect_u32("a new one's control word", environment_at(state.bytes, StateSaved, 0),
                    0xFFFF037FU);
    host_expect_u32("and its tags", environment_at(state.bytes, StateSaved, 2), 0xFFFFFFFFU);

    put_numbers(engine_memory);
    memcpy(engine_memory, code, sizeof(code));
    (void) tiny386_engine.run(processor, table, &regs, 100, &event);
    host_expect_u32("the first HLT", regs.eip, 10);
    tiny386_engine.x87_give(processor, &state);
    host_expect_u32("three are in use: a number, a zero and a number",
                    environment_at(state.bytes, StateSaved, 2), 0xFFFF13FFU);
    tiny386_engine.x87_give(processor, &again);
    host_expect("to look changes nothing", memcmp(&state, &again, sizeof(state)) == 0);

    regs.eip++;
    (void) tiny386_engine.run(processor, table, &regs, 100, &event);
    host_expect_u32("the second HLT", regs.eip, 17);
    host_expect("the guest stores what its host was given",
                memcmp(stored, state.bytes, sizeof(state)) == 0);
    tiny386_engine.x87_give(processor, &again);
    host_expect_u32("and has none left", environment_at(again.bytes, StateSaved, 2), 0xFFFFFFFFU);

    tiny386_engine.x87_take(processor, &state);
    memset(&engine_memory[STATES_AT], 0, sizeof(state));
    regs.eip = 11;
    (void) tiny386_engine.run(processor, table, &regs, 100, &event);
    host_expect("what its host gives back it stores as well",
                memcmp(stored, state.bytes, sizeof(state)) == 0);
}

void test_engine_x87(void)
{
    uint8_t *native_memory = native_start();
    EngineProcessor *processor;
    uint32_t wrong = 0;
    uint32_t compared = 0;

    table[CPU_SELECTOR_INDEX(CODE)] =
        cpu_descriptor(NATIVE_BASE, NATIVE_CODE_SIZE - 1U, CpuSegmentCode32);
    table[CPU_SELECTOR_INDEX(DATA)] =
        cpu_descriptor(NATIVE_BASE, NATIVE_SIZE - 1U, CpuSegmentData32);
    processor = tiny386_engine.make(&(EngineHost) {.base = engine_memory, .page = page});
    host_expect("a processor", processor != NULL);
    test_given_and_taken(processor);
    if (native_memory == NULL) {
        printf("not held to this machine's own: it cannot run such code\n");
        tiny386_engine.end(processor);
        return;
    }
    host_expect("the programs' segments",
                native_segment(CPU_SELECTOR_INDEX(CODE), table[CPU_SELECTOR_INDEX(CODE)]) &&
                    native_segment(CPU_SELECTOR_INDEX(DATA), table[CPU_SELECTOR_INDEX(DATA)]));
    random_state = SEED;
    put_numbers(native_memory);
    for (uint32_t number = 0; number < PROGRAMS; number++) {
        static Program program;
        GuestRegs native = {.esp = STACK_TOP, .cs = CODE, .ss = DATA, .ds = DATA, .es = DATA};
        GuestRegs ours = native;
        CpuEvent native_event;
        CpuEvent event;

        draw_program(&program);
        memset(&native_memory[STATES_AT], 0, STATES_MOST * STATE_SPACE);
        memset(&engine_memory[STATES_AT], 0, STATES_MOST * STATE_SPACE);
        memcpy(native_memory, program.code, program.size);
        memcpy(engine_memory, program.code, program.size);
        native_run(&native, &native_event);
        (void) tiny386_engine.run(processor, table, &ours, CODE_MOST, &event);

        bool same = native_event.vector == GENERAL_PROTECTION &&
                    event.vector == GENERAL_PROTECTION && native.eip == ours.eip;

        for (uint32_t state = 0; same && state < program.states_len; state++) {
            const uint8_t *of_native = &native_memory[state_place(state)];
            const uint8_t *of_ours = &engine_memory[state_place(state)];
            state_kind_t kind = program.states[state];

            same = is_same(of_native, of_ours, kind);
            compared++;
            if (!same && wrong < 3) {
                printf("program %u, state %u of kind %d\n", number, state, (int) kind);
                print_bytes("this PC", of_native, environment_size[kind] + 80U);
                print_bytes("the engine", of_ours, environment_size[kind] + 80U);
            }
        }
        if (!same) {
            if (wrong < 3) {
                print_bytes("the program", program.code, program.size);
            }
            wrong++;
        }
    }
    native_end();
    tiny386_engine.end(processor);
    host_expect_u32("programs whose x87 is stored otherwise than by this processor", wrong, 0);
    host_expect("states enough", compared > PROGRAMS);
}
