/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * F95.COM: one segment, its image at offset 0x100 after the PSP, the entry
 * first. objcopy keeps what the file holds; the zeroed data after it is
 * cleared by the entry, and the stack grows down from the segment's top.
 */

OUTPUT_FORMAT("elf32-i386")
OUTPUT_ARCH(i386)
ENTRY(_start)

SECTIONS
{
    . = 0x100;
    .text : { *(.text.start) *(.text .text.*) }
    .text32 : { *(.text32) }
    .rodata : { *(.rodata .rodata.*) }
    .data : { *(.data .data.*) }
    .bss (NOLOAD) : ALIGN(16)
    {
        __bss_start = .;
        *(.bss .bss.*)
        *(COMMON)
        __bss_end = .;
    }
    /DISCARD/ : { *(.comment) *(.note .note.*) *(.eh_frame .eh_frame_hdr) }
}

/* What the stack keeps below the segment's top: 8 KiB. */
ASSERT(__bss_end <= 0xE000, "F95.COM leaves less than 8 KiB of its segment for its stack")
