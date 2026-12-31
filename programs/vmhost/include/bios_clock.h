/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The BIOS's clock, INT 1Ah, as DOSHOST and W16HOST both answer it: a count
 * of ticks from midnight on, 18.2065 a second, and the clock chip's date and
 * time in BCD. All of it is DOS's own time, as Windows 95 has it for a DOS
 * box and for a Windows program alike, a chip that was set aside (bios_clock.c):
 * one that sets the count sets the PC's time (run.dos_setclock, run.w16_clocks).
 * A DOS program can read the count in the BIOS's data area as well, and there
 * the two are one. Portable C.
 */

#ifndef _VMHOST_BIOS_CLOCK_H_
#define _VMHOST_BIOS_CLOCK_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "dos.h"

#ifdef __cplusplus
extern "C" {
#endif

/* A day's ticks. */
#define BIOS_DAY_TICKS 0x001800B0U

/** @brief The tick count @p milliseconds past midnight */
uint32_t bios_ticks_of(uint32_t milliseconds);

/** @brief The tick count at @p time's hour to hundredths */
uint32_t bios_ticks_at(const DosTime *time);

/** @brief The time of day at which the count is @p ticks, into @p time's hour to hundredths */
void bios_time_of(uint32_t ticks, DosTime *time);

/**
 * @brief INT 1Ah with @p regs, by the time that @p os tells and, for a count set, takes
 *
 * AL is 0 with the count: a host that keeps the BIOS's data area knows
 * whether a day went past.
 *
 * @return false for a function not built
 */
bool bios_clock_call(const DosOs *os, void *context, GuestRegs *regs);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_BIOS_CLOCK_H_ */
