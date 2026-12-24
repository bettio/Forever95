/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * BADOP.COM: a line on the screen, a key waited for, then an instruction that
 * no processor knows, which ends the program with Windows 95's box over its
 * window (run D3; ADR-357).
 */
    .code16
    .text
start:
    mov $0x09, %ah
    mov $(line - start + 0x100), %dx
    int $0x21
    mov $0x08, %ah
    int $0x21
    .byte 0x0F, 0x0B
    mov $0x4C00, %ax
    int $0x21

line:
    .ascii "BADOP: press a key\r\n$"
