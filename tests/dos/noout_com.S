/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * NOOUT.COM: the end, with code 5, having drawn nothing, as D1's NOOUT
 * programs, which Windows 95 ran to their end with no window left behind
 * (D1WIN; ADR-307).
 */
    .code16
    .text
start:
    mov $0x4C05, %ax
    int $0x21
