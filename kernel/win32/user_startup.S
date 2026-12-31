/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1999 Alexandre Julliard (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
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

/*
 * How far below the top of its stack a thread has the base frame, and how far
 * the return address its program code starts with. Q17BAD's stack address
 * shows where a process's first thread enters the program; the other places
 * are PROVISIONAL. Borland's runtime takes the last two words of the stack for
 * its own when a program starts, so the frame must not be there.
 */
#define FIRST_FRAME_DEPTH 0x98
#define FIRST_ENTRY_DEPTH 0x1C4
#define THREAD_FRAME_DEPTH 0x48
#define THREAD_ENTRY_DEPTH 0x68

/* What is pushed on the way there. */
#define FRAME_SIZE 8
#define WORD_SIZE 4

.section .text.user_startup, "ax"

.globl user_startup_code
user_startup_code:

/*
 * The thread arrives at the top of its stack. The first thing it does is say
 * so, from here, so the kernel sees the state it arrived with before anything
 * has changed it. Then it puts KERNEL32's base frame on the stack, as every
 * Windows 95 thread starts under one, and every DLL loaded with the program
 * is attached, in loader order; one that refuses stops the process before the
 * program runs. The entry point is called as deep in the stack as Windows
 * 95's, and if it returns, that is ExitProcess(0) (kernel-abi.md section 10).
 */
.org USER_STARTUP_START
    movl $USER_STARTUP_SYSCALL_ENTERED, %eax
    int $IDT_SYSCALL_VECTOR
    subl $(FIRST_FRAME_DEPTH - FRAME_SIZE), %esp
    call seh_push_base
    subl $(FIRST_ENTRY_DEPTH - FIRST_FRAME_DEPTH - WORD_SIZE), %esp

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
 * Where every thread but a process's first starts: under KERNEL32's base
 * frame, its start routine is called as __stdcall with its one argument,
 * both handed over in registers by the thread's first frame, and what it
 * returns ends the thread. The value goes back in ECX, as for the callback
 * return.
 */
.org USER_STARTUP_THREAD, 0xCC
    cld
    subl $(THREAD_FRAME_DEPTH - FRAME_SIZE), %esp
    call seh_push_base
    subl $(THREAD_ENTRY_DEPTH - THREAD_FRAME_DEPTH - 2 * WORD_SIZE), %esp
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

/*
 * RaiseException(code, flags, count, arguments), as Windows 95's was measured
 * (Q100SEH's rec, ctx and ctx2 lines in its REF trace). The record lies in
 * RaiseException's own frame; ESI and EDX end just past the arguments in the
 * record and in the array, and ECX at -1, as that trace has them. The CONTEXT
 * a handler sees is this code's own state at the call that raises, not the
 * caller's, so Continue Execution comes back here, and RaiseException then
 * returns to its caller with EBX, ESI, EDI and EBP as they were. Only
 * EXCEPTION_NONCONTINUABLE of the flags is kept, and at most fifteen
 * arguments, none without an array to read them from.
 *
 * The exported entry is a jump placed above this body: Windows 95's resume
 * point lies below its export, and a program comparing the two sees that.
 */
#define RAISE_RECORD (-SEH_RECORD_SIZE)

raise_body:
    pushl %ebp
    movl %esp, %ebp
    subl $SEH_RECORD_SIZE, %esp
    pushl %esi
    movl 8(%ebp), %eax
    movl %eax, RAISE_RECORD + SEH_RECORD_CODE(%ebp)
    movl 12(%ebp), %eax
    andl $SEH_NONCONTINUABLE, %eax
    movl %eax, RAISE_RECORD + SEH_RECORD_FLAGS(%ebp)
    movl $0, RAISE_RECORD + SEH_RECORD_RECORD(%ebp)
    movl 20(%ebp), %edx
    movl 16(%ebp), %ecx
    testl %edx, %edx
    jnz 1f
    xorl %ecx, %ecx
1:  cmpl $SEH_RECORD_MAX_PARAMETERS, %ecx
    jbe 2f
    movl $SEH_RECORD_MAX_PARAMETERS, %ecx
2:  movl %ecx, RAISE_RECORD + SEH_RECORD_PARAMETERS(%ebp)
    leal RAISE_RECORD + SEH_RECORD_INFORMATION(%ebp), %esi
3:  decl %ecx
    js 4f
    movl (%edx), %eax
    movl %eax, (%esi)
    addl $4, %edx
    addl $4, %esi
    jmp 3b
4:  leal RAISE_RECORD(%ebp), %eax
    cmpl %eax, %eax
    call seh_raise
    popl %esi
    leave
    ret $16

/*
 * seh_raise: the record EAX points at is raised from the CONTEXT of the code
 * that called here, every register as it was at the call; EIP the address
 * the call returns to, which is the exception's address too, and ESP the
 * pointer from before the call. The x87 state goes into FloatSave through
 * FNSAVE and is put back at once, since FNSAVE leaves the unit initialised.
 * The debug registers read as zero: no program can set one here.
 */
seh_raise:
    pushfl
    subl $SEH_CONTEXT_SIZE, %esp
    movl %edi, SEH_CONTEXT_EDI(%esp)
    movl %esi, SEH_CONTEXT_ESI(%esp)
    movl %ebx, SEH_CONTEXT_EBX(%esp)
    movl %edx, SEH_CONTEXT_EDX(%esp)
    movl %ecx, SEH_CONTEXT_ECX(%esp)
    movl %eax, SEH_CONTEXT_EAX(%esp)
    movl %ebp, SEH_CONTEXT_EBP(%esp)
    movl SEH_CONTEXT_SIZE(%esp), %ecx
    movl %ecx, SEH_CONTEXT_EFLAGS(%esp)
    movl SEH_CONTEXT_SIZE + 4(%esp), %ecx
    movl %ecx, SEH_CONTEXT_EIP(%esp)
    movl %ecx, SEH_RECORD_ADDRESS(%eax)
    leal SEH_CONTEXT_SIZE + 8(%esp), %ecx
    movl %ecx, SEH_CONTEXT_ESP(%esp)
    xorl %ecx, %ecx
    movw %cs, %cx
    movl %ecx, SEH_CONTEXT_SEG_CS(%esp)
    movw %ss, %cx
    movl %ecx, SEH_CONTEXT_SEG_SS(%esp)
    movw %ds, %cx
    movl %ecx, SEH_CONTEXT_SEG_DS(%esp)
    movw %es, %cx
    movl %ecx, SEH_CONTEXT_SEG_ES(%esp)
    movw %fs, %cx
    movl %ecx, SEH_CONTEXT_SEG_FS(%esp)
    movw %gs, %cx
    movl %ecx, SEH_CONTEXT_SEG_GS(%esp)
    xorl %ecx, %ecx
    movl %ecx, SEH_CONTEXT_DR0(%esp)
    movl %ecx, SEH_CONTEXT_DR1(%esp)
    movl %ecx, SEH_CONTEXT_DR2(%esp)
    movl %ecx, SEH_CONTEXT_DR3(%esp)
    movl %ecx, SEH_CONTEXT_DR6(%esp)
    movl %ecx, SEH_CONTEXT_DR7(%esp)
    fnsave SEH_CONTEXT_FLOAT_SAVE(%esp)
    frstor SEH_CONTEXT_FLOAT_SAVE(%esp)
    movl %ecx, SEH_CONTEXT_CR0_NPX_STATE(%esp)
    movl $SEH_CONTEXT_RAISED, SEH_CONTEXT_FLAGS(%esp)
    movl %esp, %ecx
    pushl %ecx
    pushl %eax
    call seh_dispatch
    call seh_unhandled

/*
 * seh_dispatch(record, context), cdecl: the exception is offered to each
 * frame of the chain, newest first, as Windows NT's RtlDispatchException
 * offers it. It comes back only when no frame took it; a frame that answers
 * "continue execution" resumes the context and never comes back here.
 *
 * Each handler is called under a frame of the dispatch's own, so that an
 * exception raised while a handler runs is known as nested: that frame
 * answers for it with the frame whose handler was running, and every frame
 * up to that one sees EXCEPTION_NESTED_CALL. The stack pointer is put back
 * after each call, whatever the handler's convention removed.
 *
 * As Windows 95's dispatch does, a frame outside the thread's stack is
 * refused, unless the exception is that refusal itself, and so is a next
 * frame that does not lie above one that passed the exception on: either
 * raises SEH_STATUS_BAD_FRAME, never continuable, naming the exception.
 *
 * Locals: -4 the nested frame, -8 the dispatcher context a nested frame is
 * written to, -12 the frame being offered; at -24 the dispatch's own frame:
 * its link, its handler, and the frame whose handler it guards.
 */
#define DISPATCH_NESTED (-4)
#define DISPATCH_CONTEXT (-8)
#define DISPATCH_FRAME (-12)
#define DISPATCH_GUARD (-24)
#define DISPATCH_GUARDED (-16)
#define DISPATCH_LOCALS 24

/* From Wine's call_seh_handlers (ntdll/signal_i386.c), changed December 2026. */
seh_dispatch:
    pushl %ebp
    movl %esp, %ebp
    subl $DISPATCH_LOCALS, %esp
    pushl %ebx
    pushl %esi
    pushl %edi
    movl $0, DISPATCH_NESTED(%ebp)
    movl %fs:SEH_TIB_EXCEPTION_LIST, %eax
    movl %eax, DISPATCH_FRAME(%ebp)

dispatch_next:
    movl DISPATCH_FRAME(%ebp), %ebx
    cmpl $SEH_CHAIN_END, %ebx
    je dispatch_unhandled

    movl 8(%ebp), %esi
    cmpl $SEH_STATUS_BAD_FRAME, SEH_RECORD_CODE(%esi)
    je 5f
    cmpl %fs:SEH_TIB_STACK_LIMIT, %ebx
    jb dispatch_bad_frame
    movl %fs:SEH_TIB_STACK_BASE, %eax
    subl $8, %eax
    cmpl %eax, %ebx
    ja dispatch_bad_frame
5:
    movl $0, DISPATCH_CONTEXT(%ebp)
    movl %ebx, DISPATCH_GUARDED(%ebp)
    call 1f
1:  popl %eax
    addl $(seh_nested_guard - 1b), %eax
    movl %eax, DISPATCH_GUARD + 4(%ebp)
    movl %fs:SEH_TIB_EXCEPTION_LIST, %eax
    movl %eax, DISPATCH_GUARD(%ebp)
    leal DISPATCH_GUARD(%ebp), %eax
    movl %eax, %fs:SEH_TIB_EXCEPTION_LIST

    cld
    leal DISPATCH_CONTEXT(%ebp), %eax
    pushl %eax
    pushl 12(%ebp)
    pushl %ebx
    pushl 8(%ebp)
    call *4(%ebx)
    leal -(DISPATCH_LOCALS + 12)(%ebp), %esp

    movl DISPATCH_GUARD(%ebp), %ecx
    movl %ecx, %fs:SEH_TIB_EXCEPTION_LIST
    movl DISPATCH_FRAME(%ebp), %ebx
    movl 8(%ebp), %esi

    cmpl DISPATCH_NESTED(%ebp), %ebx
    jne 2f
    andl $~SEH_NESTED_CALL, SEH_RECORD_FLAGS(%esi)
    movl $0, DISPATCH_NESTED(%ebp)
2:
    cmpl $SEH_CONTINUE_SEARCH, %eax
    je dispatch_search
    cmpl $SEH_CONTINUE_EXECUTION, %eax
    je dispatch_continue
    cmpl $SEH_NESTED_EXCEPTION, %eax
    je dispatch_nested
    movl $SEH_STATUS_INVALID_DISPOSITION, %eax
    jmp dispatch_raise_status

dispatch_continue:
    testl $SEH_NONCONTINUABLE, SEH_RECORD_FLAGS(%esi)
    jz 3f
    movl $SEH_STATUS_NONCONTINUABLE_EXCEPTION, %eax
    jmp dispatch_raise_status
3:  movl 12(%ebp), %ecx
    jmp seh_restore_context

dispatch_nested:
    orl $SEH_NESTED_CALL, SEH_RECORD_FLAGS(%esi)
    movl DISPATCH_CONTEXT(%ebp), %eax
    cmpl DISPATCH_NESTED(%ebp), %eax
    jbe dispatch_search
    movl %eax, DISPATCH_NESTED(%ebp)

dispatch_search:
    movl (%ebx), %eax
    cmpl $SEH_CHAIN_END, %eax
    je 6f
    cmpl %ebx, %eax
    jbe dispatch_bad_frame
6:  movl %eax, DISPATCH_FRAME(%ebp)
    jmp dispatch_next

dispatch_bad_frame:
    movl $SEH_STATUS_BAD_FRAME, %eax
    jmp dispatch_raise_status

dispatch_unhandled:
    popl %edi
    popl %esi
    popl %ebx
    leave
    ret

/*
 * A handler's answer the exception cannot take raises a new exception, never
 * continuable, whose record names this one, offered from the top again with
 * the same context.
 */
dispatch_raise_status:
    subl $SEH_RECORD_SIZE, %esp
    movl %esp, %edi
    pushl %eax
    movl $(SEH_RECORD_SIZE >> 2), %ecx
    xorl %eax, %eax
    rep stosl
    popl %eax
    movl %eax, SEH_RECORD_CODE(%esp)
    movl $SEH_NONCONTINUABLE, SEH_RECORD_FLAGS(%esp)
    movl %esi, SEH_RECORD_RECORD(%esp)
    movl SEH_RECORD_ADDRESS(%esi), %eax
    movl %eax, SEH_RECORD_ADDRESS(%esp)
    movl %esp, %edi
    pushl 12(%ebp)
    pushl %edi
    call seh_dispatch
    call seh_unhandled

/*
 * The dispatch's own frame: an exception raised while a handler runs is a
 * nested one, and the frame whose handler was running is what it answers
 * with. An unwind passing through is no exception of its own.
 */
/* From Wine's raise_handler (ntdll/signal_i386.c), changed December 2026. */
seh_nested_guard:
    movl 4(%esp), %eax
    testl $(SEH_UNWINDING | SEH_EXIT_UNWIND), SEH_RECORD_FLAGS(%eax)
    jnz 1f
    movl 8(%esp), %eax
    movl 8(%eax), %eax
    movl 16(%esp), %ecx
    movl %eax, (%ecx)
    movl $SEH_NESTED_EXCEPTION, %eax
    ret
1:  movl $SEH_CONTINUE_SEARCH, %eax
    ret

/*
 * Execution goes on from the CONTEXT ECX points at, through the kernel: only
 * it can load every register a CONTEXT names, its segments included, and
 * see that they are ones a program may run with (ADR-264).
 */
seh_restore_context:
    movl $SYSCALL_SEH_CONTINUE, %eax
    int $IDT_SYSCALL_VECTOR

/*
 * seh_unhandled(record, context), cdecl: no frame took the exception, not
 * even a base frame, which a program can take off. It goes as the base
 * frame's handler sends it: shown to UnhandledExceptionFilter, which goes on
 * from the context on "continue execution", unless the exception cannot be
 * continued; anything else ends the process with -1.
 */
seh_unhandled:
    pushl %ebp
    movl %esp, %ebp
    pushl 12(%ebp)
    pushl 8(%ebp)
    pushl %esp
    cld
    call seh_unhandled_filter
    movl %ebp, %esp
    cmpl $-1, %eax
    jne 3f
    movl 8(%ebp), %ecx
    testl $SEH_NONCONTINUABLE, SEH_RECORD_FLAGS(%ecx)
    jnz 3f
    movl 12(%ebp), %ecx
    jmp seh_restore_context
3:
    movl 8(%ebp), %edx
    movl SEH_RECORD_CODE(%edx), %ecx
    movl $SYSCALL_SEH_UNHANDLED, %eax
    int $IDT_SYSCALL_VECTOR

/*
 * seh_push_base: KERNEL32's base frame, pushed on the caller's stack and
 * made the head of the chain, as every Windows 95 thread starts under one
 * (Q100SEH's bind and tset lines). EAX and ECX are lost.
 */
seh_push_base:
    popl %ecx
    call 1f
1:  popl %eax
    addl $(seh_base_handler - 1b), %eax
    pushl %eax
    pushl %fs:SEH_TIB_EXCEPTION_LIST
    movl %esp, %fs:SEH_TIB_EXCEPTION_LIST
    jmp *%ecx

/*
 * The base frame's handler: an unwind passes it by. An exception is shown to
 * UnhandledExceptionFilter; "continue execution" goes on from its context,
 * and any other answer ends the process with -1, as Windows 95's base frames
 * end it, its DLLs not told.
 */
seh_base_handler:
    movl 4(%esp), %eax
    testl $(SEH_UNWINDING | SEH_EXIT_UNWIND), SEH_RECORD_FLAGS(%eax)
    jnz 2f
    pushl 12(%esp)
    pushl %eax
    pushl %esp
    cld
    call seh_unhandled_filter
    addl $8, %esp
    cmpl $-1, %eax
    jne 1f
    movl $SEH_CONTINUE_EXECUTION, %eax
    ret
1:  movl 4(%esp), %edx
    movl SEH_RECORD_CODE(%edx), %ecx
    movl $SYSCALL_SEH_UNHANDLED, %eax
    int $IDT_SYSCALL_VECTOR
2:  movl $SEH_CONTINUE_SEARCH, %eax
    ret

/*
 * UnhandledExceptionFilter(pointers), __stdcall, as Windows 95's: the filter
 * SetUnhandledExceptionFilter keeps is called with the pointers, and an
 * answer other than "continue search" is the answer. Otherwise the kernel's
 * own body says the exception went unhandled and answers "execute handler",
 * as Windows 95's does with no box to show (ADR-033).
 */
seh_unhandled_filter:
    movl USER_STARTUP_BLOCK + USER_STARTUP_TOP_FILTER, %eax
    testl %eax, %eax
    jz 1f
    pushl 4(%esp)
    cld
    call *%eax
    testl %eax, %eax
    jz 1f
    ret $4
1:  movl $USER_STARTUP_SYSCALL_UNHANDLED_FILTER, %eax
    int $IDT_SYSCALL_VECTOR
    ret $4

/*
 * RtlUnwind(target frame, target IP, record, return value), as Windows 95's
 * (Q100SEH's roles 8 to 10): every frame newer than the target is told it is
 * being unwound and taken off the chain, newest first, and the call returns
 * to its caller with the return value in EAX, EBX zero and ESI the record;
 * the target IP is not used, as it is not on i386. With no record, one of
 * SEH_STATUS_UNWIND_RECORD is made. With no target frame every frame is
 * unwound, with EXCEPTION_EXIT_UNWIND set, and when the chain ends the
 * record is raised; so it is when a target is never met. A frame outside the
 * thread's stack raises SEH_STATUS_BAD_FRAME, as the dispatch's own check
 * does.
 *
 * Each handler is called under a frame of the unwind's own: an unwind that
 * reaches it from inside the handler has collided with this one, and is
 * sent on from the frame this one was unwinding.
 *
 * Locals: -4 the dispatcher context, -16 the unwind's own frame (link,
 * handler, guarded frame), the record made when none is given, and the
 * CONTEXT the handlers are handed.
 */
#define UNWIND_DISPATCHER (-4)
#define UNWIND_GUARD (-16)
#define UNWIND_GUARDED (-8)
#define UNWIND_RECORD (UNWIND_GUARD - SEH_RECORD_SIZE)
#define UNWIND_CONTEXT (UNWIND_RECORD - SEH_CONTEXT_SIZE)
#define UNWIND_LOCALS (16 + SEH_RECORD_SIZE + SEH_CONTEXT_SIZE)

/* From Wine's RtlUnwind (ntdll/signal_i386.c), changed December 2026. */
unwind_body:
    pushl %ebp
    movl %esp, %ebp
    subl $UNWIND_LOCALS, %esp
    pushl %ebx
    pushl %esi
    pushl %edi

    leal UNWIND_CONTEXT(%ebp), %edi
    movl $((SEH_RECORD_SIZE + SEH_CONTEXT_SIZE) >> 2), %ecx
    xorl %eax, %eax
    cld
    rep stosl
    movl $SEH_CONTEXT_FULL, UNWIND_CONTEXT + SEH_CONTEXT_FLAGS(%ebp)
    movl -4 - UNWIND_LOCALS(%ebp), %eax
    movl %eax, UNWIND_CONTEXT + SEH_CONTEXT_EBX(%ebp)
    movl -8 - UNWIND_LOCALS(%ebp), %eax
    movl %eax, UNWIND_CONTEXT + SEH_CONTEXT_ESI(%ebp)
    movl -12 - UNWIND_LOCALS(%ebp), %eax
    movl %eax, UNWIND_CONTEXT + SEH_CONTEXT_EDI(%ebp)
    movl 0(%ebp), %eax
    movl %eax, UNWIND_CONTEXT + SEH_CONTEXT_EBP(%ebp)
    movl 4(%ebp), %eax
    movl %eax, UNWIND_CONTEXT + SEH_CONTEXT_EIP(%ebp)
    leal 24(%ebp), %eax
    movl %eax, UNWIND_CONTEXT + SEH_CONTEXT_ESP(%ebp)
    movl 20(%ebp), %eax
    movl %eax, UNWIND_CONTEXT + SEH_CONTEXT_EAX(%ebp)

    movl 16(%ebp), %esi
    testl %esi, %esi
    jnz 1f
    leal UNWIND_RECORD(%ebp), %esi
    movl $SEH_STATUS_UNWIND_RECORD, SEH_RECORD_CODE(%esi)
    movl 4(%ebp), %eax
    movl %eax, SEH_RECORD_ADDRESS(%esi)
1:
    orl $SEH_UNWINDING, SEH_RECORD_FLAGS(%esi)
    cmpl $0, 8(%ebp)
    jne 2f
    orl $SEH_EXIT_UNWIND, SEH_RECORD_FLAGS(%esi)
2:
    movl %fs:SEH_TIB_EXCEPTION_LIST, %ebx

unwind_next:
    cmpl $SEH_CHAIN_END, %ebx
    je unwind_chain_end
    cmpl 8(%ebp), %ebx
    je unwind_done
    cmpl $SEH_STATUS_BAD_FRAME, SEH_RECORD_CODE(%esi)
    je 8f
    cmpl %fs:SEH_TIB_STACK_LIMIT, %ebx
    jb 9f
    movl %fs:SEH_TIB_STACK_BASE, %eax
    subl $8, %eax
    cmpl %eax, %ebx
    jbe 8f
9:  movl $SEH_STATUS_BAD_FRAME, %eax
    jmp unwind_raise_status
8:
    movl $0, UNWIND_DISPATCHER(%ebp)
    movl %ebx, UNWIND_GUARDED(%ebp)
    call 4f
4:  popl %eax
    addl $(seh_unwind_guard - 4b), %eax
    movl %eax, UNWIND_GUARD + 4(%ebp)
    movl %fs:SEH_TIB_EXCEPTION_LIST, %eax
    movl %eax, UNWIND_GUARD(%ebp)
    leal UNWIND_GUARD(%ebp), %eax
    movl %eax, %fs:SEH_TIB_EXCEPTION_LIST

    cld
    leal UNWIND_DISPATCHER(%ebp), %eax
    pushl %eax
    leal UNWIND_CONTEXT(%ebp), %eax
    pushl %eax
    pushl %ebx
    pushl %esi
    call *4(%ebx)
    leal -(UNWIND_LOCALS + 12)(%ebp), %esp

    movl UNWIND_GUARD(%ebp), %ecx
    movl %ecx, %fs:SEH_TIB_EXCEPTION_LIST
    movl UNWIND_GUARDED(%ebp), %ebx
    movl 16(%ebp), %esi
    testl %esi, %esi
    jnz 5f
    leal UNWIND_RECORD(%ebp), %esi
5:
    cmpl $SEH_CONTINUE_SEARCH, %eax
    je 6f
    cmpl $SEH_COLLIDED_UNWIND, %eax
    jne 7f
    movl UNWIND_DISPATCHER(%ebp), %ebx
6:
    movl (%ebx), %ebx
    movl %ebx, %fs:SEH_TIB_EXCEPTION_LIST
    jmp unwind_next
7:
    movl $SEH_STATUS_INVALID_DISPOSITION, %eax

/* As the dispatch's: a new noncontinuable exception naming the record. */
unwind_raise_status:
    subl $SEH_RECORD_SIZE, %esp
    movl %esp, %edi
    pushl %eax
    movl $(SEH_RECORD_SIZE >> 2), %ecx
    xorl %eax, %eax
    rep stosl
    popl %eax
    movl %eax, SEH_RECORD_CODE(%esp)
    movl $SEH_NONCONTINUABLE, SEH_RECORD_FLAGS(%esp)
    movl %esi, SEH_RECORD_RECORD(%esp)
    movl SEH_RECORD_ADDRESS(%esi), %eax
    movl %eax, SEH_RECORD_ADDRESS(%esp)
    movl %esp, %edi
    leal UNWIND_CONTEXT(%ebp), %eax
    pushl %eax
    pushl %edi
    call seh_dispatch
    call seh_unhandled

/*
 * The chain ran out: the target was the chain's end, or none, or one never
 * met. Only the first is an unwind finished; otherwise the record is raised,
 * and the unwind ends here should a filter go on from it.
 */
unwind_chain_end:
    cmpl $SEH_CHAIN_END, 8(%ebp)
    je unwind_done
    movl %esi, %eax
    call seh_raise

unwind_done:
    movl 20(%ebp), %eax
    popl %edi
    addl $8, %esp
    xorl %ebx, %ebx
    leave
    ret $16

/*
 * The unwind's own frame: another unwind reaching it has collided with
 * this one, and goes on from the frame this one was unwinding. An
 * exception passing is no business of it.
 */
/* From Wine's unwind_handler (ntdll/signal_i386.c), changed December 2026. */
seh_unwind_guard:
    movl 4(%esp), %eax
    testl $(SEH_UNWINDING | SEH_EXIT_UNWIND), SEH_RECORD_FLAGS(%eax)
    jz 1f
    movl 8(%esp), %eax
    movl 8(%eax), %eax
    movl 16(%esp), %ecx
    movl %eax, (%ecx)
    movl $SEH_COLLIDED_UNWIND, %eax
    ret
1:  movl $SEH_CONTINUE_SEARCH, %eax
    ret

/*
 * The exported entries, each in a slot of its own after the code above, so
 * that what the bodies grow by moves no export (ADR-263).
 */
.org USER_STARTUP_IS_BAD_STRING_PTR_W, 0xCC
    xorl %eax, %eax
    ret $8

.org USER_STARTUP_RAISE_EXCEPTION, 0xCC
    jmp raise_body

.org USER_STARTUP_RTL_UNWIND, 0xCC
    jmp unwind_body

.org USER_STARTUP_UNHANDLED_FILTER, 0xCC
    jmp seh_unhandled_filter

.org USER_STARTUP_FAULT, 0xCC
    call seh_dispatch
    call seh_unhandled

.org USER_STARTUP_DEBUG_BREAK, 0xCC
    int3
    ret

/* The epilog keeps EAX and EDX, the answer of the routine it follows. */
.org USER_STARTUP_THK1632, 0xCC
    ret

/*
 * EnterCriticalSection. A program's structure only names its section and stays
 * as it is (ADR-160); what changes is the section's entry at USER_SECTIONS.
 * There is one processor, so each instruction here is one step for all other
 * threads, and INC tells at once whether the section was free: whoever counts
 * it up from -1 has it, and anybody else waits for his turn in the kernel.
 *
 * What is not in the table is left to the kernel, by the call that the export
 * was before: a section past the table's end, and a structure that names none.
 * For that Windows 95 raises an access violation that the program can take. It
 * keeps EDX (Q133), and so does this, whatever the section was.
 */
.org USER_STARTUP_ENTER_SECTION, 0xCC
    movl 4(%esp), %eax
    cmpl $CRITICAL_SECTION_SET_UP, CRITICAL_SECTION_DEBUG_INFO(%eax)
    movl CRITICAL_SECTION_OWNING_THREAD(%eax), %eax
    jne 4f
    movl %eax, %ecx
    andl $USER_SECTION_INDEX_MASK, %ecx
    cmpl USER_STARTUP_BLOCK + USER_STARTUP_SECTION_COUNT, %ecx
    jae 4f
    shll $USER_SECTION_SIZE_SHIFT, %ecx
    cmpl %eax, USER_SECTIONS + USER_SECTION_NAME(%ecx)
    jne 4f
    movl USER_RUNNING + USER_RUNNING_TID, %eax
    cmpl %eax, USER_SECTIONS + USER_SECTION_OWNER(%ecx)
    je 2f
    incl USER_SECTIONS + USER_SECTION_WANTED(%ecx)
    jnz 3f
1:  movl %eax, USER_SECTIONS + USER_SECTION_OWNER(%ecx)
    ret $4
2:  incl USER_SECTIONS + USER_SECTION_AGAIN(%ecx)
    ret $4
3:  pushl %edx
    movl USER_SECTIONS + USER_SECTION_NAME(%ecx), %edx
    movl $SYSCALL_SECTION_WAIT, %eax
    int $IDT_SYSCALL_VECTOR
    popl %edx
    testl %eax, %eax
    jz 5f
    movl USER_RUNNING + USER_RUNNING_TID, %eax
    jmp 1b
4:  movl $USER_STARTUP_SYSCALL_ENTER_SECTION, %eax
    int $IDT_SYSCALL_VECTOR
    testl %eax, %eax
    jz 5f
    ret $4
5:  pushl $0
    pushl $0
    pushl $0
    pushl $SEH_STATUS_ACCESS_VIOLATION
    call raise_body
    ret $4

/*
 * LeaveCriticalSection. A thread that does not have the section changes
 * nothing, where Windows 95 takes its leave for the owner's (Q134). The owner
 * is taken out before the count goes down: the moment it has, another thread
 * may be in and have put itself there. ECX and EDX are kept, as Windows 95
 * keeps them where nobody waits (Q133).
 */
.org USER_STARTUP_LEAVE_SECTION, 0xCC
    movl 4(%esp), %eax
    cmpl $CRITICAL_SECTION_SET_UP, CRITICAL_SECTION_DEBUG_INFO(%eax)
    movl CRITICAL_SECTION_OWNING_THREAD(%eax), %eax
    jne 4f
    pushl %ecx
    movl %eax, %ecx
    andl $USER_SECTION_INDEX_MASK, %ecx
    cmpl USER_STARTUP_BLOCK + USER_STARTUP_SECTION_COUNT, %ecx
    jae 5f
    shll $USER_SECTION_SIZE_SHIFT, %ecx
    cmpl %eax, USER_SECTIONS + USER_SECTION_NAME(%ecx)
    jne 5f
    movl USER_RUNNING + USER_RUNNING_TID, %eax
    cmpl %eax, USER_SECTIONS + USER_SECTION_OWNER(%ecx)
    jne 3f
    cmpl $0, USER_SECTIONS + USER_SECTION_AGAIN(%ecx)
    jne 2f
    movl $0, USER_SECTIONS + USER_SECTION_OWNER(%ecx)
    decl USER_SECTIONS + USER_SECTION_WANTED(%ecx)
    jns 1f
    popl %ecx
    ret $4
1:  pushl %edx
    movl USER_SECTIONS + USER_SECTION_NAME(%ecx), %edx
    movl $SYSCALL_SECTION_NEXT, %eax
    int $IDT_SYSCALL_VECTOR
    popl %edx
    popl %ecx
    ret $4
2:  decl USER_SECTIONS + USER_SECTION_AGAIN(%ecx)
3:  popl %ecx
4:  ret $4
5:  popl %ecx
    movl $USER_STARTUP_SYSCALL_LEAVE_SECTION, %eax
    int $IDT_SYSCALL_VECTOR
    ret $4

/*
 * What a thread keeps for itself. No other can come between the two
 * instructions that matter to it: whoever reads the block's address reads his
 * own, and goes on with it whenever his turn comes again. Windows 95 keeps ECX
 * and EDX in the two that only answer, and EDX in SetLastError, which leaves the
 * error in EAX (Q133).
 */
.org USER_STARTUP_GET_LAST_ERROR, 0xCC
    movl USER_RUNNING + USER_RUNNING_BLOCK, %eax
    movl THREAD_BLOCK_LAST_ERROR(%eax), %eax
    ret

.org USER_STARTUP_SET_LAST_ERROR, 0xCC
    movl USER_RUNNING + USER_RUNNING_BLOCK, %ecx
    movl 4(%esp), %eax
    movl %eax, THREAD_BLOCK_LAST_ERROR(%ecx)
    ret $4

.org USER_STARTUP_GET_THREAD_ID, 0xCC
    movl USER_RUNNING + USER_RUNNING_TID, %eax
    ret

/*
 * Any slot below 64 will do for both, whether TlsAlloc has given it out or not,
 * as on Windows 95 (Q135 slot). A stored zero and a failure both answer 0, so
 * TlsGetValue clears the last error where it has a value to tell, and nothing
 * else says which it was; TlsSetValue leaves it alone.
 */
.org USER_STARTUP_TLS_GET_VALUE, 0xCC
    movl USER_RUNNING + USER_RUNNING_BLOCK, %ecx
    movl 4(%esp), %eax
    cmpl $THREAD_BLOCK_TLS_SLOTS, %eax
    jae 1f
    movl THREAD_BLOCK_TLS(%ecx, %eax, 4), %eax
    movl $0, THREAD_BLOCK_LAST_ERROR(%ecx)
    ret $4
1:  movl $TLS_ERROR_NO_SLOT, THREAD_BLOCK_LAST_ERROR(%ecx)
    xorl %eax, %eax
    ret $4

.org USER_STARTUP_TLS_SET_VALUE, 0xCC
    movl USER_RUNNING + USER_RUNNING_BLOCK, %ecx
    movl 4(%esp), %eax
    cmpl $THREAD_BLOCK_TLS_SLOTS, %eax
    jae 1f
    leal THREAD_BLOCK_TLS(%ecx, %eax, 4), %ecx
    movl 8(%esp), %eax
    movl %eax, (%ecx)
    movl $1, %eax
    ret $8
1:  movl $TLS_ERROR_NO_SLOT, THREAD_BLOCK_LAST_ERROR(%ecx)
    xorl %eax, %eax
    ret $8

/*
 * Windows 95 runs on a 386, which has no XADD, so its increment and decrement
 * answer only the sign of the new value: 1, 0 or -1, wrapping as the processor
 * does (Q42SYS il). MOV leaves the flags of INC and DEC as they are. EDX is
 * kept in all three, as there (Q133).
 */
.org USER_STARTUP_INTERLOCKED_INCREMENT, 0xCC
    movl 4(%esp), %ecx
    incl (%ecx)
    movl $0, %eax
    jz 1f
    movl $1, %eax
    jns 1f
    negl %eax
1:  ret $4

.org USER_STARTUP_INTERLOCKED_DECREMENT, 0xCC
    movl 4(%esp), %ecx
    decl (%ecx)
    movl $0, %eax
    jz 1f
    movl $1, %eax
    jns 1f
    negl %eax
1:  ret $4

/* XCHG is a 386 instruction, so this one answers the old value itself (Q42SYS xchg). */
.org USER_STARTUP_INTERLOCKED_EXCHANGE, 0xCC
    movl 4(%esp), %ecx
    movl 8(%esp), %eax
    xchgl %eax, (%ecx)
    ret $8

.org USER_STARTUP_CODE_SIZE, 0xCC
.globl user_startup_code_end
user_startup_code_end:
