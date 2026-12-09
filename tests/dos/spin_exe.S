/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SPIN.EXE: an MZ program that never ends, so that a test can read its
 * window while it runs and then end it. HELLO.EXE's header, with no
 * relocation and no data.
 */
    .code16
    .text
header:
    .ascii "MZ"
    .word (end - header) & 511              /* bytes in the last page */
    .word (end - header + 511) >> 9         /* pages */
    .word 0                                 /* relocations */
    .word (load - header) >> 4              /* the header's paragraphs */
    .word 0                                 /* paragraphs wanted past the image */
    .word 0xFFFF                            /* and the most it takes */
    .word (stack - load) >> 4               /* SS, from the load segment */
    .word stack_top - stack                 /* SP */
    .word 0                                 /* checksum */
    .word code - load                       /* IP */
    .word 0                                 /* CS, from the load segment */
    .word header_end - header               /* where relocations would be */
    .word 0                                 /* overlay */
header_end:
    .balign 16, 0
load:
code:
    jmp code
    .balign 16, 0
stack:
    .fill 256, 1, 0
stack_top:
end:
