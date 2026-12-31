/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SHELL32's code in ring 3: the methods of the objects it hands programs,
 * __stdcall with the object first.
 *
 * The IMalloc SHGetMalloc gives every process (ADR-241): AddRef and Release
 * answer 1 and change nothing, as on Windows 95; DidAlloc answers -1 for any
 * block (Q80SHL sha). The others enter the kernel's private calls, their
 * arguments in registers.
 *
 * A folder's and its list's (ADR-663): each enters the kernel with its number
 * in ECX and the address of its arguments in EDX.
 */

#include "idt.h"
#include "shell32_code.h"
#include "user_startup.h"

.section .text.shell32_code, "ax"

.globl shell32_code
shell32_code:

.org SHELL32_CODE_MALLOC
    .long SHELL32_CODE_MALLOC_TABLE

.org SHELL32_CODE_MALLOC_TABLE
    .long SHELL32_CODE_QUERY_INTERFACE
    .long SHELL32_CODE_ADD_REF
    .long SHELL32_CODE_RELEASE
    .long SHELL32_CODE_ALLOC
    .long SHELL32_CODE_REALLOC
    .long SHELL32_CODE_FREE
    .long SHELL32_CODE_GET_SIZE
    .long SHELL32_CODE_DID_ALLOC
    .long SHELL32_CODE_HEAP_MINIMIZE

/* A table of @p count methods, whose stubs begin at @p methods. */
.macro method_table methods, count
    .set method, 0
    .rept \count
    .long \methods + method * SHELL32_CODE_METHOD_SIZE
    .set method, method + 1
    .endr
.endm

.org SHELL32_CODE_FOLDER_TABLE
    method_table SHELL32_CODE_FOLDER_METHODS, SHELL32_CODE_FOLDER_METHOD_COUNT

.org SHELL32_CODE_LIST_TABLE
    method_table SHELL32_CODE_LIST_METHODS, SHELL32_CODE_LIST_METHOD_COUNT

/* HRESULT QueryInterface(this, REFIID riid, void **ppv) */
.org SHELL32_CODE_QUERY_INTERFACE, 0xCC
    movl 8(%esp), %ecx
    movl 12(%esp), %edx
    movl $SYSCALL_SHELL_MALLOC_QUERY, %eax
    int $IDT_SYSCALL_VECTOR
    ret $12

/* ULONG AddRef(this) and Release(this) */
.org SHELL32_CODE_ADD_REF, 0xCC
    movl $1, %eax
    ret $4

.org SHELL32_CODE_RELEASE, 0xCC
    movl $1, %eax
    ret $4

/* void *Alloc(this, ULONG cb) */
.org SHELL32_CODE_ALLOC, 0xCC
    movl 8(%esp), %ecx
    movl $SYSCALL_SHELL_MALLOC_ALLOC, %eax
    int $IDT_SYSCALL_VECTOR
    ret $8

/* void *Realloc(this, void *pv, ULONG cb) */
.org SHELL32_CODE_REALLOC, 0xCC
    movl 8(%esp), %ecx
    movl 12(%esp), %edx
    movl $SYSCALL_SHELL_MALLOC_REALLOC, %eax
    int $IDT_SYSCALL_VECTOR
    ret $12

/* void Free(this, void *pv) */
.org SHELL32_CODE_FREE, 0xCC
    movl 8(%esp), %ecx
    movl $SYSCALL_SHELL_MALLOC_FREE, %eax
    int $IDT_SYSCALL_VECTOR
    ret $8

/* ULONG GetSize(this, void *pv) */
.org SHELL32_CODE_GET_SIZE, 0xCC
    movl 8(%esp), %ecx
    movl $SYSCALL_SHELL_MALLOC_SIZE, %eax
    int $IDT_SYSCALL_VECTOR
    ret $8

/* int DidAlloc(this, void *pv) */
.org SHELL32_CODE_DID_ALLOC, 0xCC
    movl $-1, %eax
    ret $8

/* void HeapMinimize(this) */
.org SHELL32_CODE_HEAP_MINIMIZE, 0xCC
    ret $4

/* The stub of the method numbered @p method, whose @p arguments it takes off the stack. */
.macro method_stub methods, call, arguments
.org \methods + method * SHELL32_CODE_METHOD_SIZE, 0xCC
    movl $method, %ecx
    leal 4(%esp), %edx
    movl $\call, %eax
    int $IDT_SYSCALL_VECTOR
    ret $(4 * \arguments)
    .set method, method + 1
.endm

#define FOLDER_METHOD(name, arguments)                                                             \
    method_stub SHELL32_CODE_FOLDER_METHODS, SYSCALL_SHELL_FOLDER, arguments;
#define LIST_METHOD(name, arguments)                                                               \
    method_stub SHELL32_CODE_LIST_METHODS, SYSCALL_SHELL_FOLDER_LIST, arguments;

    .set method, 0
    SHELL32_FOLDER_METHODS(FOLDER_METHOD)
    .set method, 0
    SHELL32_LIST_METHODS(LIST_METHOD)

/* DWORD ThreadProc(DWORD how) */
.org SHELL32_CODE_END_SESSION, 0xCC
    movl 4(%esp), %ecx
    movl $SYSCALL_SHELL_END_SESSION, %eax
    int $IDT_SYSCALL_VECTOR
    ret $4

.org SHELL32_CODE_SIZE, 0xCC
.globl shell32_code_end
shell32_code_end:
