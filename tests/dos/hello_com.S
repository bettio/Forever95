/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * HELLO.COM: "Hello, world!" through INT 21h function 09h, then the end
 * with code 7 through function 4Ch: the bytes of the program Windows 95 ran
 * in the exploration run W1 (ADR-273). A .COM is loaded at PSP:0100h, so the
 * message's offset is its place in the file plus 100h.
 */
    .code16
    .text
start:
    mov $0x09, %ah
    mov $(message - start + 0x100), %dx
    int $0x21
    mov $0x4C07, %ax
    int $0x21
message:
    .ascii "Hello, world!\r\n$"
