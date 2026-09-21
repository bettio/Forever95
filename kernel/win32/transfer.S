/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Entering the application is not a call that can return: ExitProcess is
 * reached from somewhere arbitrarily deep inside the program and abandons
 * every frame between there and here. So process_enter records the kernel
 * stack pointer alongside the registers the C ABI makes it responsible for,
 * and process_leave puts them all back and returns as if process_enter had
 * returned normally. That is the only way back.
 */

#include "gdt.h"

/* The flat data selector is part of the transfer contract in kernel-abi.md
   section 10, which also requires a clear direction flag; FS already holds the
   thread selector by this point. */
.set KERNEL_DATA_SELECTOR, GDT_SELECTOR_KERNEL_DATA

.section .rodata
app_entered_message:
    .asciz "APP: entered"

.section .bss, "aw", @nobits
.align 4
kernel_context_esp:
    .skip 4

.section .text

/*
 * void process_enter(uint32_t entry, uint32_t stack_top, void *return_stub)
 */
.globl process_enter
.type process_enter, @function
process_enter:
    pushl %ebp
    pushl %ebx
    pushl %esi
    pushl %edi
    movl %esp, kernel_context_esp

    /* Four saved registers and the return address sit above the arguments. */
    movl 20(%esp), %ebx
    movl 24(%esp), %esi
    movl 28(%esp), %edi

    movl $KERNEL_DATA_SELECTOR, %eax
    movl %eax, %ds
    movl %eax, %es

    /*
     * Loading SS masks interrupts until after the next instruction, so the
     * stack pointer must be set immediately afterwards or an interrupt would
     * see a half changed stack.
     */
    movl %eax, %ss
    movl %esi, %esp

    /*
     * Announced from the application stack rather than before the switch, so
     * the marker is evidence that the switch and the selector loads took
     * effect rather than an announcement that they were attempted.
     */
    pushl $app_entered_message
    call serial_write_line
    addl $4, %esp

    /*
     * The DLLs loaded with the program are attached here, on its stack and
     * with its FS, because a DllMain is the program's code. The entry point
     * and the return stub are in callee-saved registers, and the call leaves
     * ESP back at the stack top, so the program starts exactly as it would
     * without them. ADR-044.
     */
    call process_attach_static

    /* Where the entry point goes if it returns instead of exiting. */
    pushl %edi
    cld
    jmp *%ebx
.size process_enter, . - process_enter

/*
 * void process_leave(void)
 *
 * Returns to whoever called process_enter. The selectors are reloaded because
 * the application was free to change them.
 */
.globl process_leave
.type process_leave, @function
process_leave:
    movl $KERNEL_DATA_SELECTOR, %eax
    movl %eax, %ds
    movl %eax, %es
    movl %eax, %ss
    movl kernel_context_esp, %esp
    cld

    popl %edi
    popl %esi
    popl %ebx
    popl %ebp
    ret
.size process_leave, . - process_leave
