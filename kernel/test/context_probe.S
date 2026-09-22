/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * void context_probe(KernelContext *from, const KernelContext *to,
 *                    uint32_t out[CONTEXT_PROBE_WORDS])
 *
 * Only assembly can say what the callee-saved registers held across a switch:
 * C code around the call would put its own values in them. Each gets a
 * pattern before the switch, and what comes back is stored for the test,
 * together with ESP either side of the call.
 */

.section .text

.globl context_probe
.type context_probe, @function
context_probe:
    pushl %ebp
    pushl %ebx
    pushl %esi
    pushl %edi

    /* Four saved registers and the return address sit above the arguments. */
    movl 20(%esp), %eax
    movl 24(%esp), %ecx
    movl 28(%esp), %edx
    pushl %edx

    movl $0x11111111, %ebx
    movl $0x22222222, %esi
    movl $0x33333333, %edi
    movl $0x44444444, %ebp
    movl %esp, 16(%edx)

    pushl %ecx
    pushl %eax
    call context_switch
    addl $8, %esp

    popl %edx
    movl %ebx, 0(%edx)
    movl %esi, 4(%edx)
    movl %edi, 8(%edx)
    movl %ebp, 12(%edx)
    leal -4(%esp), %eax
    movl %eax, 20(%edx)

    popl %edi
    popl %esi
    popl %ebx
    popl %ebp
    ret
.size context_probe, . - context_probe
