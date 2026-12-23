/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Extended memory in Windows 95's DOS box (ADR-335): the driver of the
 * eXtended Memory Specification 3.00 that INT 2Fh 4310h names, whose entry is
 * in the ROM (machine.c). Portable, over the memory the CPU interface's
 * backend gives; DOSHOST only.
 */

#ifndef _VMHOST_XMS_H_
#define _VMHOST_XMS_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Windows 95's box has this many handles, and the forty-fourth block has none (D3XMS). */
#define XMS_HANDLES 43U
/* The limit of a program whose settings give none. */
#define XMS_NO_LIMIT 0xFFFFFFFFU

typedef struct
{
    bool taken;
    /* Where its bytes are, for the backend: 0 for a block of none. */
    uint32_t linear;
    uint32_t kilobytes;
} XmsBlock;

typedef struct
{
    XmsBlock blocks[XMS_HANDLES];
    /* The kilobytes the program's settings let it have at most, or XMS_NO_LIMIT. */
    uint32_t limit;
    /* The A20 line's openings not closed yet, and whether 03h's is one of them. */
    uint32_t a20_openings;
    bool a20_global;
} DosXms;

/** @brief No block taken, the A20 line open as DOS opened it, @p limit kilobytes to give at most */
void xms_start(DosXms *xms, uint32_t limit);

/**
 * @brief The driver's entry, called: the function in AH, its answer in @p regs
 *
 * AX is 1 for a call that did it, and 0, with the error in BL, for one that
 * did not.
 */
void xms_call(DosXms *xms, Vm *vm, GuestRegs *regs);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_XMS_H_ */
