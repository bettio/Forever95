/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The cpu.vme_off suite's view of CR4 (ADR-400): it sets VME and PVI as a DOS
 * memory manager may leave them, and reads them back. Called only where
 * cpu_vme_reported() says the CPU has them; the cpu_vme_ prefix is what lets
 * the i386 audit through.
 */

#define CR4_VME_PVI 0x00000003

.section .text

/* void cpu_vme_on_for_test(void) */
.globl cpu_vme_on_for_test
.type cpu_vme_on_for_test, @function
cpu_vme_on_for_test:
    movl %cr4, %eax
    orl $CR4_VME_PVI, %eax
    movl %eax, %cr4
    ret
.size cpu_vme_on_for_test, . - cpu_vme_on_for_test

/* uint32_t cpu_vme_cr4_for_test(void) */
.globl cpu_vme_cr4_for_test
.type cpu_vme_cr4_for_test, @function
cpu_vme_cr4_for_test:
    movl %cr4, %eax
    ret
.size cpu_vme_cr4_for_test, . - cpu_vme_cr4_for_test
