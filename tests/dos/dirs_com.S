/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DIRS.COM: DOS's directories, searches and clock as a program uses them
 * (ADR-277). Its exit code has a bit for each thing that held:
 *   1  39h makes C:\D16, 3Bh goes into it, 47h answers "D16";
 *   2  3Ch makes F.TXT there, by a name with no directory;
 *   4  4Eh's "*.*" finds F.TXT in the DTA at PSP:80h, then 4Fh answers 18;
 *   8  1Ah moves the DTA and 2Fh reads it back;
 *  16  5Ah makes a file of eight letters A-P in C:\D16\, which 41h deletes;
 *  32  19h answers C:, and 36h a cluster of 512 bytes or more, free not past total;
 *  64  2Ah's month is 1-12 and its year past 1979, 2Ch's hour below 24;
 * 128  41h deletes F.TXT, 3Bh goes back to C:\, 3Ah removes D16, and 3Bh
 *      into it then fails (3).
 * A .COM is loaded at PSP:0100h, which its offsets add.
 */
    .code16
    .text
    .set ORIGIN, 0x100
start:
    xor %bp, %bp
    push %ds
    pop %es
    cld

    mov $0x3900, %ax
    mov $(dir_path - start + ORIGIN), %dx
    int $0x21
    jc 1f
    mov $0x3B00, %ax
    int $0x21
    jc 1f
    mov $0x4700, %ax
    xor %dl, %dl
    mov $(cwd - start + ORIGIN), %si
    int $0x21
    jc 1f
    mov $(cwd - start + ORIGIN), %si
    mov $(dir_name - start + ORIGIN), %di
    mov $4, %cx
    repe cmpsb
    jne 1f
    or $1, %bp
1:
    mov $0x3C00, %ax
    xor %cx, %cx
    mov $(file_name - start + ORIGIN), %dx
    int $0x21
    jc 2f
    mov %ax, %bx
    mov $0x3E00, %ax
    int $0x21
    jc 2f
    or $2, %bp
2:
    mov $0x4E00, %ax
    xor %cx, %cx
    mov $(pattern - start + ORIGIN), %dx
    int $0x21
    jc 3f
    mov $(0x80 + 0x1E), %si
    mov $(file_name - start + ORIGIN), %di
    mov $6, %cx
    repe cmpsb
    jne 3f
    mov $0x4F00, %ax
    int $0x21
    jnc 3f
    cmp $18, %ax
    jne 3f
    or $4, %bp
3:
    mov $0x1A00, %ax
    mov $(dta - start + ORIGIN), %dx
    int $0x21
    mov $0x2F00, %ax
    int $0x21
    cmp $(dta - start + ORIGIN), %bx
    jne 4f
    mov %es, %ax
    mov %ds, %cx
    cmp %cx, %ax
    jne 4f
    or $8, %bp
4:
    push %ds
    pop %es
    mov $0x5A00, %ax
    xor %cx, %cx
    mov $(temp_path - start + ORIGIN), %dx
    int $0x21
    jc 5f
    mov %ax, %bx
    mov $0x3E00, %ax
    int $0x21
    mov $(temp_path - start + ORIGIN + 7), %si
    mov $8, %cx
41:
    lodsb
    cmp $'A', %al
    jb 5f
    cmp $'P', %al
    ja 5f
    loop 41b
    cmpb $0, (%si)
    jne 5f
    mov $0x4100, %ax
    mov $(temp_path - start + ORIGIN), %dx
    int $0x21
    jc 5f
    or $16, %bp
5:
    mov $0x1900, %ax
    int $0x21
    cmp $2, %al
    jne 6f
    mov $0x3600, %ax
    xor %dl, %dl
    int $0x21
    cmp $0xFFFF, %ax
    je 6f
    cmp %dx, %bx
    ja 6f
    mul %cx
    test %dx, %dx
    jnz 51f
    cmp $512, %ax
    jb 6f
51:
    or $32, %bp
6:
    mov $0x2A00, %ax
    int $0x21
    cmp $1980, %cx
    jb 7f
    cmp $1, %dh
    jb 7f
    cmp $12, %dh
    ja 7f
    mov $0x2C00, %ax
    int $0x21
    cmp $24, %ch
    jae 7f
    or $64, %bp
7:
    mov $0x4100, %ax
    mov $(file_name - start + ORIGIN), %dx
    int $0x21
    jc done
    mov $0x3B00, %ax
    mov $(root - start + ORIGIN), %dx
    int $0x21
    jc done
    mov $0x3A00, %ax
    mov $(dir_path - start + ORIGIN), %dx
    int $0x21
    jc done
    mov $0x3B00, %ax
    mov $(dir_path - start + ORIGIN), %dx
    int $0x21
    jnc done
    cmp $3, %ax
    jne done
    or $128, %bp
done:
    mov %bp, %ax
    mov $0x4C, %ah
    int $0x21

dir_path:
    .asciz "C:\\D16"
dir_name:
    .asciz "D16"
file_name:
    .asciz "F.TXT"
pattern:
    .asciz "*.*"
root:
    .asciz "C:\\"
temp_path:
    .asciz "C:\\D16\\"
    .space 9
cwd:
    .space 64
dta:
    .space 43
