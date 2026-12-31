/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Assembled into the kernel but never run there: the image builder copies
 * these bytes into USER32 at 0xBFF60000. Position independent, and reaching
 * the kernel only through the syscall gate.
 */

#include "idt.h"
#include "user32_code.h"
#include "user_startup.h"

.section .text.user32_code, "ax"

.globl user32_code
user32_code:

/*
 * LRESULT DispatchMessageA(const MSG *msg), __stdcall.
 *
 * The kernel resolves the message's window to its procedure as it stands now,
 * so a MSG the program rewrote since GetMessageA is judged by what it says,
 * and returns 0 when there is nothing to call. A WM_TIMER that carries a
 * TIMERPROC goes to that instead, with the message's time in place of the
 * procedure's own address, as Windows 95 calls it (Q05TIMER).
 */
.org USER32_CODE_DISPATCH_MESSAGE
    pushl %ebp
    movl %esp, %ebp
    pushl %esi
    movl 8(%ebp), %esi

    movl %esi, %ecx
    movl $SYSCALL_DISPATCH_TARGET, %eax
    int $IDT_SYSCALL_VECTOR
    testl %eax, %eax
    jz 2f

    movl USER32_MSG_LPARAM(%esi), %edx
    cmpl $USER32_WM_TIMER, USER32_MSG_MESSAGE(%esi)
    jne 1f
    testl %edx, %edx
    jz 1f
    movl USER32_MSG_TIME(%esi), %edx
1:
    pushl %edx
    pushl USER32_MSG_WPARAM(%esi)
    pushl USER32_MSG_MESSAGE(%esi)
    pushl USER32_MSG_HWND(%esi)
    call *%eax
2:
    popl %esi
    popl %ebp
    ret $4

.org USER32_CODE_STATIC_PROC, 0xCC
    movl $SYSCALL_CLASS_PROCEDURE, %eax
    movl $USER32_CLASS_STATIC, %ecx
    int $IDT_SYSCALL_VECTOR
    ret $16

.org USER32_CODE_BUTTON_PROC, 0xCC
    movl $SYSCALL_CLASS_PROCEDURE, %eax
    movl $USER32_CLASS_BUTTON, %ecx
    int $IDT_SYSCALL_VECTOR
    ret $16

.org USER32_CODE_EDIT_PROC, 0xCC
    movl $SYSCALL_CLASS_PROCEDURE, %eax
    movl $USER32_CLASS_EDIT, %ecx
    int $IDT_SYSCALL_VECTOR
    ret $16

/*
 * BOOL IsDialogMessageA(HWND dialog, MSG *msg), __stdcall.
 *
 * The kernel does the dialog's part: 0 is not the dialog's message, 1 is
 * taken, 2 is to be dispatched here, as DispatchMessageA would, the key
 * already translated (ADR-098).
 */
.org USER32_CODE_IS_DIALOG_MESSAGE, 0xCC
    pushl %ebp
    movl %esp, %ebp
    movl 8(%ebp), %ecx
    movl 12(%ebp), %edx
    movl $SYSCALL_DIALOG_MESSAGE, %eax
    int $IDT_SYSCALL_VECTOR
    cmpl $2, %eax
    jne 1f
    pushl 12(%ebp)
    call user32_code + USER32_CODE_DISPATCH_MESSAGE
    movl $1, %eax
1:
    popl %ebp
    ret $8

/*
 * CallWindowProcA(procedure, hwnd, message, wParam, lParam) is the procedure
 * called with the last four: its address comes off the stack and the
 * procedure returns straight to the caller, taking its four arguments. A
 * NULL procedure answers 0.
 */
.org USER32_CODE_CALL_WINDOW_PROC, 0xCC
    popl %eax
    popl %ecx
    pushl %eax
    testl %ecx, %ecx
    jz 1f
    jmp *%ecx
1:
    xorl %eax, %eax
    ret $16

.org USER32_CODE_DIALOG_PROC, 0xCC
    movl $SYSCALL_CLASS_PROCEDURE, %eax
    movl $USER32_CLASS_DIALOG, %ecx
    int $IDT_SYSCALL_VECTOR
    ret $16

/*
 * int wsprintfA(char *output, const char *format, ...), __cdecl.
 *
 * As on Windows, this is wvsprintfA with the list of the arguments after the
 * format: the inner call is that export's own syscall, entered with a
 * return address on the stack as a thunk would have it, and the outer
 * return leaves the arguments for the caller to take off.
 */
.org USER32_CODE_WSPRINTF, 0xCC
    leal 12(%esp), %eax
    pushl %eax
    pushl 12(%esp)
    pushl 12(%esp)
    call 1f
    ret
1:
    movl $USER32_SYSCALL_WVSPRINTFA, %eax
    int $IDT_SYSCALL_VECTOR
    ret $12

.org USER32_CODE_LISTBOX_PROC, 0xCC
    movl $SYSCALL_CLASS_PROCEDURE, %eax
    movl $USER32_CLASS_LISTBOX, %ecx
    int $IDT_SYSCALL_VECTOR
    ret $16

.org USER32_CODE_SCROLLBAR_PROC, 0xCC
    movl $SYSCALL_CLASS_PROCEDURE, %eax
    movl $USER32_CLASS_SCROLLBAR, %ecx
    int $IDT_SYSCALL_VECTOR
    ret $16

.org USER32_CODE_COMBOBOX_PROC, 0xCC
    movl $SYSCALL_CLASS_PROCEDURE, %eax
    movl $USER32_CLASS_COMBOBOX, %ecx
    int $IDT_SYSCALL_VECTOR
    ret $16

.org USER32_CODE_DDE_PROC, 0xCC
    movl $SYSCALL_CLASS_PROCEDURE, %eax
    movl $USER32_CLASS_DDE, %ecx
    int $IDT_SYSCALL_VECTOR
    ret $16

.org USER32_CODE_MENU_PROC, 0xCC
    movl $SYSCALL_CLASS_PROCEDURE, %eax
    movl $USER32_CLASS_MENU, %ecx
    int $IDT_SYSCALL_VECTOR
    ret $16

.org USER32_CODE_SETTINGS_TEXT, 0xCC
    .asciz "Windows"

.org USER32_CODE_DESKTOP_TEXT, 0xCC
    .asciz "Desktop"

.org USER32_CODE_TREE_PROC, 0xCC
    movl $SYSCALL_CLASS_PROCEDURE, %eax
    movl $USER32_CLASS_TREE, %ecx
    int $IDT_SYSCALL_VECTOR
    ret $16

.org USER32_CODE_MDI_CLIENT_PROC, 0xCC
    movl $SYSCALL_CLASS_PROCEDURE, %eax
    movl $USER32_CLASS_MDI_CLIENT, %ecx
    int $IDT_SYSCALL_VECTOR
    ret $16

.org USER32_CODE_FAKE_DESKTOP_PROC, 0xCC
    movl $SYSCALL_CLASS_PROCEDURE, %eax
    movl $USER32_CLASS_FAKE_DESKTOP, %ecx
    int $IDT_SYSCALL_VECTOR
    ret $16

.org USER32_CODE_SIZE, 0
.globl user32_code_end
user32_code_end:
