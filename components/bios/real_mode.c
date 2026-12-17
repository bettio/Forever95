/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Calling the machine's own BIOS from a component (ADR-401). Its code runs in
 * virtual-8086 mode in the BIOS's megabyte, which the start list gives one
 * component: a stub, INT n then HLT, on a stack under it. The monitor ends
 * the run at each INT n, which is taken here as a processor in real mode
 * takes it, through the real interrupt table; the stub's HLT is the call's
 * end. The megabyte is at linear 0, so it is reached by string moves, never
 * through a C pointer that could be null.
 */

#include "real_mode.h"

#include <stddef.h>
#include <stdbool.h>

#define STACK_TOP REAL_MODE_STUB
#define OFFSET_MASK 0xFFFFU
/* Where DOS memory managers put upper memory blocks, above the video BIOS and below the system's.
 */
#define UPPER_MEMORY_FIRST 0xC8000U
#define UPPER_MEMORY_END 0xF0000U
#define EVENTS_MAX 0x10000U

#define OPCODE_INT 0xCDU
#define OPCODE_HLT 0xF4U
#define OPCODE_OPERAND_SIZE 0x66U
#define OPCODE_IN_DX_BYTE 0xECU
#define OPCODE_IN_DX_WORD 0xEDU
#define OPCODE_OUT_DX_BYTE 0xEEU
#define OPCODE_OUT_DX_WORD 0xEFU

/*
 * QEMU's and Bochs's debug console, where SeaBIOS's video BIOS writes its
 * log: past the 0x400 ports a TSS map holds, so never the component's.
 * Nothing answers there unless a console is attached: an OUT is dropped and
 * an IN reads all ones, as on a machine with none.
 */
#define DEBUG_CONSOLE_PORT 0x402U

void real_mode_read(uint32_t linear, void *out, uint32_t count)
{
    __asm__ __volatile__("rep movsb" : "+S"(linear), "+D"(out), "+c"(count) : : "memory");
}

void real_mode_write(uint32_t linear, const void *in, uint32_t count)
{
    __asm__ __volatile__("rep movsb" : "+S"(in), "+D"(linear), "+c"(count) : : "memory");
}

static uint32_t linear_of(uint16_t segment, uint16_t offset)
{
    return ((uint32_t) segment << 4) + offset;
}

/* Into the handler the table names, FLAGS, CS and IP on the stack, IF and TF off, as INT does. */
static bool reflect(BiosRun *run, RealModeTrace *trace)
{
    uint32_t vector = run->vector & 0xFFU;
    uint16_t target[2];

    real_mode_read(vector * 4U, target, sizeof(target));

    uint32_t handler = linear_of(target[1], target[0]);

    if (trace != NULL) {
        trace->interrupts[vector]++;
    }
    if (handler >= UPPER_MEMORY_FIRST && handler < UPPER_MEMORY_END) {
        if (trace != NULL) {
            trace->refused = vector;
        }
        return false;
    }

    uint16_t frame[3] = {(uint16_t) run->eip, run->cs, (uint16_t) run->eflags};
    uint16_t sp = (uint16_t) ((run->esp & OFFSET_MASK) - sizeof(frame));

    real_mode_write(linear_of(run->ss, sp), frame, sizeof(frame));
    run->esp = (run->esp & ~OFFSET_MASK) | sp;
    run->eflags &= ~(BIOS_EFLAGS_INTERRUPTS | BIOS_EFLAGS_TRAP);
    run->cs = target[1];
    run->eip = target[0];

    return true;
}

/* An IN or OUT through DX to the debug console, done as nothing would answer it. */
static bool absent_port(BiosRun *run)
{
    uint8_t bytes[2];

    if (run->address != DEBUG_CONSOLE_PORT) {
        return false;
    }
    real_mode_read(linear_of(run->cs, (uint16_t) run->eip), bytes, sizeof(bytes));

    bool wide = bytes[0] == OPCODE_OPERAND_SIZE;

    switch (bytes[wide ? 1 : 0]) {
    case OPCODE_IN_DX_BYTE:
        run->eax |= 0xFFU;
        break;
    case OPCODE_IN_DX_WORD:
        run->eax |= wide ? 0xFFFFFFFFU : 0xFFFFU;
        break;
    case OPCODE_OUT_DX_BYTE:
    case OPCODE_OUT_DX_WORD:
        break;
    default:
        return false;
    }
    run->eip = (run->eip & ~OFFSET_MASK) | ((run->eip + (wide ? 2U : 1U)) & OFFSET_MASK);

    return true;
}

static void start_at_stub(BiosRun *run)
{
    run->cs = 0;
    run->eip = REAL_MODE_STUB;
    run->ss = 0;
    run->esp = STACK_TOP;
    run->eflags = BIOS_EFLAGS_INTERRUPTS;
}

real_mode_result_t real_mode_interrupt(uint8_t vector, BiosRun *run, uint32_t milliseconds,
                                       RealModeTrace *trace)
{
    const uint8_t stub[] = {OPCODE_INT, vector, OPCODE_HLT};

    real_mode_write(REAL_MODE_STUB, stub, sizeof(stub));
    start_at_stub(run);

    for (uint32_t events = 0; events < EVENTS_MAX; events++) {
        switch (forever95_bios_run(run, milliseconds)) {
        case BIOS_EVENT_INTERRUPT:
            if (!reflect(run, trace)) {
                return RealModeUpperMemory;
            }
            continue;
        case BIOS_EVENT_HALT:
            /* The run ends with IP past the HLT. */
            return run->cs == 0 && run->eip == REAL_MODE_STUB + sizeof(stub) ? RealModeDone
                                                                             : RealModeHalted;
        case BIOS_EVENT_PORT:
            if (absent_port(run)) {
                continue;
            }
            return RealModePort;
        case BIOS_EVENT_FAULT:
            return RealModeFault;
        case BIOS_EVENT_STOPPED:
            return RealModeTimeOut;
        default:
            return RealModeNotRun;
        }
    }

    return RealModeTooLong;
}

uint32_t real_mode_run_code(const uint8_t *code, uint32_t size, BiosRun *run, uint32_t milliseconds)
{
    real_mode_write(REAL_MODE_STUB, code, size);
    start_at_stub(run);

    return forever95_bios_run(run, milliseconds);
}
