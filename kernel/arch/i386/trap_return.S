/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "trap_frame.h"

/* Every offset below is taken once the four segment slots have been popped. */
.set FRAME, TRAP_FRAME_EDI

.section .text

/*
 * An iret to ring 0 pops only EIP, CS and EFLAGS and stays on the current
 * stack, so those three are copied to just below the target stack, and the
 * address of that copy replaces the vector slot, which is the word popa
 * leaves ESP at. Popping it into ESP switches to the target stack with every
 * general register already restored, and the iret takes the copy. Nothing is
 * read below ESP at any point.
 *
 * Only a ring 0 target exists until programs run in ring 3, whose return is a
 * plain iret of the whole frame.
 */
.globl trap_return
.type trap_return, @function
trap_return:
    popl %gs
    popl %fs
    popl %es
    popl %ds

    movl (TRAP_FRAME_USER_ESP - FRAME)(%esp), %eax
    subl $12, %eax
    movl (TRAP_FRAME_EIP - FRAME)(%esp), %ecx
    movl %ecx, 0(%eax)
    movl (TRAP_FRAME_CS - FRAME)(%esp), %ecx
    movl %ecx, 4(%eax)
    movl (TRAP_FRAME_EFLAGS - FRAME)(%esp), %ecx
    movl %ecx, 8(%eax)
    movl %eax, (TRAP_FRAME_VECTOR - FRAME)(%esp)

    popa
    popl %esp
    iret
.size trap_return, . - trap_return
