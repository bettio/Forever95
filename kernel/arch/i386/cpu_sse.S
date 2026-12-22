/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The SSE registers for programs, where the CPU has them (ADR-661). A program
 * can use them only once CR4.OSFXSR says that the system keeps them for each
 * thread, which FXSAVE and FXRSTOR do, the x87's state with them. The kernel
 * itself never uses them. CPUID, CR4 and the two came after the 80386: CPUID
 * runs only once EFLAGS.ID has been seen to change, and the others only where
 * CPUID reports SSE and FXSAVE. tools/audit_i386.py allows them inside the
 * cpu_sse_ functions alone.
 *
 * Introduced in Windows 98; not in Windows 95.
 */

#define EFLAGS_ID 0x00200000
/* FXSR, bit 24, and SSE, bit 25. */
#define CPUID_EDX_FXSR_SSE 0x03000000
#define CR4_OSFXSR 0x00000200

.section .text

/* bool cpu_sse_reported(void) */
.globl cpu_sse_reported
.type cpu_sse_reported, @function
cpu_sse_reported:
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
    andl $CPUID_EDX_FXSR_SSE, %edx
    cmpl $CPUID_EDX_FXSR_SSE, %edx
    sete %al
    ret

.Lno_leaf:
    popl %ebx
.Lnot_reported:
    xorl %eax, %eax
    ret
.size cpu_sse_reported, . - cpu_sse_reported

/* void cpu_sse_enable(void): only where cpu_sse_reported said so, as the rest here. */
.globl cpu_sse_enable
.type cpu_sse_enable, @function
cpu_sse_enable:
    movl %cr4, %eax
    orl $CR4_OSFXSR, %eax
    movl %eax, %cr4
    ret
.size cpu_sse_enable, . - cpu_sse_enable

/*
 * void cpu_sse_save(void *state)
 *
 * FNINIT after it, because FXSAVE leaves the x87 as it was, and on some CPUs
 * FXRSTOR leaves alone where the last x87 instruction was: the next thread
 * would read this one's.
 */
.globl cpu_sse_save
.type cpu_sse_save, @function
cpu_sse_save:
    movl 4(%esp), %eax
    fxsave (%eax)
    fninit
    ret
.size cpu_sse_save, . - cpu_sse_save

/* void cpu_sse_restore(const void *state) */
.globl cpu_sse_restore
.type cpu_sse_restore, @function
cpu_sse_restore:
    movl 4(%esp), %eax
    fxrstor (%eax)
    ret
.size cpu_sse_restore, . - cpu_sse_restore
