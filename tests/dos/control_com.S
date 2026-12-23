/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * CONTROL.COM: in real mode, the instructions that only the processor's most
 * privileged code may make (ADR-336). Each does nothing and the program goes
 * on after it. Its exit code has a bit for each:
 *   1  CLTS;
 *   2  WBINVD;
 *   4  a read of CR0 leaves EAX as it was, the flags too;
 *   8  so does one of CR3, into EBP by its own prefix;
 *  16  a write of CR0;
 *  32  a write of DR7, and a read of it.
 */
    .code16
    .text
start:
    xor %di, %di
    clts
    or $1, %di
    wbinvd
    or $2, %di

    mov $0x12345678, %eax
    stc
    mov %cr0, %eax
    jnc 1f
    cmp $0x12345678, %eax
    jne 1f
    or $4, %di
1:
    mov $0x9ABCDEF0, %ebp
    .byte 0x66
    mov %cr3, %ebp
    cmp $0x9ABCDEF0, %ebp
    jne 2f
    or $8, %di
2:
    mov $0x11, %eax
    mov %eax, %cr0
    or $16, %di

    mov $0x400, %ebx
    mov %ebx, %db7
    mov $0x55AA55AA, %ecx
    mov %db7, %ecx
    cmp $0x55AA55AA, %ecx
    jne 3f
    or $32, %di
3:
    mov %di, %ax
    mov $0x4C, %ah
    int $0x21
