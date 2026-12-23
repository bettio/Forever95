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
 *   1  each character of a table's, the word's high byte as pushed: the
 *      letters' first and last with their neighbours, a digit, and an accented
 *      letter by code page 437's file names, 84h's 8Eh;
 *   2  the word still on the stack each time, and nothing gone from under it;
 *   4  the same through a handler of the program's own, which chains to DOS's
 *      with a far jump;
 *   8  another answer of INT 2Fh's, 1684h's null address for a device that has
 *      no entry, in ES and DI, with the upper half of EDI as it was.
 * A .COM is loaded at PSP:0100h, which its offsets add.
 */
    .code16
    .text
    .set ORIGIN, 0x100
start:
    mov $3, %di
    mov %sp, %bp
    mov $(pairs - start + ORIGIN), %si
1:
    lodsw
    test %ax, %ax
    jz 4f
    mov %ah, %cl
    mov $0x12, %ah
    mov %ax, %dx
    push %ax
    mov $0x1213, %ax
    int $0x2F
    pop %bx
    mov $0x12, %ch
    cmp %cx, %ax
    je 2f
    and $~1, %di
2:
    cmp %dx, %bx
    jne 3f
    cmp %sp, %bp
    je 1b
3:
    and $~2, %di
    mov %bp, %sp
    jmp 1b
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
    or $4, %di
5:
    push %ds
    lds old_2f - start + ORIGIN, %dx
    mov $0x252F, %ax
    int $0x21
    pop %ds
    mov %di, %si
    mov $0x5A5A1234, %edi
    mov $0x7FFE, %bx
    mov $0x1684, %ax
    int $0x2F
    cmp $0x5A5A0000, %edi
    jne 6f
    mov %es, %ax
    test %ax, %ax
    jnz 6f
    or $8, %si
6:
    mov %si, %ax
    mov $0x4C, %ah
    int $0x21

handler_2f:
    movb $1, %cs:chained - start + ORIGIN
    ljmp *%cs:old_2f - start + ORIGIN

old_2f:
    .word 0, 0
chained:
    .byte 0
/* Each character, then its capital; two zeros end them. */
pairs:
    .byte 'n', 'N', 'a', 'A', 'z', 'Z', 0x60, 0x60, 0x7B, 0x7B, 'Y', 'Y', '7', '7', 0x84, 0x8E, 0, 0
