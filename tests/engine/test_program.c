/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A whole 32-bit program (guest/sums.c), run by an engine and by this
 * machine's own processor. It says an answer a line by INT 21h, and all of
 * them have to be the same from both: whole numbers, strings, and what the x87
 * makes of a program set to a double's precision. What they have to be is
 * written here too, for a machine whose processor cannot say it.
 */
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

#define CODE CPU_SELECTOR(20)
#define DATA CPU_SELECTOR(21)
#define STACK_TOP 0x00020000U
#define STRETCH 1000000U
#define STRETCHES_MOST 100
#define STOPS_MOST 100

#define GENERAL_PROTECTION 13U
#define INT_21_ERROR 0x010AU
#define INT_SIZE 2U
#define FUNCTION_WRITE 0x40U
#define FUNCTION_END 0x4CU
#define EXIT_CODE 0x2AU

/* clang-format off */
static const char expected[] =
    "primes 0000029D\n"
    "sum 00179F68\n"
    "mixed 59E18FFA\n"
    "sorted 7933BC5D\n"
    "wrong 00000000\n"
    "high 74C7E2F3\n"
    "low E04AD23B\n"
    "up 7C9E9AD8\n"
    "left 000003FE\n"
    "down F5B0109B\n"
    "same 0000029A\n"
    "length 0000000D\n"
    "differs 00000009\n"
    "squares 3FFA476C37D8993F\n"
    "root 3FF6A09E667F3BCC\n"
    "fsqrt 3FF6A09E667F3BCD\n"
    "narrow 4099A9BFA0000000\n"
    "whole 0015944C\n"
    "compared 80F18C20\n"
    "matrix C0B48BAAAAAAAAAA\n";
/* clang-format on */

static uint8_t engine_memory[NATIVE_SIZE];
static CpuDescriptor table[CPU_SELECTORS];
static EngineProcessor *processor;

static engine_page_t page(void *context, uint32_t linear, uint8_t **place_out)
{
    uint32_t at = linear - NATIVE_BASE;

    (void) context;
    if (at >= NATIVE_SIZE) {
        return EnginePageNone;
    }
    *place_out = &engine_memory[at];

    return EnginePageWrite;
}

static void by_engine(GuestRegs *regs, CpuEvent *event)
{
    for (int stretch = 0; stretch < STRETCHES_MOST; stretch++) {
        if (tiny386_engine.run(processor, table, regs, STRETCH, event) == EngineFaulted) {
            return;
        }
    }
    event->vector = NATIVE_ENDLESS;
}

/* What the program said in @p memory, run by @p run; false unless it ended as it should. */
static bool said(uint8_t *memory, void (*run)(GuestRegs *, CpuEvent *), char *text, size_t size)
{
    GuestRegs regs = {.esp = STACK_TOP, .cs = CODE, .ss = DATA, .ds = DATA, .es = DATA};
    size_t length = 0;

    text[0] = '\0';
    for (int stop = 0; stop < STOPS_MOST; stop++) {
        CpuEvent event = {0, 0, 0};

        run(&regs, &event);
        if (event.vector != GENERAL_PROTECTION || event.error != INT_21_ERROR) {
            printf("stopped by %u, error %X, at %X\n", event.vector, event.error, regs.eip);
            return false;
        }
        regs.eip += INT_SIZE;
        if ((regs.eax >> 8) == FUNCTION_END) {
            return (regs.eax & 0xFFU) == EXIT_CODE;
        }
        if ((regs.eax >> 8) != FUNCTION_WRITE || regs.ecx >= size - length ||
            regs.edx >= NATIVE_SIZE - regs.ecx) {
            return false;
        }
        memcpy(&text[length], &memory[regs.edx], regs.ecx);
        length += regs.ecx;
        text[length] = '\0';
    }

    return false;
}

void test_engine_program(const char *path)
{
    static char text[2][2048];
    static uint8_t program[NATIVE_CODE_SIZE];
    FILE *file = fopen(path, "rb");
    size_t size = file != NULL ? fread(program, 1, sizeof(program), file) : 0;
    uint8_t *native_memory = native_start();

    if (file != NULL) {
        fclose(file);
    }
    host_expect("the program", size != 0 && size < sizeof(program));
    table[CPU_SELECTOR_INDEX(CODE)] =
        cpu_descriptor(NATIVE_BASE, NATIVE_CODE_SIZE - 1U, CpuSegmentCode32);
    table[CPU_SELECTOR_INDEX(DATA)] =
        cpu_descriptor(NATIVE_BASE, NATIVE_SIZE - 1U, CpuSegmentData32);

    memcpy(engine_memory, program, size);
    processor = tiny386_engine.make(&(EngineHost) {.base = engine_memory, .page = page});
    host_expect("a processor", processor != NULL);
    host_expect("the engine comes to the program's end",
                said(engine_memory, by_engine, text[0], sizeof(text[0])));
    tiny386_engine.end(processor);
    host_expect_string("what the program says", text[0], expected);

    if (native_memory == NULL) {
        printf("not run natively: this machine cannot\n");
        return;
    }
    host_expect("the program's segments",
                native_segment(CPU_SELECTOR_INDEX(CODE), table[CPU_SELECTOR_INDEX(CODE)]) &&
                    native_segment(CPU_SELECTOR_INDEX(DATA), table[CPU_SELECTOR_INDEX(DATA)]));
    memset(native_memory, 0, NATIVE_SIZE);
    memcpy(native_memory, program, size);
    host_expect("this processor comes to its end",
                said(native_memory, native_run, text[1], sizeof(text[1])));
    native_end();
    host_expect_string("and says the same", text[1], text[0]);
}
