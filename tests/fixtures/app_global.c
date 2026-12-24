/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Global and Local memory, held to what Windows 95 answered Q17HEAP and
 * Q17BAD: fixed handles that are pointers, moveable handles that hold their
 * block's address, lock counts, reallocation of fixed, moveable, locked and
 * discarded blocks, the refusals and their last errors, and Local and Global
 * as one allocator apart from the process heap (ADR-100).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    void *BaseAddress;
    void *AllocationBase;
    unsigned long AllocationProtect;
    unsigned long RegionSize;
    unsigned long State;
    unsigned long Protect;
    unsigned long Type;
} MEMORY_BASIC_INFORMATION;

__declspec(dllimport) void *__stdcall GlobalAlloc(unsigned int uFlags, unsigned long dwBytes);
__declspec(dllimport) void *__stdcall GlobalLock(void *hMem);
__declspec(dllimport) int __stdcall GlobalUnlock(void *hMem);
__declspec(dllimport) void *__stdcall GlobalFree(void *hMem);
__declspec(dllimport) void *__stdcall GlobalReAlloc(void *hMem, unsigned long dwBytes,
                                                    unsigned int uFlags);
__declspec(dllimport) unsigned long __stdcall GlobalSize(void *hMem);
__declspec(dllimport) unsigned long __stdcall GlobalCompact(unsigned long dwMinFree);
__declspec(dllimport) unsigned int __stdcall GlobalFlags(void *hMem);
__declspec(dllimport) void *__stdcall GlobalHandle(const void *pMem);
__declspec(dllimport) void *__stdcall LocalAlloc(unsigned int uFlags, unsigned long uBytes);
__declspec(dllimport) void *__stdcall LocalFree(void *hMem);
__declspec(dllimport) void *__stdcall LocalHandle(const void *pMem);
__declspec(dllimport) void *__stdcall LocalReAlloc(void *hMem, unsigned long uBytes,
                                                   unsigned int uFlags);
__declspec(dllimport) void *__stdcall LocalLock(void *hMem);
__declspec(dllimport) int __stdcall LocalUnlock(void *hMem);
__declspec(dllimport) unsigned long __stdcall LocalSize(void *hMem);
__declspec(dllimport) unsigned int __stdcall LocalFlags(void *hMem);
__declspec(dllimport) void *__stdcall GetProcessHeap(void);
__declspec(dllimport) unsigned long __stdcall HeapSize(void *hHeap, unsigned long dwFlags,
                                                       const void *lpMem);
__declspec(dllimport) unsigned long __stdcall VirtualQuery(const void *lpAddress,
                                                           MEMORY_BASIC_INFORMATION *lpBuffer,
                                                           unsigned long dwLength);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define GMEM_FIXED 0x0000
#define GMEM_MOVEABLE 0x0002
#define GMEM_ZEROINIT 0x0040
#define GMEM_DISCARDED 0x4000
#define LMEM_FIXED 0x0000
#define LMEM_MOVEABLE 0x0002

#define ERROR_INVALID_HANDLE 6
#define ERROR_NOT_ENOUGH_MEMORY 8
#define ERROR_INVALID_PARAMETER 87
#define ERROR_LOCKED 212

#define SENTINEL 0xDEAD0017UL

#define GROWN_SIZE (4UL * 1024UL * 1024UL)

static unsigned long checks;

static int stack_balanced = 1;

static unsigned long before_call;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* The last error since the previous look, which puts the sentinel back. */
static unsigned long error_since(void)
{
    unsigned long error = GetLastError();

    SetLastError(SENTINEL);

    return error;
}

static unsigned long allocation_base(const void *address)
{
    MEMORY_BASIC_INFORMATION info;

    app_fill(&info, 0, sizeof(info));
    if (VirtualQuery(address, &info, sizeof(info)) != sizeof(info)) {
        return 0;
    }

    return (unsigned long) info.AllocationBase;
}

static int check_fixed(void)
{
    unsigned char *fixed;
    unsigned char *locked;
    unsigned long size;
    unsigned int flags;
    int unlocked;
    void *handle;
    void *freed;

    CALL(fixed = (unsigned char *) GlobalAlloc(GMEM_FIXED, 128));
    CALL(locked = (unsigned char *) GlobalLock(fixed));
    CALL(size = GlobalSize(fixed));
    CALL(flags = GlobalFlags(fixed));
    CALL(unlocked = GlobalUnlock(fixed));
    CALL(handle = GlobalHandle(fixed));
    if (fixed == 0) {
        return 0;
    }
    fixed[0] = 0x5A;
    fixed[127] = 0xA5;
    CALL(freed = GlobalFree(fixed));

    return ((unsigned long) fixed & 3UL) == 0 && locked == fixed && size == 128 && flags == 0 &&
           unlocked == 0 && handle == fixed && freed == 0 && error_since() == SENTINEL;
}

static int check_moveable(void)
{
    void *moveable;
    unsigned char *pointer;
    unsigned char *again;
    unsigned int flags[4];
    int unlocked[3];
    void *handle;
    unsigned long size;
    void *freed;
    int ok;

    CALL(moveable = GlobalAlloc(GMEM_MOVEABLE, 128));
    if (moveable == 0) {
        return 0;
    }
    CALL(flags[0] = GlobalFlags(moveable));
    CALL(pointer = (unsigned char *) GlobalLock(moveable));
    CALL(flags[1] = GlobalFlags(moveable));
    CALL(again = (unsigned char *) GlobalLock(moveable));
    CALL(flags[2] = GlobalFlags(moveable));
    CALL(handle = GlobalHandle(pointer));
    CALL(size = GlobalSize(moveable));

    /* The handle holds the block's address, and the lock count sits past it. */
    ok = ((unsigned long) moveable & 3UL) == 2 && pointer != 0 &&
         *(unsigned char **) moveable == pointer && ((unsigned char *) moveable)[5] == 2 &&
         again == pointer && handle == moveable && size == 128 && flags[0] == 0 &&
         flags[1] == 1 && flags[2] == 2;

    CALL(unlocked[0] = GlobalUnlock(moveable));
    CALL(unlocked[1] = GlobalUnlock(moveable));
    CALL(unlocked[2] = GlobalUnlock(moveable));
    CALL(flags[3] = GlobalFlags(moveable));
    ok = ok && unlocked[0] == 1 && unlocked[1] == 0 && unlocked[2] == 0 && flags[3] == 0 &&
         error_since() == SENTINEL;

    /* Freed while locked, which Windows 95 allowed. */
    CALL(GlobalLock(moveable));
    CALL(freed = GlobalFree(moveable));

    return ok && freed == 0;
}

static int check_realloc(void)
{
    void *fixed;
    void *after;
    void *moved;
    void *moveable;
    void *handle;
    unsigned char *pointer;
    unsigned char *now;
    unsigned long error;
    int ok;

    CALL(fixed = GlobalAlloc(GMEM_FIXED, 128));
    CALL(after = GlobalAlloc(GMEM_FIXED, 16));
    CALL(moved = GlobalReAlloc(fixed, 4096, 0));
    error = error_since();
    ok = moved == 0 && error == ERROR_LOCKED;
    CALL(moved = GlobalReAlloc(fixed, 4096, GMEM_MOVEABLE));
    ok = ok && moved != 0 && moved != fixed && ((unsigned long) moved & 3UL) == 0 &&
         GlobalSize(moved) == 4096;
    CALL(GlobalFree(moved));

    CALL(moveable = GlobalAlloc(GMEM_MOVEABLE, 128));
    CALL(pointer = (unsigned char *) GlobalLock(moveable));
    if (pointer == 0) {
        return 0;
    }
    app_fill(pointer, 0x3C, 128);
    CALL(GlobalUnlock(moveable));
    CALL(GlobalFree(after));
    CALL(after = GlobalAlloc(GMEM_FIXED, 16));
    CALL(handle = GlobalReAlloc(moveable, 4096, GMEM_ZEROINIT));
    CALL(now = (unsigned char *) GlobalLock(moveable));
    ok = ok && handle == moveable && now != 0 && *(unsigned char **) moveable == now &&
         app_all_bytes_are(now, 0x3C, 128) && app_all_bytes_are(now + 128, 0, 4096 - 128) &&
         GlobalSize(moveable) == 4096;

    CALL(GlobalFree(moveable));
    CALL(GlobalFree(after));

    return ok && error_since() == SENTINEL;
}

static int check_discarded(void)
{
    void *empty;
    void *lock;
    unsigned int flags;
    unsigned long size;
    void *handle;
    int ok;

    CALL(empty = GlobalAlloc(GMEM_MOVEABLE, 0));
    CALL(flags = GlobalFlags(empty));
    CALL(size = GlobalSize(empty));
    CALL(lock = GlobalLock(empty));
    CALL(handle = GlobalReAlloc(empty, 32, 0));

    ok = empty != 0 && flags == GMEM_DISCARDED && size == 0 && lock == 0 &&
         error_since() == SENTINEL && handle == empty && GlobalFlags(empty) == 0 &&
         GlobalSize(empty) == 32;

    CALL(GlobalFree(empty));

    return ok;
}

static int check_refusals(void)
{
    unsigned long local[4];
    void *freed;
    void *result;
    unsigned long size;
    int ok;

    CALL(freed = GlobalAlloc(GMEM_MOVEABLE, 32));
    CALL(GlobalFree(freed));
    SetLastError(SENTINEL);

    CALL(result = GlobalFree(&local[2]));
    ok = result == &local[2] && error_since() == ERROR_INVALID_PARAMETER;
    CALL(result = GlobalLock((void *) 0x12345678UL));
    ok = ok && result == 0 && error_since() == ERROR_INVALID_PARAMETER;
    CALL(result = GlobalFree(freed));
    ok = ok && result == freed && error_since() == ERROR_INVALID_HANDLE;
    CALL(result = GlobalLock(freed));
    ok = ok && result == 0 && error_since() == ERROR_INVALID_HANDLE;
    CALL(size = GlobalSize(freed));
    ok = ok && size == 0 && error_since() == ERROR_INVALID_HANDLE;
    CALL(result = GlobalReAlloc(freed, 64, GMEM_MOVEABLE));
    ok = ok && result == 0 && error_since() == ERROR_INVALID_HANDLE;
    CALL(result = GlobalFree(0));
    ok = ok && result == 0 && error_since() == ERROR_INVALID_PARAMETER;
    CALL(result = LocalFree(0));
    ok = ok && result == 0 && error_since() == SENTINEL;
    CALL(size = GlobalSize(&local[2]));
    ok = ok && size == 0 && error_since() == ERROR_INVALID_PARAMETER;
    CALL(result = GlobalAlloc(0x8000, 16));
    ok = ok && result == 0 && error_since() == ERROR_INVALID_PARAMETER;
    CALL(result = GlobalAlloc(GMEM_FIXED, 0x7FFFFFF0UL));
    ok = ok && result == 0 && error_since() == ERROR_NOT_ENOUGH_MEMORY;

    return ok;
}

/* Local and Global are one allocator, and not the process heap. */
static int check_local(void)
{
    void *global;
    void *local;
    void *moveable;
    void *reused;
    void *grown;
    unsigned char *pointer;
    unsigned long heap_size;
    void *results[3];
    int ok;

    CALL(global = GlobalAlloc(GMEM_FIXED, 64));
    CALL(local = LocalAlloc(LMEM_FIXED, 64));
    CALL(heap_size = HeapSize(GetProcessHeap(), 0, local));
    ok = local != 0 && (unsigned long) local - (unsigned long) global == 68 &&
         LocalSize(local) == 64 && GlobalSize(local) == 64 && heap_size == 64 &&
         allocation_base(local) != (unsigned long) GetProcessHeap();

    CALL(moveable = GlobalAlloc(GMEM_MOVEABLE, 32));
    CALL(GlobalFree(moveable));
    CALL(reused = LocalAlloc(LMEM_MOVEABLE, 64));
    CALL(pointer = (unsigned char *) LocalLock(reused));
    ok = ok && reused == moveable && pointer != 0 && LocalFlags(reused) == 1 &&
         GlobalFlags(reused) == 1 && GlobalLock(reused) == pointer && LocalFlags(reused) == 2 &&
         LocalHandle(pointer) == reused && LocalHandle(local) == local;
    CALL(GlobalUnlock(reused));
    CALL(LocalUnlock(reused));

    CALL(grown = LocalReAlloc(local, 1024, LMEM_MOVEABLE));
    ok = ok && grown != 0 && grown != local && LocalSize(grown) == 1024;

    CALL(results[0] = LocalFree(grown));
    CALL(results[1] = GlobalFree(reused));
    CALL(results[2] = LocalFree(global));

    return ok && results[0] == 0 && results[1] == 0 && results[2] == 0 &&
           error_since() == SENTINEL;
}

/*
 * A moveable block grown 4 KB at a time to 4 MB, as OLE's memory streams
 * grow, its first byte kept through every move and its last written each
 * time: the moves must not use up the heap (Paint's copy of a 1024x768
 * picture).
 */
static int check_grown(void)
{
    void *block = GlobalAlloc(GMEM_MOVEABLE, 4096);
    unsigned long size = 4096;
    unsigned char *bytes = block != 0 ? GlobalLock(block) : 0;
    int kept = bytes != 0;

    if (kept) {
        bytes[0] = 0x5A;
        (void) GlobalUnlock(block);
    }
    while (kept && size < GROWN_SIZE) {
        void *grown = GlobalReAlloc(block, size + 4096, GMEM_MOVEABLE);

        if (grown == 0) {
            kept = 0;
            break;
        }
        block = grown;
        size += 4096;
        bytes = GlobalLock(block);
        kept = bytes != 0 && bytes[0] == 0x5A;
        if (kept) {
            bytes[size - 1] = (unsigned char) (size >> 12);
            (void) GlobalUnlock(block);
        }
    }
    kept = kept && GlobalSize(block) == GROWN_SIZE;
    if (block != 0) {
        (void) GlobalFree(block);
    }

    return kept;
}

void mainCRTStartup(void)
{
    unsigned long compact;

    SetLastError(SENTINEL);

    if (check_fixed()) {
        checks |= APP_GLOBAL_FIXED;
    }
    if (check_moveable()) {
        checks |= APP_GLOBAL_MOVEABLE;
    }
    if (check_realloc()) {
        checks |= APP_GLOBAL_REALLOC;
    }
    if (check_discarded()) {
        checks |= APP_GLOBAL_DISCARDED;
    }
    if (check_refusals()) {
        checks |= APP_GLOBAL_REFUSALS;
    }
    if (check_local()) {
        checks |= APP_GLOBAL_LOCAL;
    }
    if (check_grown()) {
        checks |= APP_GLOBAL_GROWN;
    }
    CALL(compact = GlobalCompact(0));
    if (compact == 0 && GlobalCompact(0xFFFFFFFFUL) == 0) {
        checks |= APP_GLOBAL_COMPACT;
    }
    if (stack_balanced) {
        checks |= APP_GLOBAL_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
