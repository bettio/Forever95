/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

.section .text

/*
 * trap_return()'s place in a kernel with W32HOST (engine.c): the frame at ESP is
 * looked at once more before it is left through. It is jumped to, as that is,
 * so there is nothing on the stack below the frame.
 */
.globl __wrap_trap_return
.type __wrap_trap_return, @function
__wrap_trap_return:
    pushl %esp
    call engine_enter
    addl $4, %esp
    jmp __real_trap_return
.size __wrap_trap_return, . - __wrap_trap_return
