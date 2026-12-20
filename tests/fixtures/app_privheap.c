/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The private-heap program: Q42SYS's heap steps with Windows 95's answers. A
 * heap that grows takes a block, shrinks it in place, refuses to grow it in
 * place, and takes 3 MB more; a heap of at most 64 KiB takes three 16 KiB
 * blocks and refuses the fourth; a 2 GB heap is refused; every heap is
 * destroyed, and one used after it is gone. Then HeapValidate, a stub on
 * Windows 95, and a critical section deleted and made again. It reports what
 * it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    void *DebugInfo;
    long LockCount;
    long RecursionCount;
    unsigned long OwningThread;
    void *LockSemaphore;
    unsigned long SpinCount;
} CRITICAL_SECTION;

__declspec(dllimport) void *__stdcall HeapCreate(unsigned long flOptions,
                                                 unsigned long dwInitialSize,
                                                 unsigned long dwMaximumSize);
__declspec(dllimport) int __stdcall HeapDestroy(void *hHeap);
__declspec(dllimport) int __stdcall HeapValidate(void *hHeap, unsigned long dwFlags,
                                                 const void *lpMem);
__declspec(dllimport) void *__stdcall HeapAlloc(void *hHeap, unsigned long dwFlags,
                                                unsigned long dwBytes);
__declspec(dllimport) void *__stdcall HeapReAlloc(void *hHeap, unsigned long dwFlags,
                                                  void *lpMem, unsigned long dwBytes);
__declspec(dllimport) int __stdcall HeapFree(void *hHeap, unsigned long dwFlags, void *lpMem);
__declspec(dllimport) unsigned long __stdcall HeapSize(void *hHeap, unsigned long dwFlags,
                                                       const void *lpMem);
__declspec(dllimport) void *__stdcall GetProcessHeap(void);
__declspec(dllimport) void __stdcall InitializeCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) void __stdcall EnterCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) void __stdcall LeaveCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) void __stdcall DeleteCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define HEAP_NO_SERIALIZE 0x00000001
#define HEAP_REALLOC_IN_PLACE_ONLY 0x00000010
#define ERROR_NOT_ENOUGH_MEMORY 8
#define ERROR_INVALID_PARAMETER 87
#define ERROR_CALL_NOT_IMPLEMENTED 120
#define ERROR_LOCKED 212
#define KEPT 0xF00DUL

static unsigned long before_call;
static int stack_balanced = 1;
static CRITICAL_SECTION section;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* Q42SYS heap, shrink, grow_inplace, free and big. */
static int growable_right(void *growable)
{
    unsigned char *block;
    unsigned char *moved;
    unsigned long size;
    int right = 1;

    CALL(block = HeapAlloc(growable, 0, 100));
    right = right && block != 0 && (unsigned long) block > (unsigned long) growable;
    CALL(size = HeapSize(growable, 0, block));
    right = right && size == 100;
    CALL(moved = HeapReAlloc(growable, HEAP_REALLOC_IN_PLACE_ONLY, block, 50));
    CALL(size = HeapSize(growable, 0, moved));
    right = right && moved == block && size == 52;
    SetLastError(KEPT);
    CALL(moved = HeapReAlloc(growable, HEAP_REALLOC_IN_PLACE_ONLY, block, 100000));
    right = right && moved == 0 && GetLastError() == ERROR_LOCKED;
    SetLastError(KEPT);
    CALL(right = right && HeapFree(growable, 0, block) != 0);
    CALL(block = HeapAlloc(growable, 0, 3000000));
    right = right && block != 0 && GetLastError() == KEPT;

    return right;
}

/* Q42SYS bounded, over_max and huge. */
static int bounded_right(void *bounded)
{
    void *block;
    unsigned long count = 0;
    void *huge_heap;
    int right;

    for (;;) {
        CALL(block = HeapAlloc(bounded, 0, 16384));
        if (block == 0 || count >= 64) {
            break;
        }
        count++;
    }
    right = count == 3 && GetLastError() == ERROR_NOT_ENOUGH_MEMORY;
    SetLastError(KEPT);
    CALL(block = HeapAlloc(bounded, 0, 70000));
    right = right && block == 0 && GetLastError() == ERROR_NOT_ENOUGH_MEMORY;
    SetLastError(KEPT);
    CALL(huge_heap = HeapCreate(0, 0x7FFFFFFFUL, 0));
    right = right && huge_heap == 0 && GetLastError() == ERROR_NOT_ENOUGH_MEMORY;

    return right;
}

/*
 * A growable heap goes on growing past eight segments of 1 MB (a game's C
 * runtime heap held more while loading a level): 24 MB in blocks of 64 KB.
 */
static int grows_far(void)
{
    void *heap;
    int right;
    unsigned long i;

    CALL(heap = HeapCreate(0, 4096, 0));
    right = heap != 0;
    for (i = 0; right && i < 384; i++) {
        void *block;

        CALL(block = HeapAlloc(heap, 0, 65536));
        right = block != 0;
    }
    CALL(right = heap != 0 && HeapDestroy(heap) != 0 && right);
    return right;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *growable;
    void *bounded;
    void *serial;
    int answer;

    CALL(growable = HeapCreate(0, 4096, 0));
    if (growable != 0 && growable != GetProcessHeap() && growable_right(growable)) {
        checks |= APP_PRIVHEAP_GROWABLE;
    }
    CALL(bounded = HeapCreate(0, 4096, 65536));
    if (bounded != 0 && bounded_right(bounded)) {
        checks |= APP_PRIVHEAP_BOUNDED;
    }
    CALL(serial = HeapCreate(HEAP_NO_SERIALIZE, 0, 0));

    /* Q42SYS destroy and the child's dead_alloc: a heap used after it went. */
    {
        int right = serial != 0;
        void *block;

        CALL(right = right && HeapDestroy(growable) != 0);
        CALL(right = right && HeapDestroy(bounded) != 0);
        CALL(right = right && HeapDestroy(serial) != 0);
        SetLastError(KEPT);
        CALL(block = HeapAlloc(growable, 0, 16));
        right = right && block == 0 && GetLastError() == ERROR_INVALID_PARAMETER;
        CALL(right = right && HeapDestroy(GetProcessHeap()) == 0);
        CALL(block = HeapAlloc(GetProcessHeap(), 0, 16));
        if (right && block != 0) {
            checks |= APP_PRIVHEAP_DESTROY;
        }
    }

    /* Q53GAME heapv: Windows 95's stub, -1 and error 120 for any heap. */
    SetLastError(KEPT);
    CALL(answer = HeapValidate(GetProcessHeap(), 0, 0));
    if (answer == -1 && GetLastError() == ERROR_CALL_NOT_IMPLEMENTED) {
        checks |= APP_PRIVHEAP_VALIDATE;
    }

    /* Q42SYS deleted and reinit: the owner goes, and the section works again. */
    CALL(InitializeCriticalSection(&section));
    CALL(EnterCriticalSection(&section));
    CALL(DeleteCriticalSection(&section));
    if (section.OwningThread == 0 && section.DebugInfo == 0) {
        CALL(InitializeCriticalSection(&section));
        CALL(EnterCriticalSection(&section));
        if (section.OwningThread != 0) {
            checks |= APP_PRIVHEAP_CRITSEC;
        }
        CALL(LeaveCriticalSection(&section));
        CALL(DeleteCriticalSection(&section));
    }

    if (grows_far()) {
        checks |= APP_PRIVHEAP_FAR;
    }
    if (stack_balanced) {
        checks |= APP_PRIVHEAP_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
