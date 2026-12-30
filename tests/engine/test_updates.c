/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * An instruction that changes memory is one step for the program's other
 * threads: they share a processor, which is interrupted between instructions
 * and never within one. Programs count on it, with a LOCK before them or not.
 *
 * Here a signal is the other thread. It comes over and over while the guest
 * changes its own part of a number, and changes another part of it. In the end
 * the number has every change of both. An engine that loads, computes and
 * stores without a look at what is there by then undoes one now and again. And
 * the eight bytes of a double or an integer that the x87 loads or stores are one
 * step too: nobody sees half of a number.
 */

/* The signals, the timer and the memory calls are not in standard C. */
#define _GNU_SOURCE

#include <signal.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/time.h>

#include "cpu.h"
#include "engine.h"
#include "engine_test.h"
#include "host_test.h"

#define MEMORY_SIZE 0x00004000U
#define CODE_AT 0x00001000U
#define NUMBER_AT 0x00002010U
/* Half of it is on the next page. */
#define BETWEEN_AT 0x00002FFEU
/* What a host can have for itself, far from all that a program here reaches. */
#define OWN_AT 0x00100000U

#define USER_CODE 0x1BU
#define USER_DATA 0x23U
#define ENTRIES 5U
#define FLAT_CODE ((CpuDescriptor) {0x0000FFFFU, 0x00CFFA00U})
#define FLAT_DATA ((CpuDescriptor) {0x0000FFFFU, 0x00CFF200U})

/* How often the other thread comes for each instruction, and how many loops a run has. */
#define SIGNALS 400U
#define SIGNAL_MICROSECONDS 50
#define LOOPS 1000U
/* As many as there can be: an engine has its quickest way for no fewer. */
#define MANY 0x7FFFFFFFU

static uint8_t *memory;
static CpuDescriptor entries[ENTRIES];

/* What the signal does: a sum in its own part of the number, or it exchanges what it holds. */
static struct
{
    volatile uint32_t came;
    uint32_t at;
    uint32_t size;
    uint32_t sum;
    uint32_t held;
} other;

/* Each leaves all but the lowest bit of its operand as it was. ECX is the loop's. */
static const struct
{
    const char *what;
    uint32_t at;
    uint32_t size;
    uint32_t sum;
    uint8_t length;
    uint8_t code[16];
} updates[] = {
    /* inc; dec */
    {"INC and DEC",
     NUMBER_AT,
     4,
     0x10000U,
     12,
     {0xFF, 0x05, 0x10, 0x20, 0, 0, 0xFF, 0x0D, 0x10, 0x20, 0, 0}},
    /* lock inc; lock dec */
    {"with a LOCK",
     NUMBER_AT,
     4,
     0x10000U,
     14,
     {0xF0, 0xFF, 0x05, 0x10, 0x20, 0, 0, 0xF0, 0xFF, 0x0D, 0x10, 0x20, 0, 0}},
    /* add [number], esi; sub [number], esi */
    {"ADD and SUB",
     NUMBER_AT,
     4,
     0x10000U,
     12,
     {0x01, 0x35, 0x10, 0x20, 0, 0, 0x29, 0x35, 0x10, 0x20, 0, 0}},
    /* clc; adc [number], 0; clc; sbb [number], 0 */
    {"ADC and SBB",
     NUMBER_AT,
     4,
     0x10000U,
     16,
     {0xF8, 0x83, 0x15, 0x10, 0x20, 0, 0, 0, 0xF8, 0x83, 0x1D, 0x10, 0x20, 0, 0, 0}},
    /* or [number], 1; and [number], -2 */
    {"OR and AND",
     NUMBER_AT,
     4,
     0x10000U,
     14,
     {0x83, 0x0D, 0x10, 0x20, 0, 0, 1, 0x83, 0x25, 0x10, 0x20, 0, 0, 0xFE}},
    /* btc [number], 0 */
    {"BTC", NUMBER_AT, 4, 0x10000U, 8, {0x0F, 0xBA, 0x3D, 0x10, 0x20, 0, 0, 0}},
    /* xor edx, edx; xadd [number], edx */
    {"XADD", NUMBER_AT, 4, 0x10000U, 9, {0x31, 0xD2, 0x0F, 0xC1, 0x15, 0x10, 0x20, 0, 0}},
    /* mov eax, [number]; cmpxchg [number], eax */
    {"CMPXCHG",
     NUMBER_AT,
     4,
     0x10000U,
     12,
     {0xA1, 0x10, 0x20, 0, 0, 0x0F, 0xB1, 0x05, 0x10, 0x20, 0, 0}},
    /* xor word [number], 1 */
    {"XOR of 16 bits", NUMBER_AT, 2, 0x100U, 8, {0x66, 0x83, 0x35, 0x10, 0x20, 0, 0, 1}},
    /* xor byte [number], 1 */
    {"XOR of a byte", NUMBER_AT, 1, 2, 7, {0x80, 0x35, 0x10, 0x20, 0, 0, 1}},
    /* xor [between], 1 */
    {"over the end of a page", BETWEEN_AT, 4, 0x10000U, 7, {0x83, 0x35, 0xFE, 0x2F, 0, 0, 1}},
    /* xchg [number], ebx */
    {"XCHG", NUMBER_AT, 4, 0, 6, {0x87, 0x1D, 0x10, 0x20, 0, 0}},
};

static engine_page_t page(void *context, uint32_t linear, uint8_t **place_out)
{
    (void) context;
    if (linear >= MEMORY_SIZE) {
        return EnginePageNone;
    }
    *place_out = &memory[linear];

    return EnginePageWrite;
}

static void come_between(int number)
{
    uint32_t value = 0;
    uint32_t new;

    (void) number;
    memcpy(&value, &memory[other.at], other.size);
    new = value + other.sum;
    if (other.sum == 0) {
        new = other.held;
        other.held = value;
    }
    memcpy(&memory[other.at], &new, other.size);
    other.came++;
}

static void set_timer(int microseconds)
{
    const struct itimerval each = {{0, microseconds}, {0, microseconds}};

    (void) setitimer(ITIMER_REAL, &each, NULL);
}

static void test_update(EngineProcessor *processor, size_t number)
{
    static const uint8_t loop_end[] = {0x49, 0x75, 0x00, 0xF4}; /* dec ecx; jnz to the start; hlt */
    const char *what = updates[number].what;
    uint32_t length = updates[number].length;
    uint32_t start = 0x40U;
    uint32_t end = 0;
    uint32_t mask =
        updates[number].size == 4 ? 0xFFFFFFFEU : (1U << 8U * updates[number].size) - 2U;
    GuestRegs regs = {.ebx = 0x100U, .esi = 1};
    CpuEvent event;

    memcpy(&memory[CODE_AT], updates[number].code, length);
    memcpy(&memory[CODE_AT + length], loop_end, sizeof(loop_end));
    memory[CODE_AT + length + 2U] = (uint8_t) (0U - (length + 3U));
    memcpy(&memory[updates[number].at], &start, sizeof(start));
    tiny386_engine.changed(processor, CODE_AT, ENGINE_PAGE_SIZE);
    other.at = updates[number].at;
    other.size = updates[number].size;
    other.sum = updates[number].sum;
    other.held = 0x1000U;
    other.came = 0;
    set_timer(SIGNAL_MICROSECONDS);
    while (other.came < SIGNALS) {
        regs.ecx = LOOPS;
        regs.eip = CODE_AT;
        regs.eflags = CPU_FLAG_INTERRUPT | 2U;
        regs.cs = USER_CODE;
        regs.ss = regs.ds = regs.es = USER_DATA;
        if (tiny386_engine.run(processor, NULL, &regs, MANY, &event) != EngineFaulted) {
            break;
        }
    }
    set_timer(0);
    host_expect_u32(what, regs.eip, CODE_AT + length + 3U);
    memcpy(&end, &memory[other.at], other.size);
    if (other.sum == 0) {
        /* Three numbers went round between the two and memory: none twice, none gone. */
        host_expect_u32(what, end | regs.ebx | other.held, start | 0x100U | 0x1000U);
        return;
    }
    host_expect_u32(what, end & mask, (start + other.came * other.sum) & mask);
}

/*
 * Eight bytes, whose halves are the same in every number that there is: one with
 * two others is half of an old one.
 */
#define COPY_AT (NUMBER_AT + 0x20U)
#define PAIR_AT (NUMBER_AT + 0x40U)
#define WHOLE_AT 28U
#define HALVES (((uint64_t) 1 << 32) + 1U)

static struct
{
    uint32_t came;
    uint32_t halves;
} eight;

static void change_eight(int number)
{
    uint64_t value = (uint64_t) (eight.came++ & 0xFFFFU) * HALVES;

    (void) number;
    memcpy(&memory[NUMBER_AT], &value, sizeof(value));
}

static void look_at_eight(int number)
{
    uint64_t value;

    (void) number;
    memcpy(&value, &memory[NUMBER_AT], sizeof(value));
    eight.came++;
    eight.halves += (uint32_t) value != value >> 32;
}

/* The numbers are those of a double that is not normal, or integers: what is loaded is stored. */
static void test_eight_bytes(EngineProcessor *processor, bool is_integer)
{
    const uint8_t load = is_integer ? 0xDF : 0xDD;
    const uint8_t store = load;
    const uint8_t from = is_integer ? 0x2D : 0x05;
    const uint8_t to = is_integer ? 0x3D : 0x1D;
    const uint8_t loads[] = {
        load,  from, 0x10, 0x20, 0, 0, /* 0: the number */
        store, to,   0x30, 0x20, 0, 0, /* 6: a copy of it */
        0xA1,  0x30, 0x20, 0,    0,    /* 12: mov eax, [the copy] */
        0x3B,  0x05, 0x34, 0x20, 0, 0, /* 17: cmp eax, [its other half] */
        0x75,  0x04,                   /* 23: jne 29 */
        0x49,  0x75, 0xE4,             /* 25: dec ecx; jnz 0 */
        0xF4,  0xF4,                   /* 28: hlt; hlt */
    };
    const uint8_t stores[] = {
        load,  from, 0x50, 0x20, 0, 0, /* 0: one */
        store, to,   0x10, 0x20, 0, 0, /* 6 */
        load,  from, 0x58, 0x20, 0, 0, /* 12: and another */
        store, to,   0x10, 0x20, 0, 0, /* 18 */
        0x49,  0x75, 0xE5,             /* 24: dec ecx; jnz 0 */
        0xF4,                          /* 27: hlt */
    };
    const uint64_t pair[2] = {0x1234U * HALVES, 0x4321U * HALVES};
    struct sigaction change = {.sa_handler = change_eight, .sa_flags = SA_RESTART};
    struct sigaction look = {.sa_handler = look_at_eight, .sa_flags = SA_RESTART};
    struct sigaction before;
    GuestRegs regs = {.eip = CODE_AT};
    CpuEvent event;

    memset(&memory[NUMBER_AT], 0, sizeof(uint64_t));
    memcpy(&memory[PAIR_AT], pair, sizeof(pair));
    for (uint32_t way = 0; way < 2; way++) {
        const char *what =
            way == 0 ? "a number of 64 bits that changes is loaded whole" : "and stored whole";
        uint32_t end = CODE_AT + (way == 0 ? WHOLE_AT : (uint32_t) sizeof(stores) - 1U);

        if (way == 0) {
            memcpy(&memory[CODE_AT], loads, sizeof(loads));
        } else {
            memcpy(&memory[CODE_AT], stores, sizeof(stores));
        }
        tiny386_engine.changed(processor, CODE_AT, ENGINE_PAGE_SIZE);
        eight.came = eight.halves = 0;
        sigaction(SIGALRM, way == 0 ? &change : &look, &before);
        set_timer(SIGNAL_MICROSECONDS);
        do {
            regs = (GuestRegs) {.ecx = LOOPS,
                                .eip = CODE_AT,
                                .eflags = CPU_FLAG_INTERRUPT | 2U,
                                .cs = USER_CODE,
                                .ss = USER_DATA,
                                .ds = USER_DATA,
                                .es = USER_DATA};
            (void) tiny386_engine.run(processor, NULL, &regs, MANY, &event);
        } while (eight.came < SIGNALS && regs.eip == end);
        set_timer(0);
        sigaction(SIGALRM, &before, NULL);
        host_expect_u32(what, regs.eip, end);
        host_expect_u32(what, eight.halves, 0);
    }
}

void test_engine_updates(void)
{
    struct sigaction action = {.sa_handler = come_between, .sa_flags = SA_RESTART};
    struct sigaction before;
    EngineProcessor *processor;

    memory = mmap(NULL, MEMORY_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    host_expect("the guest's memory", memory != MAP_FAILED);
    entries[3] = FLAT_CODE;
    entries[4] = FLAT_DATA;
    /* One that asks about each page, and one that has the program's memory at hand. */
    for (uint32_t way = 0; way < 2; way++) {
        const EngineHost host = {.base = memory,
                                 .page = page,
                                 .own_from = OWN_AT,
                                 .own_size = way == 0 ? 0 : ENGINE_PAGE_SIZE};

        processor = tiny386_engine.make(&host);
        host_expect("a processor", processor != NULL);
        tiny386_engine.system(processor, entries, ENTRIES);
        sigaction(SIGALRM, &action, &before);
        for (size_t number = 0; number < sizeof(updates) / sizeof(updates[0]); number++) {
            test_update(processor, number);
        }
        sigaction(SIGALRM, &before, NULL);
        test_eight_bytes(processor, true);
        test_eight_bytes(processor, false);
        tiny386_engine.end(processor);
    }
    munmap(memory, MEMORY_SIZE);
}
