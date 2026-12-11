/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * EXFF.COM: the end with code FFh, which Windows 95 handed its parent
 * whole through GetExitCodeProcess (D1's EXFF; ADR-307).
 */
    .code16
    .text
start:
    mov $0x4CFF, %ax
    int $0x21
