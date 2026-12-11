/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * INT 2Fh in Windows 95's DOS box (ADR-311), and DOS's few calls about drives
 * and code pages that EDIT and the MS-DOS utilities make. Portable; DOSHOST
 * only.
 */

#ifndef _VMHOST_MULTIPLEX_H_
#define _VMHOST_MULTIPLEX_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    /* 168Eh's titles: the program's, its name until it sets one, and the VM's. */
    char app_title[80];
    char vm_title[80];
} DosMultiplex;

typedef enum
{
    MultiplexAnswered,
    /* 1680h: the program gives up its time slice; the host idles. */
    MultiplexIdle,
    /* 168Eh set a title, which the host shows. */
    MultiplexTitled,
    MultiplexNotOurs
} multiplex_call_t;

/**
 * @brief The program's name for its title, and 0502h's messages laid in the ROM's segment
 *
 * @return false when the guest's memory could not be written
 */
bool multiplex_start(DosMultiplex *multiplex, Vm *vm, const char *name);

/** @brief INT 2Fh */
multiplex_call_t multiplex_call(DosMultiplex *multiplex, Vm *vm, GuestRegs *regs);

/** @brief INT 21h 4408h, 4409h and 6601h: false for any other call */
bool multiplex_dos_call(Vm *vm, GuestRegs *regs);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_MULTIPLEX_H_ */
