/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * One stub per CPU exception vector. The CPU pushes an error code for some
 * vectors and not for others, so the stubs that do not get one push a zero in
 * its place; every stub then pushes its vector number, and the common path
 * completes the canonical trap frame for the C handler.
 */

#include "gdt.h"
#include "idt.h"
#include "pic.h"
#include "trap_frame.h"

.section .text

.macro EXCEPTION_STUB_NO_ERROR vector
.globl exception_stub_\vector
.type exception_stub_\vector, @function
exception_stub_\vector:
    pushl $0
    pushl $\vector
    jmp exception_common
.size exception_stub_\vector, . - exception_stub_\vector
.endm

.macro EXCEPTION_STUB_WITH_ERROR vector
.globl exception_stub_\vector
.type exception_stub_\vector, @function
exception_stub_\vector:
    pushl $\vector
    jmp exception_common
.size exception_stub_\vector, . - exception_stub_\vector
.endm

EXCEPTION_STUB_NO_ERROR 0
EXCEPTION_STUB_NO_ERROR 1
EXCEPTION_STUB_NO_ERROR 2
EXCEPTION_STUB_NO_ERROR 3
EXCEPTION_STUB_NO_ERROR 4
EXCEPTION_STUB_NO_ERROR 5
EXCEPTION_STUB_NO_ERROR 6
EXCEPTION_STUB_NO_ERROR 7
EXCEPTION_STUB_WITH_ERROR 8
EXCEPTION_STUB_NO_ERROR 9
EXCEPTION_STUB_WITH_ERROR 10
EXCEPTION_STUB_WITH_ERROR 11
EXCEPTION_STUB_WITH_ERROR 12
EXCEPTION_STUB_WITH_ERROR 13
EXCEPTION_STUB_WITH_ERROR 14
EXCEPTION_STUB_NO_ERROR 15
EXCEPTION_STUB_NO_ERROR 16
EXCEPTION_STUB_WITH_ERROR 17
EXCEPTION_STUB_NO_ERROR 18
EXCEPTION_STUB_NO_ERROR 19
EXCEPTION_STUB_NO_ERROR 20
EXCEPTION_STUB_WITH_ERROR 21
EXCEPTION_STUB_NO_ERROR 22
EXCEPTION_STUB_NO_ERROR 23
EXCEPTION_STUB_NO_ERROR 24
EXCEPTION_STUB_NO_ERROR 25
EXCEPTION_STUB_NO_ERROR 26
EXCEPTION_STUB_NO_ERROR 27
EXCEPTION_STUB_NO_ERROR 28
EXCEPTION_STUB_WITH_ERROR 29
EXCEPTION_STUB_WITH_ERROR 30
EXCEPTION_STUB_NO_ERROR 31

/*
 * The remapped PIC's vectors. The dispatcher serves the lines that a driver has
 * registered and drops a spurious one. Every other line is masked, so reaching
 * it is as unexpected as any exception and is reported the same way.
 */
.irp vector, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47
EXCEPTION_STUB_NO_ERROR \vector
.endr

/*
 * INT 30h, the syscall gate, builds the same frame: there is no error code,
 * and the vector says which gate it was.
 */
.globl syscall_stub
.type syscall_stub, @function
syscall_stub:
    pushl $0
    pushl $IDT_SYSCALL_VECTOR
    jmp exception_common
.size syscall_stub, . - syscall_stub

.type exception_common, @function
exception_common:
    pusha
    pushl %ds
    pushl %es
    pushl %fs
    pushl %gs

    /* The handler is kernel C and must not depend on what DS and ES held. */
    movl $GDT_SELECTOR_KERNEL_DATA, %eax
    movl %eax, %ds
    movl %eax, %es

    /*
     * The kernel uses neither FS nor GS, and keeps neither the program's: one
     * may be an LDT selector the call is about to clear, which an interrupt
     * taken inside the kernel would save and load again from the cleared
     * table, faulting in ring 0 (ADR-352).
     */
    xorl %eax, %eax
    movl %eax, %fs
    movl %eax, %gs
    cld

    pushl %esp
    call trap_dispatch
    addl $4, %esp

    popl %gs
    popl %fs
    popl %es
    popl %ds
    popa

    /* Drop the vector number and the error code the stub pushed. */
    addl $(TRAP_FRAME_EIP - TRAP_FRAME_VECTOR), %esp
    iret
.size exception_common, . - exception_common
