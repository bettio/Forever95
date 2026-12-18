/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * F95.COM's entry, and the few steps C cannot take in real mode: a far call
 * into the XMS driver, DOS's EXEC, a copy from another segment, and the
 * switch to protected mode that hands the machine to the kernel.
 *
 * The C beside this file is built with -m16, which runs 32-bit code with
 * operand and address prefixes in a 16-bit segment: it calls with CALLL,
 * returns with RETL, finds its arguments above a 32-bit return address, and
 * expects DS, ES and SS to stay the one segment a .COM program has.
 */

#include "f95_go.h"

    .code16
    .section .text.start, "ax"

    .globl _start
_start:
    cld
    /*
     * -m16 code addresses its stack through ESP, whose upper half DOS never
     * promised to clear.
     */
    movzwl %sp, %esp
    /* The file holds no zeroed data: clear it before C reads it. */
    movw $__bss_start, %di
    movw $__bss_end, %cx
    subw %di, %cx
    xorb %al, %al
    rep stosb
    calll f95_main
    movb $0x4C, %ah
    int $0x21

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
 * uint32_t f95_exec(const char *program, void *parameters): INT 21h AX=4B00h.
 * DOS 2 kept no register but CS:IP across it, and no later version promised
 * to keep SS:SP, so they wait in the code segment. The answer is 0, or the
 * error with the top bit set.
 */
    .globl f95_exec
f95_exec:
    pushl %ebp
    pushl %ebx
    pushl %esi
    pushl %edi
    movl 20(%esp), %edx
    movl 24(%esp), %ebx
    movw %ss, %cs:exec_ss
    movl %esp, %cs:exec_esp
    movw $0x4B00, %ax
    int $0x21
    cli
    movw %cs:exec_ss, %ss
    movl %cs:exec_esp, %esp
    sti
    pushw %cs
    popw %ds
    pushw %cs
    popw %es
    jc 1f
    xorl %eax, %eax
    jmp 2f
1:
    movzwl %ax, %eax
    orl $0x80000000, %eax
2:
    popl %edi
    popl %esi
    popl %ebx
    popl %ebp
    retl

exec_ss:
    .word 0
exec_esp:
    .long 0

/*
 * void f95_far_read(uint32_t linear, void *out, uint32_t length): bytes from
 * anywhere in the first megabyte into F95's own segment, which the C cannot
 * name.
 */
    .globl f95_far_read
f95_far_read:
    pushl %esi
    pushl %edi
    movl 12(%esp), %eax
    movl 16(%esp), %edi
    movl 20(%esp), %ecx
    pushw %ds
    movl %eax, %esi
    andl $0x0F, %esi
    shrl $4, %eax
    movw %ax, %ds
    rep movsb
    popw %ds
    popl %edi
    popl %esi
    retl

/*
 * void f95_far_write(uint32_t linear, const void *in, uint32_t length): the
 * other way.
 */
    .globl f95_far_write
f95_far_write:
    pushl %esi
    pushl %edi
    movl 12(%esp), %eax
    movl 16(%esp), %esi
    movl 20(%esp), %ecx
    pushw %es
    movl %eax, %edi
    andl $0x0F, %edi
    shrl $4, %eax
    movw %ax, %es
    rep movsb
    popw %es
    popl %edi
    popl %esi
    retl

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
