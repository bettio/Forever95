/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A component's first instruction. The kernel gives it its stack and memory
 * already zeroed, as Microkit's loader does, so there is nothing to do but
 * call main, which never returns; if it ever did, the component would end
 * on the trap below rather than run on into whatever follows.
 */

    .section .text.start, "ax"
    .globl _start
    .type _start, @function
_start:
    call main
    ud2
