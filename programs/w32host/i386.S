/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* What W32HOST needs of an i386 kernel and its processor: w32host.h says it for all of them. */
#include "w32host_call.h"

.section .text

/*
 * Where the kernel begins, ESP at the block and nothing below it. A compiler
 * has the stack at a multiple of sixteen where a function is called.
 */
.globl w32host_entry
.type w32host_entry, @function
w32host_entry:
    movl %esp, %eax
    cld
    subl $12, %esp
    pushl %eax
    call w32host_begin
    ud2
.size w32host_entry, . - w32host_entry

.globl w32host_call
.type w32host_call, @function
w32host_call:
    movl 4(%esp), %eax
    movl 8(%esp), %ecx
    int $W32HOST_VECTOR_CALL
    ret
.size w32host_call, . - w32host_call

/* An area is as large as its address is even, and the thread's stack lies in it. */
.globl w32host_thread
.type w32host_thread, @function
w32host_thread:
    movl %esp, %eax
    andl $-W32HOST_AREA_SIZE, %eax
    addl $W32HOST_OWN_AT, %eax
    ret
.size w32host_thread, . - w32host_thread
