/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * CAPITAL.COM: INT 2Fh 1213h, DOS's own call for its own programs: the word
 * its caller has pushed comes back in AX, the low byte a capital
 * (PROVISIONAL). COMMAND.COM has the answer to "Terminate batch job (Y/N)?"
 * from it. Its exit code has a bit for each thing that held:
 *   1  a small letter's capital, the high byte as pushed;
 *   2  the word still on the stack, and nothing gone from under it;
 *   4  an accented letter's, by code page 437's file names: 84h's is 8Eh;
 *   8  a digit as it came;
 *  16  the same through a handler of the program's own, which chains to DOS's
 *      with a far jump.
 * A .COM is loaded at PSP:0100h, which its offsets add.
 */
    .code16
    .text
    .set ORIGIN, 0x100
start:
    xor %di, %di
    mov %sp, %bp

    mov $0x126E, %ax
    push %ax
    mov $0x1213, %ax
    int $0x2F
    pop %bx
    cmp $0x124E, %ax
    jne 1f
    or $1, %di
1:
    cmp $0x126E, %bx
    jne 2f
    cmp %sp, %bp
    jne 2f
    or $2, %di
2:
    mov $0x0084, %ax
    push %ax
    mov $0x1213, %ax
    int $0x2F
    pop %bx
    cmp $0x008E, %ax
    jne 3f
    or $4, %di
3:
    mov $0x5537, %ax
    push %ax
    mov $0x1213, %ax
    int $0x2F
    pop %bx
    cmp $0x5537, %ax
    jne 4f
    or $8, %di
4:
    mov $0x352F, %ax
    int $0x21
    mov %bx, old_2f - start + ORIGIN
    mov %es, old_2f - start + ORIGIN + 2
    mov $0x252F, %ax
    mov $(handler_2f - start + ORIGIN), %dx
    int $0x21
    mov $0x5579, %ax
    push %ax
    mov $0x1213, %ax
    int $0x2F
    pop %bx
    cmp $0x5559, %ax
    jne 5f
    cmpb $1, chained - start + ORIGIN
    jne 5f
    or $16, %di
5:
    push %ds
    lds old_2f - start + ORIGIN, %dx
    mov $0x252F, %ax
    int $0x21
    pop %ds
    mov %di, %ax
    mov $0x4C, %ah
    int $0x21

handler_2f:
    movb $1, %cs:chained - start + ORIGIN
    ljmp *%cs:old_2f - start + ORIGIN

old_2f:
    .word 0, 0
chained:
    .byte 0
