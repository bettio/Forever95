/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * VME off at boot (ADR-400). A DOS memory manager that handed the machine
 * over through VCPI may have left CR4.VME or PVI on, and with them INT n,
 * CLI and STI in virtual-8086 mode no longer reach the kernel's monitor.
 * CPUID and CR4 came after the 80386: CPUID runs only once EFLAGS.ID has been
 * seen to change, and CR4 is touched only where CPUID reports VME.
 * tools/audit_i386.py allows the two inside the cpu_vme_ functions alone.
 */

#define EFLAGS_ID 0x00200000
#define CPUID_EDX_VME 0x00000002
#define CR4_VME_PVI 0x00000003

#define CPU_VME_ABSENT 1
#define CPU_VME_WAS_OFF 2
#define CPU_VME_TURNED_OFF 3

.section .text

/* bool cpu_vme_reported(void) */
.globl cpu_vme_reported
.type cpu_vme_reported, @function
cpu_vme_reported:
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
    testl $CPUID_EDX_VME, %edx
    setnz %al
    ret

.Lno_leaf:
    popl %ebx
.Lnot_reported:
    xorl %eax, %eax
    ret
.size cpu_vme_reported, . - cpu_vme_reported

/* cpu_vme_t cpu_vme_off(void) */
.globl cpu_vme_off
.type cpu_vme_off, @function
cpu_vme_off:
    call cpu_vme_reported
    testl %eax, %eax
    jz .Labsent
    movl %cr4, %eax
    testl $CR4_VME_PVI, %eax
    jz .Lwas_off
    andl $~CR4_VME_PVI, %eax
    movl %eax, %cr4
    movl $CPU_VME_TURNED_OFF, %eax
    ret

.Lwas_off:
    movl $CPU_VME_WAS_OFF, %eax
    ret

.Labsent:
    movl $CPU_VME_ABSENT, %eax
    ret
.size cpu_vme_off, . - cpu_vme_off
