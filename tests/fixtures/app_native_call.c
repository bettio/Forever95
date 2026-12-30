/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling
 * of the API it calls.
 */

/*
 * What an emulated DLL of ours has done as native code (native_call.h), asked for
 * here by a program itself: DirectDraw's copy, over memory of the program's. The
 * processor stands for the program's rights there as anywhere: a page that is
 * not there in the middle of the picture, and one that can only be read, are
 * exceptions of the program's at its INT, with the address and what was done
 * there, and a handler that mends it has all of it done. The same INT without the
 * mark, or for a function that there is not, is a fault, as on a PC. A bit of the
 * exit code each.
 */

#include "native_call.h"

#define NATIVE_DONE 0x01U
#define NATIVE_NO_MARK 0x02U
#define NATIVE_NO_NUMBER 0x04U
#define NATIVE_PAGE_GIVEN 0x08U
#define NATIVE_RIGHT_GIVEN 0x10U
#define NATIVE_SOURCE_GIVEN 0x20U

#define PAGE_SIZE 0x1000UL
#define PAGE_READONLY 0x02UL
#define PAGE_READWRITE 0x04UL
#define MEM_COMMIT 0x1000UL
#define MEM_RESERVE 0x2000UL
#define MEM_DECOMMIT 0x4000UL
#define EXCEPTION_ACCESS_VIOLATION 0xC0000005UL
#define CONTINUE_EXECUTION 0
#define CONTINUE_SEARCH 1
#define CONTEXT_EIP 46
#define INT_SIZE 2UL

/*
 * Two pictures of three pages each, 256 bytes a row. The one to copy comes after
 * its copy, so that the copy is made from its first byte on.
 */
#define WIDTH 200UL
#define PITCH 256UL
#define HEIGHT 48UL
#define FROM_AT 0x50010000UL
#define TO_AT 0x50000000UL

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);
__declspec(dllimport) int __stdcall VirtualFree(void *lpAddress, unsigned long dwSize,
                                                unsigned long dwFreeType);
__declspec(dllimport) int __stdcall VirtualProtect(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flNewProtect,
                                                   unsigned long *lpflOldProtect);

typedef struct
{
    unsigned long code;
    unsigned long flags;
    void *record;
    unsigned long address;
    unsigned long parameters;
    unsigned long information[15];
} Record;

typedef struct
{
    unsigned long pixels;
    unsigned long pitch;
    unsigned long width;
    unsigned long height;
    unsigned long bytes_per_pixel;
} View;

static const View to = {TO_AT, PITCH, WIDTH, HEIGHT, 1};
static const View from = {FROM_AT, PITCH, WIDTH, HEIGHT, 1};

/* What the handler saw: how often it was called, and the last fault. */
static volatile unsigned long faults;
static unsigned long fault_eip;
static unsigned long fault_kind;
static unsigned long fault_at;
/* What it does: nothing but go on behind the INT, or give the page a right first. */
static unsigned long gives;
static unsigned int bits;

/* The INT, where a fault of its is to be. */
extern const unsigned char native_int[];

__attribute__((used)) static int __cdecl on_fault(const Record *record, void *frame,
                                                  unsigned long *context, void *dispatcher)
{
    unsigned long before;

    (void) frame;
    (void) dispatcher;
    if (record->code != EXCEPTION_ACCESS_VIOLATION) {
        return CONTINUE_SEARCH;
    }
    faults++;
    fault_eip = record->address;
    fault_kind = record->information[0];
    fault_at = record->information[1];
    if (gives == 0) {
        context[CONTEXT_EIP] += INT_SIZE;
    } else if (gives == MEM_COMMIT) {
        VirtualAlloc((void *) (fault_at & ~(PAGE_SIZE - 1UL)), PAGE_SIZE, MEM_COMMIT,
                     PAGE_READWRITE);
    } else {
        VirtualProtect((void *) (fault_at & ~(PAGE_SIZE - 1UL)), PAGE_SIZE, PAGE_READWRITE,
                       &before);
    }

    return CONTINUE_EXECUTION;
}

/* As a DLL's function: its arguments behind an address to go back to; under a handler. */
__attribute__((naked)) static void __cdecl call_native(unsigned long number, unsigned long mark,
                                                       const View *destination, const View *source,
                                                       const void *key)
{
    __asm__("movl 4(%esp), %eax\n\t"
            "movl 8(%esp), %edx\n\t"
            "movl 12(%esp), %ecx\n\t"
            "pushl $_on_fault\n\t"
            "pushl %fs:0\n\t"
            "movl %esp, %fs:0\n\t"
            "pushl 28(%esp)\n\t"
            "pushl 28(%esp)\n\t"
            "pushl %ecx\n\t"
            "pushl $0\n\t"
            ".globl _native_int\n"
            "_native_int:\n\t"
            "int $0x95\n\t"
            "addl $16, %esp\n\t"
            "popl %fs:0\n\t"
            "addl $4, %esp\n\t"
            "ret");
}

static void paint(void)
{
    unsigned char *pixels = (unsigned char *) FROM_AT;

    for (unsigned long index = 0; index < PITCH * HEIGHT; index++) {
        pixels[index] = (unsigned char) (index * 7UL + (index >> 8) + 1UL);
    }
}

/* Whether the picture is where it is to be, and beside it nothing. */
static int is_copied(void)
{
    const unsigned char *made = (const unsigned char *) TO_AT;
    const unsigned char *pixels = (const unsigned char *) FROM_AT;

    for (unsigned long index = 0; index < PITCH * HEIGHT; index++) {
        unsigned char wanted = index % PITCH < WIDTH ? pixels[index] : 0;

        if (made[index] != wanted) {
            return 0;
        }
    }

    return 1;
}

static void clear(void)
{
    unsigned char *made = (unsigned char *) TO_AT;

    for (unsigned long index = 0; index < PITCH * HEIGHT; index++) {
        made[index] = 0;
    }
}

static int is_fault_at_int(void)
{
    return faults == 1 && fault_eip == (unsigned long) native_int;
}

/* The copy with something wrong in the middle page, which the handler mends by @p right. */
static int is_mended(unsigned long right, unsigned long address, unsigned long kind)
{
    faults = 0;
    gives = right;
    call_native(NATIVE_CALL_DDRAW_BLIT_COPY, NATIVE_CALL_MARK, &to, &from, 0);

    return is_fault_at_int() && fault_kind == kind && fault_at == address && is_copied();
}

void mainCRTStartup(void)
{
    unsigned long before;

    VirtualAlloc((void *) FROM_AT, 3UL * PAGE_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    VirtualAlloc((void *) TO_AT, 3UL * PAGE_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    paint();

    call_native(NATIVE_CALL_DDRAW_BLIT_COPY, NATIVE_CALL_MARK, &to, &from, 0);
    if (faults == 0 && is_copied()) {
        bits |= NATIVE_DONE;
    }

    clear();
    call_native(NATIVE_CALL_DDRAW_BLIT_COPY, 0, &to, &from, 0);
    if (is_fault_at_int() && *(const unsigned char *) TO_AT == 0) {
        bits |= NATIVE_NO_MARK;
    }
    faults = 0;
    call_native(99UL, NATIVE_CALL_MARK, &to, &from, 0);
    if (is_fault_at_int()) {
        bits |= NATIVE_NO_NUMBER;
    }

    VirtualFree((void *) (TO_AT + PAGE_SIZE), PAGE_SIZE, MEM_DECOMMIT);
    if (is_mended(MEM_COMMIT, TO_AT + PAGE_SIZE, 1)) {
        bits |= NATIVE_PAGE_GIVEN;
    }
    clear();
    VirtualProtect((void *) (TO_AT + PAGE_SIZE), PAGE_SIZE, PAGE_READONLY, &before);
    if (is_mended(PAGE_READWRITE, TO_AT + PAGE_SIZE, 1)) {
        bits |= NATIVE_RIGHT_GIVEN;
    }
    clear();
    VirtualFree((void *) (FROM_AT + PAGE_SIZE), PAGE_SIZE, MEM_DECOMMIT);
    if (is_mended(MEM_COMMIT, FROM_AT + PAGE_SIZE, 0)) {
        bits |= NATIVE_SOURCE_GIVEN;
    }
    ExitProcess(bits);
}
