/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* STYLE EXCEPTION: the ABI's names, which the kernel builds from too. */

#ifndef FOREVER95_BIOS_RUN_H
#define FOREVER95_BIOS_RUN_H

#include <stdint.h>

/*
 * What COMPONENT_CALL_BIOS_RUN runs and hands back (ADR-401): the real-mode
 * registers, then what ended the run. The layout is the V86 monitor's own,
 * the one DOSHOST's runs use (ADR-270).
 */
typedef struct
{
    uint32_t eax, ebx, ecx, edx, esi, edi, ebp, esp, eip, eflags;
    uint16_t cs, ss, ds, es, fs, gs;
    /* INTERRUPT: the vector; FAULT: the exception; STOPPED: why. */
    uint32_t vector;
    uint32_t error;
    /* PORT: the port; FAULT, a page fault: the linear address. */
    uint32_t address;
} BiosRun;

#define BIOS_EVENT_NOT_RUN 0U
#define BIOS_EVENT_INTERRUPT 1U
#define BIOS_EVENT_PORT 2U
#define BIOS_EVENT_HALT 3U
#define BIOS_EVENT_FAULT 4U
#define BIOS_EVENT_STOPPED 5U

/* A STOPPED run's vector: its time ran out. */
#define BIOS_STOPPED_DEADLINE 1U

/* The flags real-mode code keeps, and its interrupt flag, which the monitor keeps virtual. */
#define BIOS_EFLAGS_CARRY 0x1U
#define BIOS_EFLAGS_TRAP 0x100U
#define BIOS_EFLAGS_INTERRUPTS 0x200U

/**
 * @brief The BIOS's megabyte at linear 0 (COMPONENT_CALL_BIOS_MEGABYTE)
 *
 * @return COMPONENT_BIOS_GIVEN, or why not
 */
uint32_t forever95_bios_megabyte(void);

/**
 * @brief Run real-mode code until an event or the time given (COMPONENT_CALL_BIOS_RUN)
 *
 * @return The BIOS_EVENT_ that ended it
 */
uint32_t forever95_bios_run(BiosRun *run, uint32_t milliseconds);

#endif
