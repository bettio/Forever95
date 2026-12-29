/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * W32HOST's image as its bytes alone, at the address that it runs at
 * (W32HOST_BASE), with W32HostImage at its start. What it writes to begins on a
 * page of its own, for each process gets a copy of that and no other.
 */
SECTIONS
{
    . = 0xA0000000;
    w32host_start = .;
    .text :
    {
        LONG(w32host_entry - w32host_start)
        LONG(w32host_data - w32host_start)
        LONG(w32host_end - w32host_start)
        *(.text*)
        *(.rodata*)
    }
    . = ALIGN(4096);
    w32host_data = .;
    .data :
    {
        *(.data*)
        *(.got*)
        *(.bss*)
        *(COMMON)
    }
    w32host_end = .;
    ASSERT(w32host_end <= 0xA0400000, "the areas begin there")
    /DISCARD/ :
    {
        *(.comment)
        *(.note*)
        *(.eh_frame*)
    }
}
