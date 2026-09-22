/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "trap_frame.h"

.section .text

/*
 * The frame returns to ring 3, so the iret takes all five of the CPU's words,
 * the program's stack among them, and nothing else has to be arranged: this
 * is the same way out as the common exception path's.
 */
.globl trap_return
.type trap_return, @function
trap_return:
    popl %gs
    popl %fs
    popl %es
    popl %ds
    popa

    /* The vector number and the error code. */
    addl $(TRAP_FRAME_EIP - TRAP_FRAME_VECTOR), %esp
    iret
.size trap_return, . - trap_return
