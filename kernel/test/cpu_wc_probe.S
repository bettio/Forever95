/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * For the card memory's suite (ADR-785): a model-specific register written, so
 * that the suite can lay the range registers out as another firmware does, only
 * on a CPU that has the register; and CPUID leaf 1's ECX, read apart from
 * cpu_wc_identify, only where cpu_tsc_leaf1_edx_for_test had an answer. Named
 * cpu_wc_ for the instruction audit's exception.
 */

.section .text

/* uint32_t cpu_wc_leaf1_ecx_for_test(void) */
.globl cpu_wc_leaf1_ecx_for_test
.type cpu_wc_leaf1_ecx_for_test, @function
cpu_wc_leaf1_ecx_for_test:
    pushl %ebx
    movl $1, %eax
    cpuid
    movl %ecx, %eax
    popl %ebx
    ret
.size cpu_wc_leaf1_ecx_for_test, . - cpu_wc_leaf1_ecx_for_test

/* void cpu_wc_msr_write_for_test(uint32_t msr, uint64_t value) */
.globl cpu_wc_msr_write_for_test
.type cpu_wc_msr_write_for_test, @function
cpu_wc_msr_write_for_test:
    movl 4(%esp), %ecx
    movl 8(%esp), %eax
    movl 12(%esp), %edx
    wrmsr
    ret
.size cpu_wc_msr_write_for_test, . - cpu_wc_msr_write_for_test
