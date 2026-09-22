/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel_context.h"

.section .text

/*
 * void context_switch(KernelContext *from, const KernelContext *to)
 *
 * The return address is taken off the stack before ESP is saved, so a context
 * resumed later lands on the instruction after its call with the stack exactly
 * as that call's caller left it. EAX, ECX and EDX are scratch under the C
 * calling convention and are not kept.
 */
.globl context_switch
.type context_switch, @function
context_switch:
    movl 4(%esp), %eax
    movl 8(%esp), %edx

    movl %edi, KERNEL_CONTEXT_EDI(%eax)
    movl %esi, KERNEL_CONTEXT_ESI(%eax)
    movl %ebx, KERNEL_CONTEXT_EBX(%eax)
    movl %ebp, KERNEL_CONTEXT_EBP(%eax)
    popl %ecx
    movl %esp, KERNEL_CONTEXT_ESP(%eax)
    movl %ecx, KERNEL_CONTEXT_EIP(%eax)

    movl KERNEL_CONTEXT_EDI(%edx), %edi
    movl KERNEL_CONTEXT_ESI(%edx), %esi
    movl KERNEL_CONTEXT_EBX(%edx), %ebx
    movl KERNEL_CONTEXT_EBP(%edx), %ebp
    movl KERNEL_CONTEXT_ESP(%edx), %esp
    jmp *KERNEL_CONTEXT_EIP(%edx)
.size context_switch, . - context_switch
