/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DOSHOST's machine: the PC (pc.h) under its guest, the BIOS's code in a ROM
 * at F000:0200, and the callouts that end every event of the guest's with the
 * PC's work: the timer's ticks advanced, at most one interrupt delivered, the
 * next step's deadline and interrupt window set. Portable C over the CPU
 * interface; the time and the waiting are the host's (MachineClock).
 */

#ifndef _VMHOST_MACHINE_H_
#define _VMHOST_MACHINE_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "dos.h"
#include "pc.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Where the ROM's routines start: the 256 vector stubs are below it. */
#define MACHINE_ROM_SEGMENT 0xF000U
#define MACHINE_ROM_START 0x0200U

/* The host's time and its idle wait. */
typedef struct
{
    /* GetTickCount's time, in milliseconds. */
    uint32_t (*now)(void *context);
    /* Wait until @p until, or less: the guest is idle with its interrupts on. */
    void (*wait)(void *context, uint32_t until);
    void *context;
    /* Show what the guest drew, when it idles and at most once a tick otherwise; may be NULL. */
    void (*flush)(void *context);
} MachineClock;

typedef struct
{
    Pc pc;
    MachineClock clock;
    /* The timer's counts INT 08h has added toward the data area's next tick. */
    uint32_t counts;
    /* When the host was last asked to flush. */
    uint32_t flushed;
} Machine;

/* What serves the guest's events: DOS's callouts, each followed by the machine's work. */
extern const CpuCallouts machine_callouts;

/**
 * @brief Put the machine under @p vm's DOS program, which dos_start has set up
 *
 * The ROM written and INT 08h's and 1Ch's vectors pointed at it, the data
 * area's tick count set to @p ticks_since_midnight, the PC started, and @p vm
 * made timed with the machine's callouts. One machine a process.
 *
 * @return false when the guest's memory could not be written
 */
bool machine_start(Machine *machine, Vm *vm, GuestRegs *regs, const MachineClock *clock,
                   uint32_t ticks_since_midnight);

/** @brief A port of the PC's, as DosOs port_in answers: false for one it has none of */
bool machine_port_in(Machine *machine, uint16_t port, uint8_t *value_out);

/** @brief A port of the PC's, as DosOs port_out takes it: false for one it has none of */
bool machine_port_out(Machine *machine, uint16_t port, uint8_t value);

/**
 * @brief INT 1Ah: the data area's tick count, and the clock in BCD from @p time
 *
 * @return false for a function not built
 */
bool machine_time_call(Machine *machine, Vm *vm, GuestRegs *regs, const DosTime *time);

/**
 * @brief The BIOS's tick count for a time of day, 18.2065 a second, 1,573,040 a day
 *
 * @param milliseconds Since midnight
 */
uint32_t machine_ticks_of(uint32_t milliseconds);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_MACHINE_H_ */
