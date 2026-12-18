/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The steps of F95's that C cannot take in real mode: a far call into the
 * XMS driver, and the switch to protected mode that hands the machine to the
 * kernel. Built beside C compiled with -m16, as programs/dos16/start.S is.
 */

#include "f95_go.h"

    .code16
    .text

/*
 * uint32_t f95_xms_call(F95XmsRegisters *registers): AX, BX, DX and SI
 * from the block, the driver called through the entry INT 2Fh AX=4310h
 * gave, AX, BX and DX written back. Its answer is AX.
 */
    .globl f95_xms_call
f95_xms_call:
    pushl %ebp
    pushl %ebx
    pushl %esi
    pushl %edi
    movl 20(%esp), %edi
    movw 0(%di), %ax
    movw 4(%di), %bx
    movw 8(%di), %dx
    movw 12(%di), %si
    pushw %di
    lcallw *%cs:f95_xms_entry
    popw %di
    movzwl %ax, %eax
    movl %eax, 0(%di)
    movzwl %bx, %ebx
    movl %ebx, 4(%di)
    movzwl %dx, %edx
    movl %edx, 8(%di)
    popl %edi
    popl %esi
    popl %ebx
    popl %ebp
    retl

    .globl f95_xms_entry
f95_xms_entry:
    .long 0

/*
 * void f95_go(const uint8_t *block): never returns. Interrupts off, the
 * block's descriptor table loaded, protection on, and a far jump into the
 * 32-bit code below, which runs at the linear address C put in the jump.
 * From there the block is reached through EBX, its linear address: the
 * descriptors' base is 0, so nothing of F95's is at its link address.
 */
    .globl f95_go
f95_go:
    movl 4(%esp), %esi
    cli
    xorl %ebx, %ebx
    movw %ds, %bx
    shll $4, %ebx
    addl %esi, %ebx
    lgdtl F95_GO_GDTR(%si)
    movl %cr0, %eax
    orb $1, %al
    movl %eax, %cr0
    ljmpl *F95_GO_JUMP(%si)

    /* A section of its own, so the i386 audit reads it as 32-bit code. */
    .section .text32, "ax"
    .code32

/*
 * VCPI's way in (INT 67h DE0Ch): the server enters here in protected mode
 * with paging on through F95's own tables, which map F95's memory where it
 * is, so this code is at the same address either way. EBX is still the
 * block: a server changes only EAX and ESI. Paging goes off, and with it what
 * a memory manager may have turned on that a kernel GRUB starts never sees:
 * ring 0's write protection, alignment checks, the task-switched mark. Then
 * the steps below, as from f95_go.
 */
    .globl f95_vcpi_32
f95_vcpi_32:
    movl %cr0, %eax
    andl $0x7FFAFFF7, %eax
    movl %eax, %cr0
    xorl %eax, %eax
    movl %eax, %cr3
    jmp f95_go_32

    .globl f95_go_32
f95_go_32:
    movw $F95_GO_DATA_SELECTOR, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    movw %ax, %ss
    movl F95_GO_STACK(%ebx), %esp
    /* The staged image lies above everything it is copied to: one copy upward is safe. */
    movl F95_GO_SOURCE(%ebx), %esi
    movl F95_GO_TARGET(%ebx), %edi
    movl F95_GO_LENGTH(%ebx), %ecx
    cld
    rep movsb
    leal F95_GO_ZERO(%ebx), %edx
    movl F95_GO_ZERO_COUNT(%ebx), %ebp
3:
    testl %ebp, %ebp
    jz 4f
    movl 0(%edx), %edi
    movl 4(%edx), %ecx
    xorl %eax, %eax
    rep stosb
    addl $F95_GO_ZERO_SIZE, %edx
    decl %ebp
    jmp 3b
4:
    /*
     * EFLAGS as GRUB leaves it: DOS can leave NT set, and the kernel's first
     * IRET would then try a task return and fault (#TS).
     */
    pushl $0x00000002
    popfl
    movl F95_GO_ENTRY(%ebx), %ecx
    movl F95_GO_INFO(%ebx), %ebx
    movl $F95_GO_MULTIBOOT_MAGIC, %eax
    jmp *%ecx
