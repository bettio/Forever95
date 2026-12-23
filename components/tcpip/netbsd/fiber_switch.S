/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * void fiber_switch(void **save, void *stack_pointer): the registers that a
 * function must keep go on the stack in use, its pointer to *save, and the
 * same comes back from the other stack, whose own call returns then. No
 * fiber uses the x87, so its state is nobody's.
 */

    .text
    .globl fiber_switch
    .type fiber_switch, @function
fiber_switch:
    pushl %ebp
    pushl %ebx
    pushl %esi
    pushl %edi
    movl 20(%esp), %eax
    movl 24(%esp), %edx
    movl %esp, (%eax)
    movl %edx, %esp
    popl %edi
    popl %esi
    popl %ebx
    popl %ebp
    ret
    .size fiber_switch, . - fiber_switch

/*
 * void *fiber_prepare(void *top, void (*entry)(void)): below top, no address
 * for entry to return to, since it never does, entry itself for the switch to
 * return to, and the four registers it takes back, all zero.
 */

    .globl fiber_prepare
    .type fiber_prepare, @function
fiber_prepare:
    movl 4(%esp), %eax
    movl 8(%esp), %edx
    xorl %ecx, %ecx
    movl %ecx, -4(%eax)
    movl %edx, -8(%eax)
    movl %ecx, -12(%eax)
    movl %ecx, -16(%eax)
    movl %ecx, -20(%eax)
    movl %ecx, -24(%eax)
    subl $24, %eax
    ret
    .size fiber_prepare, . - fiber_prepare
