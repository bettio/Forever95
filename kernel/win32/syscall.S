/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

.section .text

/*
 * uint32_t syscall_invoke(SyscallBody body, const uint32_t *arguments,
 *                         uint32_t arg_bytes)
 *
 * Calls a KERNEL32 body the way the program's own call would have: the
 * copied arguments pushed as __stdcall lays them out, and removed by the body
 * itself. A body that removed a different number of bytes than the registry
 * says would leave the stack displaced by the difference; that is a kernel
 * bug, and it stops the kernel rather than returning on a wrong stack.
 */
.globl syscall_invoke
.type syscall_invoke, @function
syscall_invoke:
    pushl %ebp
    movl %esp, %ebp
    pushl %esi
    pushl %edi

    movl 12(%ebp), %esi
    movl 16(%ebp), %ecx
    subl %ecx, %esp
    movl %esp, %edi
    shrl $2, %ecx
    cld
    rep movsl

    call *8(%ebp)

    /* Where ESP stood before the arguments were pushed. */
    leal -8(%ebp), %ecx
    cmpl %ecx, %esp
    jne 1f

    popl %edi
    popl %esi
    popl %ebp
    ret

1:
    movl %ecx, %esp
    call syscall_abi_violation
.size syscall_invoke, . - syscall_invoke
