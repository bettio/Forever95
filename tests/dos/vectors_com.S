/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * VECTORS.COM: DOS's vector table as a program uses it (ADR-273). Its exit
 * code has a bit for each thing that held:
 *   1  a vector it set with 25h is entered by its INT, as the processor
 *      would enter it;
 *   2  35h reads back what 25h set;
 *   4  a handler of its own for INT 21h, which chains to the vector it
 *      found with a far jump, sees the function served and CF come back;
 *   8  its own divide-error handler is entered at the DIV;
 *  16  INT 3, whose vector it left alone, does nothing;
 *  32  IN from port 61h reads 20h, as Windows 95's DOS box answered it
 *      (D1BIOS), and OUT to port 80h goes on;
 *  64  INT 7Ah, which nobody serves, comes back with AX and CF as they were.
 * A .COM is loaded at PSP:0100h, which its offsets add.
 */
    .code16
    .text
    .set ORIGIN, 0x100
start:
    xor %bp, %bp

    mov $0x2560, %ax
    mov $(handler_60 - start + ORIGIN), %dx
    int $0x21
    xor %bx, %bx
    int $0x60
    cmp $0x6060, %bx
    jne 1f
    or $1, %bp
1:
    mov $0x3560, %ax
    int $0x21
    cmp $(handler_60 - start + ORIGIN), %bx
    jne 2f
    mov %es, %ax
    mov %cs, %cx
    cmp %cx, %ax
    jne 2f
    or $2, %bp
2:
    mov $0x3521, %ax
    int $0x21
    mov %bx, old_21 - start + ORIGIN
    mov %es, old_21 - start + ORIGIN + 2
    mov $0x2521, %ax
    mov $(handler_21 - start + ORIGIN), %dx
    int $0x21
    clc
    mov $0x2600, %ax
    int $0x21
    jnc 3f
    cmp $1, %ax
    jne 3f
    cmpb $1, chained - start + ORIGIN
    jne 3f
    or $4, %bp
3:
    push %ds
    lds old_21 - start + ORIGIN, %dx
    mov $0x2521, %ax
    int $0x21
    pop %ds

    mov $0x2500, %ax
    mov $(handler_00 - start + ORIGIN), %dx
    int $0x21
    mov $1, %ax
    xor %dx, %dx
    xor %cx, %cx
    div %cx
    cmpb $1, divided - start + ORIGIN
    jne 4f
    or $8, %bp
4:
    int3
    or $16, %bp

    in $0x61, %al
    cmp $0x20, %al
    jne 5f
    out %al, $0x80
    or $32, %bp
5:
    mov $0x1234, %ax
    stc
    int $0x7A
    jnc 6f
    cmp $0x1234, %ax
    jne 6f
    or $64, %bp
6:

    mov %bp, %ax
    mov $0x4C, %ah
    int $0x21

handler_60:
    mov $0x6060, %bx
    iret

handler_21:
    movb $1, %cs:chained - start + ORIGIN
    ljmp *%cs:old_21 - start + ORIGIN

/* A divide error's IP is at the DIV, two bytes long here. */
handler_00:
    push %bp
    mov %sp, %bp
    addw $2, 2(%bp)
    pop %bp
    movb $1, %cs:divided - start + ORIGIN
    iret

old_21:
    .word 0, 0
chained:
    .byte 0
divided:
    .byte 0
