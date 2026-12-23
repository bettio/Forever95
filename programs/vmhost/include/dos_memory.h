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

/**
 * @brief The machine's memory above 1 MB said in 52h's list, @p kilobytes or
 * as many as its word holds: MEM's total, whatever the program may still have
 */
bool dos_memory_extended(Vm *vm, uint32_t kilobytes);

/*
 * INT 21h's 34h, 48h, 49h, 4Ah, 52h, 58h and 5D06h for the program whose PSP is
 * @p owner: true when @p regs asked one of them, answered as DOS answers.
 */
bool dos_memory_call(Vm *vm, DosMemory *memory, uint16_t owner, GuestRegs *regs);

/**
 * @brief 48h's allocation for @p owner: false with DOS's error, and with the
 *        largest free block when there is not enough
 */
bool dos_memory_allocate(Vm *vm, const DosMemory *memory, uint16_t owner, uint16_t paragraphs,
                         uint16_t *block_out, uint16_t *largest_out, uint16_t *error_out);

/** @brief 4Ah's resize of @p block, as 4Ah answers it */
bool dos_memory_resize(Vm *vm, uint16_t block, uint16_t paragraphs, uint16_t *largest_out,
                       uint16_t *error_out);

/** @brief 49h's release of @p block */
bool dos_memory_release(Vm *vm, uint16_t block);

/** @brief @p block's size in paragraphs, as its header has it; false when it has none */
bool dos_memory_size(Vm *vm, uint16_t block, uint16_t *paragraphs_out);

/** @brief @p block's owner made @p owner, as EXEC gives a child its blocks */
bool dos_memory_own(Vm *vm, uint16_t block, uint16_t owner);

/** @brief Every block @p owner holds released, as DOS does at a program's end */
void dos_memory_release_owned(Vm *vm, const DosMemory *memory, uint16_t owner);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_DOS_MEMORY_H_ */
