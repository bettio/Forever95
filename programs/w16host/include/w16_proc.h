/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Procedures across widths (ADR-282). USER32 calls every procedure as a 32-bit
 * one: a 16-bit window, dialog or timer procedure is given to it as a 32-bit
 * thunk of the host's, one a procedure and kind, which calls the 16-bit
 * procedure on the task's stack. 16-bit code calls every procedure as a 16-bit
 * one: a 32-bit procedure (a system class's, another window's) is given to it
 * as an entry of the host's THUNK block, which calls the 32-bit procedure
 * through CallWindowProcA. A thunk handed back is unwrapped, so a procedure
 * never wears two. While the task has a WH_CALLWNDPROC hook, its windows'
 * 32-bit procedures stand behind thunks as well, which show the hook what is
 * sent before the procedure has it (hook16.c). Slots are never freed
 * (PROVISIONAL).
 */

#ifndef _W16HOST_W16_PROC_H_
#define _W16HOST_W16_PROC_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    W16ProcWindow,
    W16ProcDialog,
    W16ProcTimer,
    /* A 32-bit window procedure, what it is sent shown to a hook first. */
    W16ProcShown
} w16_proc_t;

/* The 16-bit procedures USER32 may call, and the 32-bit ones 16-bit code may. */
#define W16_PROCS32 256U
#define W16_PROCS16 256U
/* The THUNK block's entry past them, which a routine told of a fault returns to (told16.c). */
#define W16_ENTRY_FAULT_BACK W16_PROCS16

/*
 * The THUNK block's module number in an entry's index: the last of the sixteen
 * its four bits can name, so that system modules are appended below it.
 */
#define W16_ENTRY_THUNKS 15U

typedef struct
{
    /* The 16-bit procedure, 0 for a free slot; a 32-bit one is there as its THUNK entry. */
    uint32_t far16;
    uint8_t kind;
} W16Proc32;

#ifdef __cplusplus
}
#endif

#endif
