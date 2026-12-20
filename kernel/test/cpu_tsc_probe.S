/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * For the counter's suites (ADR-416): CPUID leaf 1's EDX, read apart from
 * cpu_tsc_reported, so that a suite can hold that the timestamp counter's own
 * bit decides it. A CPU without CPUID, or without leaf 1, answers 0. Named
 * cpu_tsc_ for the instruction audit's exception.
 */

#define EFLAGS_ID 0x00200000

.section .text

/* uint32_t cpu_tsc_leaf1_edx_for_test(void) */
.globl cpu_tsc_leaf1_edx_for_test
.type cpu_tsc_leaf1_edx_for_test, @function
cpu_tsc_leaf1_edx_for_test:
    pushfl
    popl %eax
    movl %eax, %ecx
    xorl $EFLAGS_ID, %eax
    pushl %eax
    popfl
    pushfl
    popl %eax
    pushl %ecx
    popfl
    xorl %ecx, %eax
    testl $EFLAGS_ID, %eax
    jz .Lnone

    pushl %ebx
    xorl %eax, %eax
    cpuid
    cmpl $1, %eax
    jb .Lno_leaf
    movl $1, %eax
    cpuid
    movl %edx, %eax
    popl %ebx
    ret

.Lno_leaf:
    popl %ebx
.Lnone:
    xorl %eax, %eax
    ret
.size cpu_tsc_leaf1_edx_for_test, . - cpu_tsc_leaf1_edx_for_test
