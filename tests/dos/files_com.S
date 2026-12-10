/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * FILES.COM: DOS's files as a program uses them (ADR-277). Its exit code has
 * a bit for each thing that held:
 *   1  3Ch makes C:\T.TMP and answers handle 5, the first free one;
 *   2  40h writes 5 bytes, 42h goes back to 0, 3Fh reads the same 5;
 *   4  45h gives a second handle, and 3Eh closes both;
 *   8  3Dh opens it to read, and 40h on that handle is denied (5);
 *  16  42h from the end answers its size, and 57h a date;
 *  32  43h reads its attributes with the archive bit;
 *  64  56h renames it to C:\U.TMP, after which 3Dh of the old name fails (2);
 * 128  41h deletes it, after which 3Dh of the new name fails (2).
 * A .COM is loaded at PSP:0100h, which its offsets add.
 */
    .code16
    .text
    .set ORIGIN, 0x100
start:
    xor %bp, %bp

    mov $0x3C00, %ax
    xor %cx, %cx
    mov $(name_t - start + ORIGIN), %dx
    int $0x21
    jc done
    mov %ax, %bx
    cmp $5, %ax
    jne 1f
    or $1, %bp
1:
    mov $0x4000, %ax
    mov $5, %cx
    mov $(text - start + ORIGIN), %dx
    int $0x21
    jc 2f
    cmp $5, %ax
    jne 2f
    mov $0x4200, %ax
    xor %cx, %cx
    xor %dx, %dx
    int $0x21
    jc 2f
    mov $0x3F00, %ax
    mov $16, %cx
    mov $(buffer - start + ORIGIN), %dx
    int $0x21
    jc 2f
    cmp $5, %ax
    jne 2f
    mov $(text - start + ORIGIN), %si
    mov $(buffer - start + ORIGIN), %di
    mov $5, %cx
    push %ds
    pop %es
    cld
    repe cmpsb
    jne 2f
    or $2, %bp
2:
    mov $0x4500, %ax
    int $0x21
    jc 3f
    mov %ax, %si
    mov $0x3E00, %ax
    int $0x21
    jc 3f
    mov %si, %bx
    mov $0x3E00, %ax
    int $0x21
    jc 3f
    or $4, %bp
3:
    mov $0x3D00, %ax
    mov $(name_t - start + ORIGIN), %dx
    int $0x21
    jc 5f
    mov %ax, %bx
    mov $0x4000, %ax
    mov $1, %cx
    mov $(text - start + ORIGIN), %dx
    int $0x21
    jnc 4f
    cmp $5, %ax
    jne 4f
    or $8, %bp
4:
    mov $0x4202, %ax
    xor %cx, %cx
    xor %dx, %dx
    int $0x21
    jc 41f
    cmp $5, %ax
    jne 41f
    mov $0x5700, %ax
    int $0x21
    jc 41f
    test %dx, %dx
    jz 41f
    or $16, %bp
41:
    mov $0x3E00, %ax
    int $0x21
5:
    mov $0x4300, %ax
    mov $(name_t - start + ORIGIN), %dx
    int $0x21
    jc 6f
    test $0x20, %cx
    jz 6f
    or $32, %bp
6:
    mov $0x5600, %ax
    mov $(name_t - start + ORIGIN), %dx
    push %ds
    pop %es
    mov $(name_u - start + ORIGIN), %di
    int $0x21
    jc 7f
    mov $0x3D00, %ax
    mov $(name_t - start + ORIGIN), %dx
    int $0x21
    jnc 7f
    cmp $2, %ax
    jne 7f
    or $64, %bp
7:
    mov $0x4100, %ax
    mov $(name_u - start + ORIGIN), %dx
    int $0x21
    jc done
    mov $0x3D00, %ax
    mov $(name_u - start + ORIGIN), %dx
    int $0x21
    jnc done
    cmp $2, %ax
    jne done
    or $128, %bp
done:
    mov %bp, %ax
    mov $0x4C, %ah
    int $0x21

name_t:
    .asciz "C:\\T.TMP"
name_u:
    .asciz "C:\\U.TMP"
text:
    .ascii "Hello"
buffer:
    .space 16
