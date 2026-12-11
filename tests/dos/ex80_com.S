/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * EX80.COM: the end with code 80h, which Windows 95 handed its parent
 * whole through GetExitCodeProcess (D1's EX80; ADR-307).
 */
    .code16
    .text
start:
    mov $0x4C80, %ax
    int $0x21
