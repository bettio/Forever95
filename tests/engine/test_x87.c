/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The x87's state in memory, held to this machine's own processor: programs of
 * a few instructions, drawn at random but always the same ones, that fill,
 * exchange and empty registers, compute, compare and round, take from what is
 * empty and fill what is full, turn the stack, and store all of it in each of the
 * ways that there are. The control word, the status word with what went wrong,
 * the tags, every register that is not empty and every number that was stored
 * have to be the same from both.
 *
 * Numbers are a double's, which is what an engine computes in, and none here goes
 * past a double's range: the x87 has more, and says so later. Nor is it asked
 * where the last instruction was, or which way a result was rounded (C1).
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

#define PROGRAMS 20000U
#define STEPS_MOST 14U
#define CODE_MOST 512U
#define SEED 0x2545F491U

#define CODE CPU_SELECTOR(20)
#define DATA CPU_SELECTOR(21)
/* Where a program finds its numbers and leaves its states, by their offsets. */
#define NUMBERS_AT 0x00012000U
#define NUMBERS 16U
/* The control word behind the first four tables of them, one for each way to round, and two tables
 * more. */
#define CONTROLS_AT (NUMBERS_AT + 4U * NUMBERS * 8U)
#define LONG_NUMBERS_AT (NUMBERS_AT + 0x400U)
#define DECIMALS_AT (NUMBERS_AT + 0x600U)
/* And those of the particular cases, eight bytes each. */
#define PARTICULARS_AT (NUMBERS_AT + 0x800U)
#define STATES_AT 0x00013000U
#define STATE_SPACE 0x80U
#define STATES_MOST 8U
/* And the numbers that it stores itself. */
#define STORED_AT 0x00014000U
#define STORED_SPACE 16U
#define STACK_TOP 0x00020000U

#define GENERAL_PROTECTION 13U
#define REGISTERS 8U
#define REGISTER_SIZE 10U
#define EMPTY 3U
#define EXCEPTIONS 0x7FU
/* All of the status word but for C1, which says which way a result was rounded. */
#define STATUS_MASK 0xFDFFU
#define STATUS_ALL 0xFFFFU
/* And without that it was rounded, for a number that an engine rounds before a PC does. */
#define STATUS_ROUNDED 0xFDDFU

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

/* A program as it is drawn, with what its stack will be then and was at each state it stored. */
typedef struct
{
    uint8_t code[CODE_MOST];
    uint32_t size;
    state_kind_t states[STATES_MOST];
    uint32_t states_len;
    uint32_t stored_len;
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

static uint32_t state_place(uint32_t number)
{
    return STATES_AT + number * STATE_SPACE;
}

/* A double's, until an FNINIT or an FNSAVE. */
static void set_precision(Program *program)
{
    static const uint8_t fldcw[] = {0xD9, 0x2D};

    add_address(program, fldcw, sizeof(fldcw), CONTROLS_AT);
}

/* The state goes on from memory, the last one or one from before. */
static void load(Program *program)
{
    uint32_t number = draw(2) == 0 ? program->states_len - 1U : draw(program->states_len);
    state_kind_t kind = program->states[number];

    add_address(program, load_codes[kind], code_sizes[kind], state_place(number));
}

static void store(Program *program)
{
    state_kind_t kind = (state_kind_t) draw(4);

    if (program->states_len == STATES_MOST) {
        return;
    }
    add_address(program, store_codes[kind], code_sizes[kind], state_place(program->states_len));
    program->states[program->states_len++] = kind;
    if (has_registers[kind]) {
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
    static const uint8_t others[][2] = {
        {0xDF, 0x05}, /* fild word */
        {0xDB, 0x2D}, /* fld of 80 bits */
        {0xDF, 0x25}, /* fbld */
    };
    uint32_t what = draw(10);

    if (what >= 7) {
        static const uint32_t tables[] = {NUMBERS_AT, LONG_NUMBERS_AT, DECIMALS_AT};

        add_address(program, others[what - 7U], 2, tables[what - 7U] + draw(NUMBERS) * 16U);
    } else if (what < 4) {
        add_address(program, loads[what], 2, NUMBERS_AT + what * NUMBERS * 8U + draw(NUMBERS) * 8U);
    } else if (what == 6) {
        add_pair(program, 0xD9, 0xC0 + draw(REGISTERS)); /* fld st(i) */
    } else {
        add_pair(program, 0xD9, what == 4 ? 0xE8 : 0xEE); /* fld1, fldz */
    }
}

/* The top and one more, which can be the top as well, and either of them empty. */
static void with_two(Program *program)
{
    static const uint8_t codes[][2] = {
        {0xD9, 0xC8}, /* fxch */
        {0xD8, 0xC0}, /* fadd st, st(i) */
        {0xDC, 0xC8}, /* fmul st(i), st */
        {0xD8, 0xE0}, /* fsub st, st(i) */
        {0xDE, 0xC0}, /* faddp st(i), st */
        {0xD8, 0xF0}, /* fdiv st, st(i) */
        {0xDE, 0xF8}, /* fdivp st(i), st */
        {0xD8, 0xD0}, /* fcom st(i) */
        {0xD8, 0xD8}, /* fcomp st(i) */
        {0xDD, 0xE0}, /* fucom st(i) */
        {0xDD, 0xE8}, /* fucomp st(i) */
        {0xDD, 0xD0}, /* fst st(i) */
        {0xDD, 0xD8}, /* fstp st(i) */
        {0xDF, 0xC0}, /* ffreep st(i) */
        {0xDD, 0xC0}, /* ffree st(i) */
    };
    uint32_t what = draw(sizeof(codes) / sizeof(codes[0]));

    add_pair(program, codes[what][0], codes[what][1] + draw(REGISTERS));
}

/* The top alone, or none. */
static void with_one(Program *program)
{
    static const uint8_t codes[][2] = {
        {0xD9, 0xE0}, /* fchs */
        {0xD9, 0xE1}, /* fabs */
        {0xD9, 0xE4}, /* ftst */
        {0xD9, 0xE5}, /* fxam */
        {0xD9, 0xFA}, /* fsqrt */
        {0xD9, 0xFC}, /* frndint */
        {0xD9, 0xF6}, /* fdecstp */
        {0xD9, 0xF7}, /* fincstp */
        {0xDB, 0xE2}, /* fnclex */
        {0xDE, 0xD9}, /* fcompp */
        {0xDA, 0xE9}, /* fucompp */
        {0xD9, 0xF8}, /* fprem */
        {0xD9, 0xF5}, /* fprem1 */
        {0xD9, 0xF4}, /* fxtract */
        {0xD9, 0xD0}, /* fnop */
    };
    uint32_t what = draw(sizeof(codes) / sizeof(codes[0]));

    add_pair(program, codes[what][0], codes[what][1]);
}

/* A number as each width and kind that there is, from @p first on: 5 is the first integer. */
static void store_number(Program *program, uint32_t first)
{
    static const uint8_t codes[][2] = {
        {0xD9, 0x15}, /* fst dword */
        {0xD9, 0x1D}, /* fstp dword */
        {0xDD, 0x15}, /* fst qword */
        {0xDD, 0x1D}, /* fstp qword */
        {0xDB, 0x3D}, /* fstp of 80 bits */
        {0xDF, 0x15}, /* fist word */
        {0xDF, 0x1D}, /* fistp word */
        {0xDB, 0x15}, /* fist dword */
        {0xDB, 0x1D}, /* fistp dword */
        {0xDF, 0x3D}, /* fistp qword */
        {0xDF, 0x35}, /* fbstp */
    };

    add_address(program, codes[first + draw(sizeof(codes) / sizeof(codes[0]) - first)], 2,
                STORED_AT + program->stored_len++ * STORED_SPACE);
}

/* What a compiler makes of a cast: another way to round, for one instruction. */
static void store_rounded(Program *program)
{
    static const uint8_t fldcw[] = {0xD9, 0x2D};

    add_address(program, fldcw, sizeof(fldcw), CONTROLS_AT + 2U * draw(4));
    if (draw(4) == 0) {
        add_pair(program, 0xD9, 0xFC); /* frndint */
    } else {
        store_number(program, 5);
    }
    set_precision(program);
}

/* An operand from memory. */
static void with_memory(Program *program)
{
    static const uint8_t operations[] = {0x05, 0x0D, 0x15, 0x1D, 0x25, 0x2D, 0x35, 0x3D};
    uint32_t what = draw(3);
    const uint8_t code[] = {(uint8_t[]) {0xD8, 0xDC, 0xDA}[what], operations[draw(8)]};

    add_address(program, code, 2, NUMBERS_AT + what * NUMBERS * 8U + draw(NUMBERS) * 8U);
}

static void step(Program *program)
{
    switch (draw(10)) {
    case 0:
    case 1:
    case 2:
        push(program);
        return;
    case 3:
    case 4:
        with_two(program);
        return;
    case 5:
        with_one(program);
        return;
    case 6:
        with_memory(program);
        return;
    case 7:
        store_number(program, 0);
        return;
    case 8:
        store_rounded(program);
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

/* The numbers of the cases below, as their bits. */
typedef enum
{
    TinyDouble,
    SignallingDouble,
    TinyFloat,
    SignallingFloat,
    LargeDouble,
    SmallDouble,
    TooLargeAngle,
    Infinite,
    Tenth,
    VeryLarge,
    Zero,
    WideInteger,
    AllMasked,
    ZeroLetThrough,
    PARTICULARS
} particular_t;

static const uint64_t particulars[PARTICULARS] = {
    [TinyDouble] = 0x0000000000000123ULL,
    [SignallingDouble] = 0x7FF0000000000123ULL,
    [TinyFloat] = 0x00000123ULL,
    [SignallingFloat] = 0xFF800123ULL,
    [LargeDouble] = 0x7E37E43C8800759CULL,   /* 1e300 */
    [SmallDouble] = 0x01A56E1FC2F8F359ULL,   /* 1e-300 */
    [TooLargeAngle] = 0x43E0000000000000ULL, /* 2 to the 63rd */
    [Infinite] = 0x7FF0000000000000ULL,
    [Tenth] = 0x3FB999999999999AULL,
    [VeryLarge] = 0x46293E5939A08CEAULL, /* 1e30 */
    [WideInteger] = 0x7FFFFFFFFFFFFE01ULL,
    /* Two control words: with all exceptions masked, and with a division by zero let through. */
    [AllMasked] = 0x027FULL,
    [ZeroLetThrough] = 0x027BULL,
};

/* Four tables of numbers, one for each kind of load, and a control word of a double's precision. */
static void put_numbers(uint8_t *memory)
{
    static const double numbers[NUMBERS] = {0.0,   -0.0,    1.5,   -2.25,    1e10,     -1e-10,
                                            3.0,   0.1,     -7e20, 1.0 / 3,  INFINITY, 1e30,
                                            -1e29, 0x1p-20, NAN,   -INFINITY};
    /*
     * Each bit that is nobody's the other way round than it reads, 027Dh; and
     * one exception let through that no program here comes to, a denormal
     * operand's, for FNSTENV stops them all.
     */
    uint16_t control = 0xA2BDU;

    for (uint32_t number = 0; number < NUMBERS; number++) {
        float narrow = (float) (number == 11 || number == 12 ? 2.0 : numbers[number]);
        int32_t whole = (int32_t) (number * 0x01234567U) * (number % 2U == 0 ? 1 : -1);
        int64_t wide = (int64_t) whole * 0x10001;

        memcpy(&memory[NUMBERS_AT + number * 8U], &narrow, sizeof(narrow));
        memcpy(&memory[NUMBERS_AT + (NUMBERS + number) * 8U], &numbers[number], sizeof(double));
        memcpy(&memory[NUMBERS_AT + (2U * NUMBERS + number) * 8U], &whole, sizeof(whole));
        memcpy(&memory[NUMBERS_AT + (3U * NUMBERS + number) * 8U], &wide, sizeof(wide));
    }
    for (uint32_t way = 0; way < 4; way++) {
        uint16_t rounding = (uint16_t) (control | way << 10);

        memcpy(&memory[CONTROLS_AT + 2U * way], &rounding, sizeof(rounding));
    }
    for (uint32_t number = 0; number < NUMBERS; number++) {
        long double extended = numbers[number];

        memcpy(&memory[LONG_NUMBERS_AT + number * 16U], &extended, REGISTER_SIZE);
        for (uint32_t digits = 0; digits < REGISTER_SIZE; digits++) {
            memory[DECIMALS_AT + number * 16U + digits] =
                (uint8_t) (digits < number % 8U ? number % 10U << 4 | digits : 0);
        }
        memory[DECIMALS_AT + number * 16U + REGISTER_SIZE - 1U] = number % 2U == 0 ? 0 : 0x80;
    }
    memcpy(&memory[PARTICULARS_AT], particulars, sizeof(particulars));
}

/* A dword or a word of an environment, as wide as it was stored. */
static uint32_t environment_at(const uint8_t *state, state_kind_t kind, uint32_t number)
{
    uint32_t width = environment_size[kind] / 7U;
    uint32_t value = 0;

    memcpy(&value, &state[number * width], width);

    return value;
}

static bool is_same(const uint8_t *native, const uint8_t *ours, state_kind_t kind,
                    uint32_t status_mask)
{
    uint32_t tags = environment_at(native, kind, 2);
    uint32_t top = environment_at(native, kind, 1) >> 11 & 7U;
    uint32_t high = environment_size[kind] == 28 ? 0xFFFF0000U : 0;

    if (environment_at(native, kind, 0) != environment_at(ours, kind, 0) ||
        ((environment_at(native, kind, 1) ^ environment_at(ours, kind, 1)) &
         (high | status_mask)) != 0 ||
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
    static const uint8_t divided[] = {0xDB, 0xE3, 0xD9, 0xE8, 0xD9,
                                      0xEE, 0xDE, 0xF9, 0xF4}; /* fninit; fld1; fldz; fdivp; hlt */
    GuestRegs regs = {.esp = STACK_TOP, .cs = CODE, .ss = DATA, .ds = DATA, .es = DATA};
    const uint8_t *stored = &engine_memory[STATES_AT];
    volatile double own_number = 3.0;
    EngineX87 state;
    EngineX87 again;
    CpuEvent event;

    tiny386_engine.x87_give(processor, &state);
    host_expect_u32("a new one's control word", environment_at(state.bytes, StateSaved, 0),
                    0xFFFF037FU);
    host_expect_u32("and its tags", environment_at(state.bytes, StateSaved, 2), 0xFFFFFFFFU);

    put_numbers(engine_memory);
    memcpy(engine_memory, code, sizeof(code));
    /* The host computes something of its own before, and it comes out inexact. */
    own_number = 1.0 / own_number;
    (void) tiny386_engine.run(processor, table, &regs, 100, &event);
    host_expect_u32("the first HLT", regs.eip, 10);
    tiny386_engine.x87_give(processor, &state);
    host_expect_u32("nothing of what its host has computed",
                    environment_at(state.bytes, StateSaved, 1) & EXCEPTIONS, 0);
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

    /* What went wrong and was not asked for by the end of a run is in the state that a host gets.
     */
    memcpy(engine_memory, divided, sizeof(divided));
    regs.eip = 0;
    (void) tiny386_engine.run(processor, table, &regs, 100, &event);
    tiny386_engine.x87_give(processor, &again);
    host_expect_u32("a division by zero, seen from outside",
                    environment_at(again.bytes, StateSaved, 1) & EXCEPTIONS, 4);
    memcpy(engine_memory, code, sizeof(code));

    tiny386_engine.x87_take(processor, &state);
    memset(&engine_memory[STATES_AT], 0, sizeof(state));
    regs.eip = 11;
    (void) tiny386_engine.run(processor, table, &regs, 100, &event);
    host_expect("what its host gives back it stores as well",
                memcmp(stored, state.bytes, sizeof(state)) == 0);
}

#define FROM(number) (uint32_t) (PARTICULARS_AT + (number) * 8U)
#define TO(number) (uint32_t) (STORED_AT + (number) * STORED_SPACE)

/*
 * What the random programs do not come to, a few instructions each, up to one of
 * none. A result that is not a double's to the last bit is dropped again: what is
 * said of it counts. C1 counts where nothing is rounded.
 */
static const struct
{
    const char *what;
    uint32_t status_mask;
    struct
    {
        uint8_t code[2];
        uint32_t address;
    } steps[10];
} cases[] = {
    {"a double below the normal ones", STATUS_ALL, {{{0xDD, 0x05}, FROM(TinyDouble)}}},
    {"such a float", STATUS_ALL, {{{0xD9, 0x05}, FROM(TinyFloat)}}},
    {"one that signals", STATUS_ALL, {{{0xDD, 0x05}, FROM(SignallingDouble)}}},
    {"a float that does", STATUS_ALL, {{{0xD9, 0x05}, FROM(SignallingFloat)}}},
    {"such a double added", STATUS_MASK, {{{0xD9, 0xE8}, 0}, {{0xDC, 0x05}, FROM(TinyDouble)}}},
    {"one that signals added",
     STATUS_ALL,
     {{{0xD9, 0xE8}, 0}, {{0xDC, 0x05}, FROM(SignallingDouble)}}},
    {"one that signals compared",
     STATUS_ALL,
     {{{0xD9, 0xE8}, 0}, {{0xDC, 0x15}, FROM(SignallingDouble)}}},
    {"too large for a float",
     STATUS_MASK,
     {{{0xDD, 0x05}, FROM(LargeDouble)}, {{0xD9, 0x1D}, TO(0)}}},
    {"too small for one", STATUS_MASK, {{{0xDD, 0x05}, FROM(SmallDouble)}, {{0xD9, 0x1D}, TO(0)}}},
    {"too many digits", STATUS_ALL, {{{0xDD, 0x05}, FROM(LargeDouble)}, {{0xDF, 0x35}, TO(0)}}},
    {"a wide integer that becomes a double",
     STATUS_ROUNDED,
     {{{0xDF, 0x2D}, FROM(WideInteger)}, {{0xDD, 0x1D}, TO(0)}}},
    {"an integer that has no room",
     STATUS_ALL,
     {{{0xDD, 0x05}, FROM(LargeDouble)}, {{0xDF, 0x3D}, TO(0)}}},
    {"an angle too large: its sine",
     STATUS_ALL,
     {{{0xDD, 0x05}, FROM(TooLargeAngle)}, {{0xD9, 0xFE}, 0}}},
    {"its tangent", STATUS_ALL, {{{0xDD, 0x05}, FROM(TooLargeAngle)}, {{0xD9, 0xF2}, 0}}},
    {"both of it", STATUS_ALL, {{{0xDD, 0x05}, FROM(TooLargeAngle)}, {{0xD9, 0xFB}, 0}}},
    {"one without an end", STATUS_ALL, {{{0xDD, 0x05}, FROM(Infinite)}, {{0xD9, 0xFF}, 0}}},
    {"none at all: its sine", STATUS_ALL, {{{0xD9, 0xEE}, 0}, {{0xD9, 0xFE}, 0}}},
    {"its cosine", STATUS_ALL, {{{0xD9, 0xEE}, 0}, {{0xD9, 0xFF}, 0}}},
    {"the sine of 1", STATUS_MASK, {{{0xD9, 0xE8}, 0}, {{0xD9, 0xFE}, 0}, {{0xDD, 0xD8}, 0}}},
    {"the angle of 1 and 1",
     STATUS_MASK,
     {{{0xD9, 0xE8}, 0}, {{0xD9, 0xE8}, 0}, {{0xD9, 0xF3}, 0}, {{0xDD, 0xD8}, 0}}},
    {"an angle that no double can hold",
     STATUS_MASK,
     {{{0xDD, 0x05}, FROM(SmallDouble)},
      {{0xDD, 0x05}, FROM(LargeDouble)},
      {{0xD9, 0xF3}, 0},
      {{0xDD, 0xD8}, 0}}},
    {"the logarithm of 0", STATUS_MASK, {{{0xD9, 0xE8}, 0}, {{0xD9, 0xEE}, 0}, {{0xD9, 0xF1}, 0}}},
    {"of 1", STATUS_MASK, {{{0xD9, 0xE8}, 0}, {{0xD9, 0xE8}, 0}, {{0xD9, 0xF1}, 0}}},
    {"of what is below 0",
     STATUS_MASK,
     {{{0xD9, 0xE8}, 0}, {{0xD9, 0xE8}, 0}, {{0xD9, 0xE0}, 0}, {{0xD9, 0xF1}, 0}}},
    {"a power of 2",
     STATUS_MASK,
     {{{0xDD, 0x05}, FROM(Tenth)}, {{0xD9, 0xF0}, 0}, {{0xDD, 0xD8}, 0}}},
    {"what is left of a lot",
     STATUS_ALL,
     {{{0xDD, 0x05}, FROM(Tenth)},
      {{0xDD, 0x05}, FROM(VeryLarge)},
      {{0xD9, 0xF8}, 0},
      {{0xD9, 0xF8}, 0},
      {{0xD9, 0xF8}, 0},
      {{0xD9, 0xF8}, 0}}},
    {"the nearest",
     STATUS_ALL,
     {{{0xDD, 0x05}, FROM(Tenth)},
      {{0xDD, 0x05}, FROM(VeryLarge)},
      {{0xD9, 0xF5}, 0},
      {{0xD9, 0xF5}, 0},
      {{0xD9, 0xF5}, 0},
      {{0xD9, 0xF5}, 0}}},
    {"scaled past the end",
     STATUS_MASK,
     {{{0xDD, 0x05}, FROM(VeryLarge)}, {{0xD9, 0xE8}, 0}, {{0xD9, 0xFD}, 0}}},
    {"scaled to nothing",
     STATUS_MASK,
     {{{0xDD, 0x05}, FROM(VeryLarge)}, {{0xD9, 0xE0}, 0}, {{0xD9, 0xE8}, 0}, {{0xD9, 0xFD}, 0}}},
    {"scaled by 1",
     STATUS_ALL,
     {{{0xD9, 0xE8}, 0}, {{0xDD, 0x05}, FROM(Tenth)}, {{0xD9, 0xFD}, 0}}},
    {"from an empty register", STATUS_ALL, {{{0xD9, 0xE0}, 0}}},
    {"into a full one",
     STATUS_ALL,
     {{{0xD9, 0xE8}, 0},
      {{0xD9, 0xE8}, 0},
      {{0xD9, 0xE8}, 0},
      {{0xD9, 0xE8}, 0},
      {{0xD9, 0xE8}, 0},
      {{0xD9, 0xE8}, 0},
      {{0xD9, 0xE8}, 0},
      {{0xD9, 0xE8}, 0},
      {{0xD9, 0xE8}, 0}}},
    {"a division that is let through, asked about at once",
     STATUS_MASK,
     {{{0xD9, 0x2D}, FROM(ZeroLetThrough)},
      {{0xD9, 0xE8}, 0},
      {{0xDC, 0x35}, FROM(Zero)},
      {{0xDD, 0x3D}, TO(0)},
      {{0xDB, 0xE2}, 0},
      {{0xDD, 0xD8}, 0}}},
};

#define CASES (sizeof(cases) / sizeof(cases[0]))

static void make_case(Program *program, size_t number)
{
    static const uint8_t fldcw[] = {0xD9, 0x2D};

    memset(program, 0, sizeof(*program));
    add_pair(program, 0xDB, 0xE3); /* fninit */
    add_address(program, fldcw, sizeof(fldcw), FROM(AllMasked));
    for (size_t at = 0; at < sizeof(cases[0].steps) / sizeof(cases[0].steps[0]) &&
                        cases[number].steps[at].code[0] != 0;
         at++) {
        const uint8_t *code = cases[number].steps[at].code;

        if (cases[number].steps[at].address != 0) {
            add_address(program, code, 2, cases[number].steps[at].address);
        } else {
            add(program, code, 2);
        }
    }
    program->stored_len = 1;
    add_address(program, store_codes[StateSaved], code_sizes[StateSaved], state_place(0));
    program->states[program->states_len++] = StateSaved;
    add(program, (const uint8_t[]) {0xF4}, 1);
}

/* Whether a program does the same on both, and what is different, for the first few. */
static bool runs_alike(EngineProcessor *processor, uint8_t *native_memory, const Program *program,
                       uint32_t status_mask, bool is_shown)
{
    GuestRegs native = {.esp = STACK_TOP, .cs = CODE, .ss = DATA, .ds = DATA, .es = DATA};
    GuestRegs ours = native;
    uint32_t stored_size = program->stored_len * STORED_SPACE;
    CpuEvent native_event;
    CpuEvent event;
    bool same;

    memset(&native_memory[STATES_AT], 0, STATES_MOST * STATE_SPACE);
    memset(&engine_memory[STATES_AT], 0, STATES_MOST * STATE_SPACE);
    memset(&native_memory[STORED_AT], 0, STEPS_MOST * STORED_SPACE);
    memset(&engine_memory[STORED_AT], 0, STEPS_MOST * STORED_SPACE);
    memcpy(native_memory, program->code, program->size);
    memcpy(engine_memory, program->code, program->size);
    native_run(&native, &native_event);
    (void) tiny386_engine.run(processor, table, &ours, CODE_MOST, &event);

    same = native_event.vector == GENERAL_PROTECTION && event.vector == GENERAL_PROTECTION &&
           native.eip == ours.eip;
    if (!same && is_shown) {
        printf("faults %u at %X and %u at %X\n", native_event.vector, native.eip, event.vector,
               ours.eip);
    }
    for (uint32_t state = 0; same && state < program->states_len; state++) {
        const uint8_t *of_native = &native_memory[state_place(state)];
        const uint8_t *of_ours = &engine_memory[state_place(state)];
        state_kind_t kind = program->states[state];

        same = is_same(of_native, of_ours, kind, status_mask);
        if (!same && is_shown) {
            printf("state %u of kind %d\n", state, (int) kind);
            print_bytes("this PC", of_native, environment_size[kind] + 80U);
            print_bytes("the engine", of_ours, environment_size[kind] + 80U);
        }
    }
    if (same && memcmp(&native_memory[STORED_AT], &engine_memory[STORED_AT], stored_size) != 0) {
        same = false;
        if (is_shown) {
            print_bytes("this PC stored", &native_memory[STORED_AT], stored_size);
            print_bytes("the engine", &engine_memory[STORED_AT], stored_size);
        }
    }
    if (!same && is_shown) {
        print_bytes("the program", program->code, program->size);
    }

    return same;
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
    for (size_t number = 0; number < CASES; number++) {
        static Program program;

        make_case(&program, number);
        host_expect(cases[number].what, runs_alike(processor, native_memory, &program,
                                                   cases[number].status_mask, true));
    }
    for (uint32_t number = 0; number < PROGRAMS; number++) {
        static Program program;

        draw_program(&program);
        compared += program.states_len;
        if (!runs_alike(processor, native_memory, &program, STATUS_MASK, wrong < 3)) {
            wrong++;
        }
    }
    native_end();
    tiny386_engine.end(processor);
    host_expect_u32("programs whose x87 is stored otherwise than by this processor", wrong, 0);
    host_expect("states enough", compared > PROGRAMS);
}
