/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Assembled into the kernel but never run there: the image builder copies
 * these bytes into KERNEL32 at 0xBFF70000, where a program's primary thread
 * starts. Everything here is position independent, and reaches the kernel
 * only through the syscall gate.
 */

#include "idt.h"
#include "user_startup.h"

#define DLL_PROCESS_DETACH 0
#define DLL_PROCESS_ATTACH 1

/* lpvReserved is non-NULL for the DLLs loaded with the process (ADR-044). */
#define RESERVED_FOR_PROCESS 1

.section .text.user_startup, "ax"

.globl user_startup_code
user_startup_code:

/*
 * The thread arrives at the top of its stack. The first thing it does is say
 * so, from here, so the kernel sees the state it arrived with before anything
 * has changed it. Then every DLL loaded with the program is attached, in
 * loader order; one that refuses stops the process before the program runs.
 * The entry point is called with the stack exactly as it was, and if it
 * returns, that is ExitProcess(0) (kernel-abi.md section 10).
 */
.org USER_STARTUP_START
    movl $USER_STARTUP_SYSCALL_ENTERED, %eax
    int $IDT_SYSCALL_VECTOR

    xorl %esi, %esi
1:
    cmpl USER_STARTUP_BLOCK + USER_STARTUP_ATTACH_COUNT, %esi
    jae 2f
    pushl $RESERVED_FOR_PROCESS
    pushl $DLL_PROCESS_ATTACH
    pushl USER_STARTUP_BLOCK + USER_STARTUP_ATTACH_LIST + 4(, %esi, USER_STARTUP_LIST_ENTRY_SIZE)
    call *USER_STARTUP_BLOCK + USER_STARTUP_ATTACH_LIST(, %esi, USER_STARTUP_LIST_ENTRY_SIZE)
    testl %eax, %eax
    jz 3f
    incl %esi
    jmp 1b
2:
    cld
    call *USER_STARTUP_BLOCK + USER_STARTUP_EXE_ENTRY
    pushl $0
    call *USER_STARTUP_BLOCK + USER_STARTUP_EXIT_PROCESS
3:
    movl %esi, %ecx
    movl $USER_STARTUP_SYSCALL_ATTACH_REFUSED, %eax
    int $IDT_SYSCALL_VECTOR

/*
 * Where ExitProcess sends the thread when DLLs have to hear the process end:
 * each gets its detach, in the reverse of the attach order (the kernel wrote
 * the list that way), on the stack the program called ExitProcess with.
 */
.org USER_STARTUP_DETACH, 0xCC
    xorl %esi, %esi
1:
    cmpl USER_STARTUP_BLOCK + USER_STARTUP_DETACH_COUNT, %esi
    jae 2f
    pushl $RESERVED_FOR_PROCESS
    pushl $DLL_PROCESS_DETACH
    pushl USER_STARTUP_BLOCK + USER_STARTUP_DETACH_LIST + 4(, %esi, USER_STARTUP_LIST_ENTRY_SIZE)
    call *USER_STARTUP_BLOCK + USER_STARTUP_DETACH_LIST(, %esi, USER_STARTUP_LIST_ENTRY_SIZE)
    incl %esi
    jmp 1b
2:
    movl $USER_STARTUP_SYSCALL_DETACHED, %eax
    int $IDT_SYSCALL_VECTOR

/*
 * Where a call the kernel makes into the program returns to (thread_call_user):
 * back into the gate with what the call returned, in ECX, since EAX has to
 * carry the syscall ID.
 */
.org USER_STARTUP_CALLBACK_RETURN, 0xCC
    movl %eax, %ecx
    movl $USER_STARTUP_SYSCALL_CALLBACK_RETURN, %eax
    int $IDT_SYSCALL_VECTOR

/*
 * Where every thread but a process's first starts: its start routine is
 * called as __stdcall with its one argument, both handed over in registers
 * by the thread's first frame, and what it returns ends the thread. The
 * value goes back in ECX, as for the callback return.
 */
.org USER_STARTUP_THREAD, 0xCC
    cld
    pushl %esi
    call *%ebx
    movl %eax, %ecx
    movl $USER_STARTUP_SYSCALL_THREAD_RETURNED, %eax
    int $IDT_SYSCALL_VECTOR

/*
 * SMapLS gives a linear address in EAX its 16:16 pointer in EAX, with a token
 * to free it by in EDX. There is no 16-bit selector here, so an address below
 * 0x10000 is the pointer itself, and any other is one no selector can be had
 * for: 0. ECX is kept (PROVISIONAL).
 */
.org USER_STARTUP_SMAPLS, 0xCC
    cmpl $0xFFFF, %eax
    jbe 1f
    xorl %eax, %eax
1:  xorl %edx, %edx
    ret

/*
 * The same for the pointer at [EBP+12] of the caller's frame, as a flat
 * thunk calls it: the pointer comes back in EAX, and the slot is given the
 * token, ECX left pointing at it.
 */
.org USER_STARTUP_SMAPLS_IP_EBP_12, 0xCC
    leal 12(%ebp), %ecx
    movl (%ecx), %eax
    cmpl $0xFFFF, %eax
    jbe 1f
    xorl %eax, %eax
1:  xorl %edx, %edx
    movl %edx, (%ecx)
    ret

/*
 * Freeing a token, in ECX, or the one at [EBP+12]: every token handed out here
 * is 0, so there is nothing to let go of. EAX and EDX, in which callers keep
 * an answer across it, are left alone, ECX is the token, and the zero flag
 * says whether it was 0.
 */
.org USER_STARTUP_SUNMAPLS, 0xCC
    orl %ecx, %ecx
    ret

.org USER_STARTUP_SUNMAPLS_IP_EBP_12, 0xCC
    movl 12(%ebp), %ecx
    orl %ecx, %ecx
    ret

/*
 * UnMapSLFixArray(count, array) undoes what MapSLFix fixed, which here is
 * nothing, so the array is not even read; every register is kept, as
 * Windows 95 keeps EAX and EDX.
 */
.org USER_STARTUP_UNMAPSLFIXARRAY, 0xCC
    ret $8

/*
 * A control event's thread starts here, called as __stdcall with the event
 * by the thread start above. The handlers hear it newest first, until one
 * answers TRUE, which ends the thread; when none does, the process ends.
 */
.org USER_STARTUP_CTRL, 0xCC
    pushl %esi
    movl USER_STARTUP_BLOCK + USER_STARTUP_CTRL_COUNT, %esi
1:
    testl %esi, %esi
    jz 2f
    decl %esi
    pushl 8(%esp)
    call *USER_STARTUP_BLOCK + USER_STARTUP_CTRL_LIST(, %esi, 4)
    testl %eax, %eax
    jz 1b
    popl %esi
    ret $4
2:
    pushl $USER_STARTUP_CTRL_EXIT
    call *USER_STARTUP_BLOCK + USER_STARTUP_EXIT_PROCESS

.org USER_STARTUP_CODE_SIZE, 0xCC
.globl user_startup_code_end
user_startup_code_end:
