/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * HELLO.EXE: an MZ program of three segments, code, data and stack, that
 * prints "Hello, world!" through INT 21h function 09h and ends with code 8
 * through function 4Ch. Its data segment's paragraph is the one relocation,
 * which the loader adds the load segment to; its stack is a segment of its
 * own. Every header field is a difference of this file's own labels; the
 * assembler takes '/' for a comment, so paragraphs and pages are shifts.
 */
    .code16
    .text
header:
    .ascii "MZ"
    .word (end - header) & 511              /* bytes in the last page */
    .word (end - header + 511) >> 9         /* pages */
    .word 1                                 /* relocations */
    .word (load - header) >> 4              /* the header's paragraphs */
    .word 0                                 /* paragraphs wanted past the image */
    .word 0xFFFF                            /* and the most it takes */
    .word (stack - load) >> 4               /* SS, from the load segment */
    .word stack_top - stack                 /* SP */
    .word 0                                 /* checksum */
    .word code - load                       /* IP */
    .word 0                                 /* CS, from the load segment */
    .word relocations - header              /* where the relocations are */
    .word 0                                 /* overlay */
relocations:
    .word data_paragraph - load, 0          /* offset, segment */
    .balign 16, 0
load:
code:
    .byte 0xB8                              /* mov ax, data's segment */
data_paragraph:
    .word (data - load) >> 4
    mov %ax, %ds
    mov $0x09, %ah
    mov $(message - data), %dx
    int $0x21
    mov $0x4C08, %ax
    int $0x21
    .balign 16, 0
data:
message:
    .ascii "Hello, world!\r\n$"
    .balign 16, 0
stack:
    .fill 256, 1, 0
stack_top:
end:
