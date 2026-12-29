/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Tiny386's processor held to what an Intel 386EX did in real mode with some
 * 106,000 single instructions: every register, the flags that the instruction
 * defines, and memory, the exceptions included. Two kinds are held to more, to
 * what the 386 left in flags that Intel calls undefined: a shift or a rotate,
 * which does so many single places, in all but AF, which it sets and later
 * processors clear, the engine too; and AND, OR, XOR and TEST in AF, which they
 * clear. The cases come from tools/real386_cases.py,
 * whose head has the file's layout, and are never in git. Three SIB bytes that scale an index they
 * do not name are left out: what they address is undefined, and later processors do otherwise.
 *
 * Two more things a 386 does alone, and are passed over: its POPAD takes the
 * upper half of ESP from the stack, and an AAM by 0 has changed the flags by
 * the time it faults.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "engine_test.h"
#include "host_test.h"
#include "i386.h"

/* The highest address that real mode reaches is 10FFEFh. */
#define MEMORY_SIZE 0x110000U
#define SEGMENT_LAST 0xFFFFU
#define NAME_SIZE 12U
#define NAMES_MOST 1024U
#define REGISTERS 17
#define BYTE_SIZE 5U
#define NO_EXCEPTION 255U
/* Carry, parity, zero, sign and overflow. */
#define FLAGS_OF_SHIFTS 0x08C5U
#define FLAG_AUXILIARY 0x0010U
#define HALT 0xF4U
/* The instruction, its exception, and the HLT; one more shows a case that never ends. */
#define STEPS_MOST 4
/* After how many cases the whole of memory is looked at. */
#define STRETCH 256U

/* The file's order of the registers. */
enum
{
    Cr0,
    Eax,
    Ebx,
    Ecx,
    Edx,
    Esi,
    Edi,
    Ebp,
    Esp,
    Cs,
    Ds,
    Es,
    Fs,
    Gs,
    Ss,
    Eip,
    Eflags
};

/* Tiny386's, in that order's terms. */
static const int general[8] = {Eax, Ecx, Edx, Ebx, Esp, Ebp, Esi, Edi};
static const int segments[6] = {Es, Cs, Ss, Ds, Fs, Gs};
#define SEGMENT_CS 1

typedef struct
{
    uint16_t name;
    uint16_t number;
    uint8_t odd;
    uint8_t exception;
    uint16_t defined;
    uint32_t flags_at;
    uint32_t before[REGISTERS];
    uint32_t after[REGISTERS];
    uint16_t found;
    uint16_t changed;
    /* An address and a value each: what it finds, then what it changes. */
    const uint8_t *bytes;
} RecordedCase;

static uint8_t memory[MEMORY_SIZE];
static uint8_t expected[MEMORY_SIZE];

static const uint8_t *take(const uint8_t *at, void *out, size_t size)
{
    memcpy(out, at, size);

    return at + size;
}

static const uint8_t *case_read(const uint8_t *at, RecordedCase *out)
{
    at = take(at, &out->name, sizeof(out->name));
    at = take(at, &out->number, sizeof(out->number));
    at = take(at, &out->odd, sizeof(out->odd));
    at = take(at, &out->exception, sizeof(out->exception));
    at = take(at, &out->defined, sizeof(out->defined));
    at = take(at, &out->flags_at, sizeof(out->flags_at));
    at = take(at, out->before, sizeof(out->before));
    at = take(at, out->after, sizeof(out->after));
    at = take(at, &out->found, sizeof(out->found));
    at = take(at, &out->changed, sizeof(out->changed));
    out->bytes = at;

    return at + BYTE_SIZE * ((size_t) out->found + out->changed);
}

static uint32_t byte_at(const RecordedCase *recorded, uint32_t index, uint8_t *value_out)
{
    uint32_t address;

    take(take(&recorded->bytes[BYTE_SIZE * index], &address, sizeof(address)), value_out, 1);

    return address;
}

/* Nothing is behind a port: a read gives ones. */
static uint8_t read8(void *context, int port)
{
    (void) context;
    (void) port;

    return 0xFFU;
}

static uint16_t read16(void *context, int port)
{
    (void) context;
    (void) port;

    return 0xFFFFU;
}

static uint32_t read32(void *context, int port)
{
    (void) context;
    (void) port;

    return 0xFFFFFFFFU;
}

static void write8(void *context, int port, uint8_t value)
{
    (void) context;
    (void) port;
    (void) value;
}

static void write16(void *context, int port, uint16_t value)
{
    (void) context;
    (void) port;
    (void) value;
}

static void write32(void *context, int port, uint32_t value)
{
    (void) context;
    (void) port;
    (void) value;
}

/* The registers once the HLT has run; false when none was reached. */
static bool run(CPUI386 *cpu, const RecordedCase *recorded, uint32_t *registers)
{
    CPUI386_State state = {.idt_limit = 0x3FF};

    for (int at = 0; at < 8; at++) {
        state.gpr[at] = recorded->before[general[at]];
    }
    state.ip = recorded->before[Eip];
    state.flags = recorded->before[Eflags] & 0xFFFFU;
    state.cr0 = recorded->before[Cr0];
    cpui386_reset(cpu);
    cpui386_set_state(cpu, &state);
    for (int at = 0; at < 6; at++) {
        cpui386_load_seg(cpu, at, (int) recorded->before[segments[at]]);
    }
    for (int step = 0; step < STEPS_MOST; step++) {
        cpui386_step(cpu, 1);
        /* No step at all, to have the place of the next instruction. */
        cpui386_exec(cpu, 0);
        cpui386_get_state(cpu, &state);

        /* A load of SS has run the instruction behind it as well. */
        bool halted = cpui386_halted(cpu);

        if (halted ||
            (state.ip <= SEGMENT_LAST && memory[(state.seg[SEGMENT_CS] << 4) + state.ip] == HALT)) {
            for (int at = 0; at < 8; at++) {
                registers[general[at]] = state.gpr[at];
            }
            for (int at = 0; at < 6; at++) {
                registers[segments[at]] = state.seg[at];
            }
            registers[Cr0] = state.cr0;
            registers[Eip] = halted ? state.ip : state.ip + 1U;
            registers[Eflags] = state.flags;
            return true;
        }
    }

    return false;
}

/* The bits that count of the byte at @p address: all, but for flags the instruction leaves
 * undefined. */
static uint8_t defined_at(const RecordedCase *recorded, uint32_t address)
{
    if (recorded->exception != NO_EXCEPTION && address - recorded->flags_at < 2U) {
        return (uint8_t) (recorded->defined >> (8U * (address - recorded->flags_at)));
    }

    return 0xFFU;
}

/* What comes behind the prefixes in @p name, an instruction's bytes in hexadecimal. */
static const char *opcode_of(const char *name)
{
    while (strncmp(name, "66", 2) == 0 || strncmp(name, "67", 2) == 0) {
        name += 2;
    }

    return name;
}

static bool is_shift(const char *name)
{
    static const char *const shifts[] = {"C0", "C1",   "D0",   "D1",   "D2",
                                         "D3", "0FA4", "0FA5", "0FAC", "0FAD"};

    name = opcode_of(name);
    for (size_t at = 0; at < sizeof(shifts) / sizeof(shifts[0]); at++) {
        if (strncmp(name, shifts[at], strlen(shifts[at])) == 0) {
            return true;
        }
    }

    return false;
}

/* Of the eight of arithmetic, in the order of their opcodes: OR, AND and XOR. */
static bool is_logical_row(uint32_t row)
{
    return row == 1U || row == 4U || row == 6U;
}

/* AND, OR, XOR and TEST, in every form that they have. */
static bool is_logical(const char *name)
{
    const char *opcode = opcode_of(name);
    const char digits[] = {opcode[0], opcode[1], '\0'};
    uint32_t first = (uint32_t) strtoul(digits, NULL, 16);
    uint32_t row = opcode[2] == '.' ? (uint32_t) (opcode[3] - '0') : 0U;

    switch (first) {
    case 0x80U:
    case 0x81U:
    case 0x82U:
    case 0x83U:
        return is_logical_row(row);
    case 0x84U:
    case 0x85U:
    case 0xA8U:
    case 0xA9U:
        return true;
    case 0xF6U:
    case 0xF7U:
        return row <= 1U;
    default:
        return first < 0x40U && (first & 7U) < 6U && is_logical_row(first >> 3);
    }
}

/* What the engine is held to beyond Intel's word, and what not: see the head of this file. */
static void hold_to(RecordedCase *recorded, const char *name, const uint32_t *registers)
{
    if (strncmp(name, "6661", NAME_SIZE) == 0) {
        recorded->after[Esp] = (recorded->after[Esp] & 0xFFFFU) | (registers[Esp] & 0xFFFF0000U);
    }
    if (strncmp(name, "D4", NAME_SIZE) == 0 && recorded->exception == 0) {
        recorded->defined = 0;
    }
    if (recorded->exception == NO_EXCEPTION && is_shift(name)) {
        recorded->defined |= FLAGS_OF_SHIFTS;
    }
    if (recorded->exception == NO_EXCEPTION && is_logical(name)) {
        recorded->defined |= FLAG_AUXILIARY;
    }
}

/* Whether the case comes out as it did on the 386; memory is as before it afterwards. */
static bool holds(CPUI386 *cpu, RecordedCase *recorded, const char *name)
{
    uint32_t registers[REGISTERS];
    uint32_t bytes = (uint32_t) recorded->found + recorded->changed;
    uint8_t value;

    for (uint32_t at = 0; at < recorded->found; at++) {
        uint32_t address = byte_at(recorded, at, &value);

        memory[address] = value;
        expected[address] = value;
    }

    bool same = run(cpu, recorded, registers);

    hold_to(recorded, name, registers);
    for (int at = Cr0; same && at <= Eip; at++) {
        same = registers[at] == recorded->after[at];
    }
    same = same && ((registers[Eflags] ^ recorded->after[Eflags]) & recorded->defined) == 0 &&
           registers[Eflags] >> 16 == 0;
    for (uint32_t at = 0; at < recorded->changed; at++) {
        uint32_t address = byte_at(recorded, recorded->found + at, &value);

        expected[address] = value;
    }
    for (uint32_t at = 0; at < bytes; at++) {
        uint32_t address = byte_at(recorded, at, &value);

        same = same && ((memory[address] ^ expected[address]) & defined_at(recorded, address)) == 0;
    }
    for (uint32_t at = 0; at < bytes; at++) {
        uint32_t address = byte_at(recorded, at, &value);

        memory[address] = 0;
        expected[address] = 0;
    }

    return same;
}

static uint8_t *file_read(const char *path, size_t *size_out)
{
    FILE *file = fopen(path, "rb");

    if (file == NULL) {
        return NULL;
    }
    fseek(file, 0, SEEK_END);

    size_t size = (size_t) ftell(file);
    uint8_t *data = malloc(size);

    rewind(file);
    if (data != NULL && fread(data, 1, size, file) != size) {
        free(data);
        data = NULL;
    }
    fclose(file);
    *size_out = size;

    return data;
}

void test_engine_recorded(const char *path)
{
    static uint32_t cases[NAMES_MOST];
    static uint32_t wrong[NAMES_MOST];
    size_t size = 0;
    uint8_t *data = path != NULL ? file_read(path, &size) : NULL;

    if (data == NULL) {
        host_expect("the file of recorded cases, as the second argument", path == NULL);
        printf("no recorded cases: left out\n");
        return;
    }

    CPU_CB *calls;
    CPUI386 *cpu = cpui386_new(3, (char *) memory, MEMORY_SIZE, &calls);
    const uint8_t *names = data + sizeof(uint32_t);
    uint32_t names_count;
    uint32_t held = 0;
    uint32_t left_out = 0;
    uint32_t wrong_count = 0;
    uint32_t stray_count = 0;

    calls->io_read8 = read8;
    calls->io_read16 = read16;
    calls->io_read32 = read32;
    calls->io_write8 = write8;
    calls->io_write16 = write16;
    calls->io_write32 = write32;
    take(data, &names_count, sizeof(names_count));
    host_expect("the number of instructions", names_count <= NAMES_MOST);
    for (const uint8_t *at = names + (size_t) names_count * NAME_SIZE; at < data + size;) {
        RecordedCase recorded;

        at = case_read(at, &recorded);
        cases[recorded.name]++;
        if (recorded.odd != 0) {
            left_out++;
            continue;
        }
        if (!holds(cpu, &recorded, (const char *) &names[(size_t) recorded.name * NAME_SIZE])) {
            wrong[recorded.name]++;
            wrong_count++;
        }
        held++;
        if ((held % STRETCH == 0 || at == data + size) &&
            memcmp(memory, expected, MEMORY_SIZE) != 0) {
            stray_count++;
            memset(memory, 0, MEMORY_SIZE);
        }
    }
    cpui386_delete(cpu);
    host_expect_u32("cases that come out otherwise than on a 386", wrong_count, 0);
    host_expect_u32("stretches with a byte written elsewhere", stray_count, 0);
    for (uint32_t name = 0; wrong_count != 0 && name < names_count; name++) {
        if (wrong[name] != 0) {
            printf("%.12s: %u of %u\n", (const char *) &names[(size_t) name * NAME_SIZE],
                   wrong[name], cases[name]);
        }
    }
    printf("%u cases run, %u left out\n", held, left_out);
    free(data);
}
