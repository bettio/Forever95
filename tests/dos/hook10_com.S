/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * HOOK10.COM: a resident program in front of INT 10h, as a mouse driver or
 * ANSI.SYS is one. It lets a call through at the timer's next tick, so under
 * DOS every call works; once DOS is gone and no interrupt comes, none does
 * (ADR-605). A .COM is loaded at PSP:0100h, which its offsets add.
 */
    .code16
    .text
    .set ORIGIN, 0x100
start:
    jmp install

old_10:
    .long 0
handler_10:
    sti
    hlt
    ljmp *%cs:(old_10 - start + ORIGIN)

install:
    mov $0x3510, %ax
    int $0x21
    mov %bx, old_10 - start + ORIGIN
    mov %es, old_10 - start + ORIGIN + 2
    mov $0x2510, %ax
    mov $(handler_10 - start + ORIGIN), %dx
    int $0x21
    /* Resident up to here. */
    mov $(install - start + ORIGIN), %dx
    int $0x27
