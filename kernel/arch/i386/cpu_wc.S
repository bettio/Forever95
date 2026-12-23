/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a CPU needs to write a display card's memory in groups, where it can
 * (ADR-785): the page attribute table, and the memory type range registers of
 * the CPUs where the table is missing or not enough. CPUID, RDMSR, WRMSR and
 * WBINVD came after the 80386: CPUID runs only once EFLAGS.ID has been seen to
 * change, and the others only where card_memory.c found what they reach in
 * CPUID's answer. tools/audit_i386.py allows them inside the cpu_wc_ functions
 * alone.
 */

#define EFLAGS_ID 0x00200000
#define CR0_NOT_WRITE_THROUGH 0x20000000
#define CR0_CACHE_DISABLE 0x40000000
/* The first variable range's base; its mask is the next register, and the pairs follow each other. */
#define MSR_RANGE_BASE 0x200
#define MSR_PAGE_ATTRIBUTES 0x277
#define TYPE_WRITE_COMBINING 0x01

.section .text

/* void cpu_wc_identify(CpuIdentity *out) */
.globl cpu_wc_identify
.type cpu_wc_identify, @function
cpu_wc_identify:
    pushl %ebx
    pushl %edi
    movl 12(%esp), %edi
    xorl %eax, %eax
    movl %eax, 0(%edi)
    movl %eax, 4(%edi)
    movl %eax, 8(%edi)
    movl %eax, 12(%edi)
    movl %eax, 16(%edi)
    movl %eax, 20(%edi)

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
    jz .Lidentified

    xorl %eax, %eax
    cpuid
    cmpl $1, %eax
    jb .Lidentified
    movl %ebx, 0(%edi)
    movl %edx, 4(%edi)
    movl %ecx, 8(%edi)
    movl $1, %eax
    cpuid
    movl %eax, 12(%edi)
    movl %edx, 16(%edi)
    movl %ecx, 20(%edi)

.Lidentified:
    popl %edi
    popl %ebx
    ret
.size cpu_wc_identify, . - cpu_wc_identify

/* uint64_t cpu_wc_msr_read(uint32_t msr) */
.globl cpu_wc_msr_read
.type cpu_wc_msr_read, @function
cpu_wc_msr_read:
    movl 4(%esp), %ecx
    rdmsr
    ret
.size cpu_wc_msr_read, . - cpu_wc_msr_read

/*
 * void cpu_wc_page_type_set(void)
 *
 * The table's second entry is its second byte. No page has been mapped with it
 * yet, so nothing is cached under what it said before.
 */
.globl cpu_wc_page_type_set
.type cpu_wc_page_type_set, @function
cpu_wc_page_type_set:
    movl $MSR_PAGE_ATTRIBUTES, %ecx
    rdmsr
    movb $TYPE_WRITE_COMBINING, %ah
    wrmsr
    ret
.size cpu_wc_page_type_set, . - cpu_wc_page_type_set

/*
 * void cpu_wc_range_set(uint32_t index, uint64_t base, uint64_t mask)
 *
 * In the order Intel gives for a CPU that is running (Software Developer's
 * Manual, volume 3, "MTRR Considerations in MP Systems"): the caches take in
 * nothing more and are emptied, the translations are dropped, and only then
 * the pair is written, the mask last because its valid bit makes it count.
 */
.globl cpu_wc_range_set
.type cpu_wc_range_set, @function
cpu_wc_range_set:
    pushfl
    cli
    movl %cr0, %eax
    pushl %eax
    orl $CR0_CACHE_DISABLE, %eax
    andl $~CR0_NOT_WRITE_THROUGH, %eax
    movl %eax, %cr0
    wbinvd
    movl %cr3, %eax
    movl %eax, %cr3

    /* Above CR0, EFLAGS and the return address: the index, the base and the mask. */
    movl 12(%esp), %ecx
    leal MSR_RANGE_BASE(,%ecx,2), %ecx
    movl 16(%esp), %eax
    movl 20(%esp), %edx
    wrmsr
    incl %ecx
    movl 24(%esp), %eax
    movl 28(%esp), %edx
    wrmsr

    movl %cr3, %eax
    movl %eax, %cr3
    popl %eax
    movl %eax, %cr0
    popfl
    ret
.size cpu_wc_range_set, . - cpu_wc_range_set
