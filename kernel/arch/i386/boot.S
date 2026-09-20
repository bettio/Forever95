/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Multiboot v1 header. GRUB scans the first 8 KiB of the image for the magic
 * value, so the linker script keeps .multiboot first and never discards it.
 */
.set MULTIBOOT_MAGIC, 0x1BADB002
.set MULTIBOOT_ALIGN_MODULES, 1 << 0
.set MULTIBOOT_WANT_MEMORY_MAP, 1 << 1
.set MULTIBOOT_FLAGS, MULTIBOOT_ALIGN_MODULES | MULTIBOOT_WANT_MEMORY_MAP
.set MULTIBOOT_CHECKSUM, -(MULTIBOOT_MAGIC + MULTIBOOT_FLAGS)

.section .multiboot, "a"
.align 4
.long MULTIBOOT_MAGIC
.long MULTIBOOT_FLAGS
.long MULTIBOOT_CHECKSUM

.section .bss, "aw", @nobits
.align 16
.globl kernel_stack_bottom
kernel_stack_bottom:
.skip 16384
.globl kernel_stack_top
kernel_stack_top:

.section .text
.globl _start
.type _start, @function
_start:
    cli

    /*
     * GRUB's stack, GDT and IDT are borrowed state that may be reclaimed at
     * any point, so the kernel switches to its own stack before doing anything
     * else. EAX and EBX carry the Multiboot magic and information pointer and
     * become kmain's two arguments.
     */
    mov $kernel_stack_top, %esp
    xor %ebp, %ebp

    push %ebx
    push %eax
    call kmain

.Lhang:
    cli
    hlt
    jmp .Lhang
.size _start, . - _start
