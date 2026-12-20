/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The timestamp counter, where the CPU has one (ADR-416). Time read through
 * the PIT takes port accesses, and a virtual machine's monitor answers each
 * one; the counter is read without any. CPUID and RDTSC came after the
 * 80386: CPUID runs only once EFLAGS.ID has been seen to change, and RDTSC
 * only where CPUID reports the counter. tools/audit_i386.py allows the two
 * inside the cpu_tsc_ functions alone.
 */

#define EFLAGS_ID 0x00200000
#define CPUID_EDX_TSC 0x00000010

.section .text

/* bool cpu_tsc_reported(void) */
.globl cpu_tsc_reported
.type cpu_tsc_reported, @function
cpu_tsc_reported:
    /* A CPU without CPUID cannot change EFLAGS.ID. */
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
    jz .Lnot_reported

    pushl %ebx
    xorl %eax, %eax
    cpuid
    cmpl $1, %eax
    jb .Lno_leaf
    movl $1, %eax
    cpuid
    popl %ebx
    xorl %eax, %eax
    testl $CPUID_EDX_TSC, %edx
    setnz %al
    ret

.Lno_leaf:
    popl %ebx
.Lnot_reported:
    xorl %eax, %eax
    ret
.size cpu_tsc_reported, . - cpu_tsc_reported

/* uint64_t cpu_tsc_read(void): only where cpu_tsc_reported said there is one. */
.globl cpu_tsc_read
.type cpu_tsc_read, @function
cpu_tsc_read:
    rdtsc
    ret
.size cpu_tsc_read, . - cpu_tsc_read
