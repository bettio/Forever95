/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* What INT 21h's calls share: their answers, and paths read from the program's memory. */
#ifndef _VMHOST_DOS_CALLS_H_
#define _VMHOST_DOS_CALLS_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

#define DOS_OFFSET_MASK 0xFFFFU
#define DOS_HIGH_WORDS 0xFFFF0000U
#define DOS_CARRY 0x0001U
/* The longest path a call reads, its NUL included. */
#define DOS_PATH_SIZE 128U

static inline void dos_set_word(uint32_t *reg, uint16_t value)
{
    *reg = (*reg & DOS_HIGH_WORDS) | value;
}

static inline cpu_next_t dos_succeed(GuestRegs *regs)
{
    regs->eflags &= ~(uint32_t) DOS_CARRY;

    return CpuGoOn;
}

/* DOS's failure: the error in AX, the carry set. */
static inline cpu_next_t dos_fail(GuestRegs *regs, uint16_t error)
{
    dos_set_word(&regs->eax, error);
    regs->eflags |= DOS_CARRY;

    return CpuGoOn;
}

/* The NUL-ended text at @p segment : @p offset, at most @p size bytes with its NUL. */
static inline bool dos_text_at(Vm *vm, uint16_t segment, uint32_t offset, char *text,
                               uint32_t size)
{
    for (uint32_t at = 0; at < size; at++) {
        char c;

        if (!cpu_read(vm, segment, (offset + at) & DOS_OFFSET_MASK, &c, 1)) {
            return false;
        }
        text[at] = c;
        if (c == '\0') {
            return true;
        }
    }

    return false;
}

/* The NUL-ended path at @p segment : @p offset, at most DOS_PATH_SIZE bytes with its NUL. */
static inline bool dos_path_at(Vm *vm, uint16_t segment, uint32_t offset, char *path)
{
    for (uint32_t at = 0; at < DOS_PATH_SIZE; at++) {
        uint8_t c = 0;

        if (!cpu_read(vm, segment, (offset + at) & DOS_OFFSET_MASK, &c, 1)) {
            return false;
        }
        path[at] = (char) c;
        if (c == 0) {
            return true;
        }
    }

    return false;
}

/**
 * @brief dos_path_at's path as the calls from before long names take it: each
 *        part in capitals, cut to eight characters and three after its dot
 */
bool dos_name_at(Vm *vm, uint16_t segment, uint32_t offset, char *path);

#endif /* _VMHOST_DOS_CALLS_H_ */
