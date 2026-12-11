/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * FAULT.COM: a divide error with DOS's own vector left in place, which ends
 * the program with Windows 95's words (ADR-307).
 */
    .code16
    .text
start:
    mov $1, %ax
    xor %dx, %dx
    xor %cx, %cx
    div %cx
    mov $0x4C00, %ax
    int $0x21
