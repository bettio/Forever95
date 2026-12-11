/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DOS's memory in DOSHOST: the chain of arena headers in the program's low
 * megabyte, and INT 21h's calls that allocate, free and resize its blocks.
 * Portable C over the CPU interface, tested on the host with the fake
 * backend; the Win16 host keeps its memory its own way and links none of it.
 */

#ifndef _VMHOST_DOS_MEMORY_H_
#define _VMHOST_DOS_MEMORY_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Where 52h's list is, as Windows 95 had it; the chain's first header is the word before it. */
#define DOS_LIST_SEGMENT 0x00C9U
#define DOS_LIST_OFFSET 0x0026U

typedef struct
{
    /* The chain's first header. */
    uint16_t first;
    /* 58h's strategy: its low bits choose the fit, 0 first, 1 best, 2 last. */
    uint16_t strategy;
} DosMemory;

/* The chain starts at @p first: 52h's list is written to name it. */
bool dos_memory_start(Vm *vm, DosMemory *memory, uint16_t first);

/*
 * INT 21h's 48h, 49h, 4Ah, 52h and 58h for the program whose PSP is
 * @p owner: true when @p regs asked one of them, answered as DOS answers.
 */
bool dos_memory_call(Vm *vm, DosMemory *memory, uint16_t owner, GuestRegs *regs);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_DOS_MEMORY_H_ */
