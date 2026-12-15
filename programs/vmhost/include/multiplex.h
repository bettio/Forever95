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

/* A title as 168Eh takes and gives one, with its terminator. */
#define MULTIPLEX_TITLE_SIZE 80U

typedef struct
{
    /*
     * 168Eh's titles, the application's and the virtual machine's. A program
     * started in a window of its own finds the window's title as the virtual
     * machine's and no application's (D2APP); one run as a child in another's
     * virtual machine finds its name as the application's and no virtual
     * machine's (D1MPLX in its starter's console, D2APP given handles).
     */
    char app_title[MULTIPLEX_TITLE_SIZE];
    char vm_title[MULTIPLEX_TITLE_SIZE];
    /*
     * 168Fh's close command: whether the program takes it, whether its
     * window's close box was used since (set by the host, from another
     * thread), and whether the program said it would end.
     */
    bool close_aware;
    volatile bool close_asked;
    bool close_acknowledged;
} DosMultiplex;

typedef enum
{
    MultiplexAnswered,
    /* 1680h: the program gives up its time slice; the host idles. */
    MultiplexIdle,
    /* 168Eh set a title, which the host shows. */
    MultiplexTitled,
    /* 168Fh DX=0001: the program takes the close command; the host listens for its close box. */
    MultiplexCloseAware,
    MultiplexNotOurs
} multiplex_call_t;

/**
 * @brief The two titles the program starts with, and 0502h's messages laid in the ROM's segment
 *
 * @return false when the guest's memory could not be written
 */
bool multiplex_start(DosMultiplex *multiplex, Vm *vm, const char *app_title, const char *vm_title);

/** @brief INT 2Fh */
multiplex_call_t multiplex_call(DosMultiplex *multiplex, Vm *vm, GuestRegs *regs);

/** @brief INT 21h 4408h, 4409h, 440Ch, 6502h, 6504h, 6506h, 6507h and 6601h: false for any other call */
bool multiplex_dos_call(Vm *vm, GuestRegs *regs);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_MULTIPLEX_H_ */
