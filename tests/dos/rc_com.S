/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * RC.COM: ends with the decimal number its tail gives as its exit code, and
 * writes nothing, for IF ERRORLEVEL in a batch file (D2's T04, T05).
 */
    .code16
    .text
start:
    mov $0x81, %si
    xor %bx, %bx
skip:
    lodsb
    cmp $0x20, %al
    je skip
digit:
    cmp $0x30, %al
    jb done
    cmp $0x39, %al
    ja done
    sub $0x30, %al
    xor %ah, %ah
    mov %ax, %cx
    mov $10, %ax
    mul %bx
    add %cx, %ax
    mov %ax, %bx
    lodsb
    jmp digit
done:
    mov %bl, %al
    mov $0x4C, %ah
    int $0x21
