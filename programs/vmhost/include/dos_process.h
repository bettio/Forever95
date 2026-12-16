/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DOS's programs inside one DOS box (ADR-323): EXEC, a program's end, and
 * the code its parent reads. Portable C over the CPU interface, DOS's files
 * and its memory, tested on the host with the fake backend; DOSHOST only,
 * since a 16-bit Windows task starts programs through KERNEL.
 */

#ifndef _VMHOST_DOS_PROCESS_H_
#define _VMHOST_DOS_PROCESS_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "dos.h"
#include "dos_memory.h"

#ifdef __cplusplus
extern "C" {
#endif

/* How a program ended, as 4Dh's AH says. */
#define DOS_END_NORMAL 0U
#define DOS_END_BREAK 1U
#define DOS_END_CRITICAL 2U
#define DOS_END_RESIDENT 3U

typedef struct
{
    /* The program the box was started for, whose end is the box's. */
    uint16_t root;
    /* 4Dh's answer: the last child's code in the low byte, how it ended in the high; read once. */
    uint16_t returned;
} DosProcesses;

/** @brief The box's first program is the one whose PSP is @p root */
void dos_process_start(DosProcesses *processes, uint16_t root);

/**
 * @brief An INT 21h call: its caller's stack kept in its PSP, as DOS keeps
 *        it, and the calls that start and end programs answered
 *
 * @return Whether @p regs asked one of them, with what the run does next
 */
bool dos_process_call(DosProcesses *processes, Vm *vm, Dos *dos, DosMemory *memory, GuestRegs *regs,
                      cpu_next_t *next_out);

/**
 * @brief The current program ends with @p code, as @p how says
 *
 * Its parent goes on where its EXEC was made, or the box's first program
 * ends the box: CpuStop, with Dos's ended and exit_code set.
 */
cpu_next_t dos_process_end(DosProcesses *processes, Vm *vm, Dos *dos, DosMemory *memory,
                           GuestRegs *regs, uint8_t code, uint8_t how);

/**
 * @brief The current program ends with @p code and stays resident, its PSP's
 *        block kept at @p paragraphs, its handles open (31h, INT 27h)
 */
cpu_next_t dos_process_keep(DosProcesses *processes, Vm *vm, Dos *dos, DosMemory *memory,
                            GuestRegs *regs, uint8_t code, uint16_t paragraphs);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_DOS_PROCESS_H_ */
