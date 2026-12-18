/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The entry of our own 16-bit DOS programs, and the steps C cannot take in
 * real mode: DOS's EXEC, and copies to and from another segment.
 *
 * The C beside this file is built with -m16, which runs 32-bit code with
 * operand and address prefixes in a 16-bit segment: it calls with CALLL,
 * returns with RETL, finds its arguments above a 32-bit return address, and
 * expects DS, ES and SS to stay the one segment a .COM program has.
 */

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
    calll dos16_main
    movb $0x4C, %ah
    int $0x21

    .text

/*
 * uint32_t dos16_exec(const char *program, void *parameters): INT 21h AX=4B00h.
 * DOS 2 kept no register but CS:IP across it, and no later version promised
 * to keep SS:SP, so they wait in the code segment. The answer is 0, or the
 * error with the top bit set.
 */
    .globl dos16_exec
dos16_exec:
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
 * void dos16_far_read(uint32_t linear, void *out, uint32_t length): bytes from
 * anywhere in the first megabyte into the program's own segment, which the C
 * cannot name.
 */
    .globl dos16_far_read
dos16_far_read:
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
 * void dos16_far_write(uint32_t linear, const void *in, uint32_t length): the
 * other way.
 */
    .globl dos16_far_write
dos16_far_write:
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
