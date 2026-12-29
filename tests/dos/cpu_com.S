/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * CPU.COM: says whether the processor that runs it has CPUID, by trying it with
 * a handler of its own for an instruction that is none. PCs have had it since
 * the Pentium; the engine's processor is a 486 without it (ADR-950), so this
 * tells which of the two is at work. It ends with 1 where CPUID is there, else
 * with 0. A .COM is loaded at PSP:0100h, which its offsets add.
 */
    .code16
    .text
    .set ORIGIN, 0x100
start:
    mov $0x2506, %ax
    mov $(refused - start + ORIGIN), %dx
    int $0x21
    xor %eax, %eax
    cpuid
    mov $(there - start + ORIGIN), %dx
    mov $0x4C01, %bx
say:
    mov $0x09, %ah
    int $0x21
    mov %bx, %ax
    int $0x21

/* In place of the instruction, whose frame it leaves on the stack: nobody goes back. */
refused:
    mov $(none - start + ORIGIN), %dx
    mov $0x4C00, %bx
    jmp say

there:
    .ascii "This processor has CPUID.\r\n$"
none:
    .ascii "This processor has no CPUID, as a 486.\r\n$"
