/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The first code a program's primary thread runs. The thread arrives here out
 * of its trap frame, already on the program's stack, with FS on its thread
 * block, the entry point in EBX and the address the entry point returns to in
 * EDI (process_run_image). Nothing comes back here: ExitProcess is reached
 * from somewhere arbitrarily deep inside the program and ends the thread from
 * there.
 */

.section .rodata
app_entered_message:
    .asciz "APP: entered"

/*
 * What the thread arrived with, before anything here changes it. Only the
 * frame's iret can have produced these, so a test reads them as evidence that
 * the thread was entered through it.
 */
.section .bss, "aw", @nobits
.align 4
.globl process_entry_esp
process_entry_esp:
    .skip 4
.globl process_entry_eflags
process_entry_eflags:
    .skip 4
.globl process_entry_fs
process_entry_fs:
    .skip 4

.section .text

.globl process_startup
.type process_startup, @function
process_startup:
    movl %esp, process_entry_esp
    pushfl
    popl process_entry_eflags
    movw %fs, process_entry_fs

    /*
     * Announced from the application stack, so the marker is evidence that the
     * thread got there rather than an announcement that it was about to.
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
.size process_startup, . - process_startup
