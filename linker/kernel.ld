/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

ENTRY(_start)

SECTIONS
{
    /* 1 MiB is the lowest address free of BIOS and legacy device memory. */
    . = 1M;

    kernel_image_start = .;

    .multiboot ALIGN(4) :
    {
        KEEP(*(.multiboot))
    }

    .text ALIGN(4K) :
    {
        *(.text*)
    }

    .rodata ALIGN(4K) :
    {
        *(.rodata*)
    }

    .data ALIGN(4K) :
    {
        *(.data*)
    }

    .bss ALIGN(4K) :
    {
        *(COMMON)
        *(.bss*)
    }

    kernel_image_end = .;

    /*
     * The kernel runs where it is linked, and paging will keep the low 4 MiB
     * for it and nothing else: no Win32 address is allowed below 0x00400000.
     */
    ASSERT(kernel_image_start == 0x100000, "the kernel is linked at 1 MiB")
    ASSERT(kernel_image_end <= 0x400000, "the kernel must end below 4 MiB")

    /DISCARD/ :
    {
        *(.comment)
        *(.note*)
        *(.eh_frame*)
    }
}
