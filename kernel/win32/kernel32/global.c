/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 *
 * Global and Local memory, which Win32 made one allocator (ADR-100). Every
 * answer, including each refusal's last error, is the one Windows 95 gave
 * Q17HEAP and Q17BAD; the Local calls differ from the Global ones only where
 * it did.
 */

#include "kernel32.h"

#include "global_memory.h"
#include "process.h"
#include "thread.h"

/* What GlobalFlags answers for a handle it does not know. */
#define GMEM_INVALID_HANDLE 0x8000U

/* As the process heap: a walk that meets a block written over ends the process. */
#define GLOBAL_CORRUPT_EXIT_CODE 0xFFFFFFFFU

/* Success leaves the last error alone. */
static bool failed(global_error_t error)
{
    switch (error) {
    case GlobalOk:
        return false;
    case GlobalFreedHandle:
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return true;
    case GlobalNoMemory:
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return true;
    case GlobalNotInPlace:
        thread_set_last_error(ERROR_LOCKED);
        return true;
    case GlobalCorrupt:
        process_exit(GLOBAL_CORRUPT_EXIT_CODE);
        return true;
    case GlobalInvalidHandle:
    case GlobalBadFlags:
    default:
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return true;
    }
}

/* The allocator, made on first use; NULL only when there is no room for it. */
static GlobalMemory *memory(void)
{
    GlobalMemory *global = process_global_memory();

    if (global == NULL) {
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
    }

    return global;
}

DWORD WINAPI k32_GlobalAlloc(UINT uFlags, SIZE_T dwBytes)
{
    GlobalMemory *global = memory();
    uint32_t handle;

    if (global == NULL || failed(global_alloc(global, uFlags, dwBytes, &handle))) {
        return 0;
    }

    return handle;
}

void *WINAPI k32_GlobalLock(DWORD hMem)
{
    GlobalMemory *global = memory();
    uint32_t pointer;

    if (global == NULL || failed(global_lock(global, hMem, &pointer))) {
        return NULL;
    }

    return (void *) (uintptr_t) pointer;
}

/* TRUE while the block is still locked; a fixed block never is. */
BOOL WINAPI k32_GlobalUnlock(DWORD hMem)
{
    GlobalMemory *global = memory();
    bool locked;

    if (global == NULL || failed(global_unlock(global, hMem, &locked))) {
        return FALSE;
    }

    return locked ? TRUE : FALSE;
}

/* NULL once freed; the handle itself when it could not be. */
static DWORD free_handle(DWORD hMem)
{
    GlobalMemory *global = memory();

    if (global == NULL || failed(global_free(global, hMem))) {
        return hMem;
    }

    return 0;
}

DWORD WINAPI k32_GlobalFree(DWORD hMem)
{
    if (hMem == 0) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }

    return free_handle(hMem);
}

DWORD WINAPI k32_GlobalReAlloc(DWORD hMem, SIZE_T dwBytes, UINT uFlags)
{
    GlobalMemory *global = memory();
    uint32_t handle;

    if (global == NULL || failed(global_realloc(global, hMem, dwBytes, uFlags, &handle))) {
        return 0;
    }

    return handle;
}

SIZE_T WINAPI k32_GlobalSize(DWORD hMem)
{
    GlobalMemory *global = memory();
    uint32_t size;

    if (global == NULL || failed(global_size(global, hMem, &size))) {
        return 0;
    }

    return size;
}

/* Windows 95 answered 0 whatever it was asked for (Q17HEAP). */
SIZE_T WINAPI k32_GlobalCompact(DWORD dwMinFree)
{
    (void) dwMinFree;

    return 0;
}

UINT WINAPI k32_GlobalFlags(DWORD hMem)
{
    GlobalMemory *global = memory();
    uint32_t flags;

    if (global == NULL || failed(global_flags(global, hMem, &flags))) {
        return GMEM_INVALID_HANDLE;
    }

    return flags;
}

DWORD WINAPI k32_GlobalHandle(const void *pMem)
{
    GlobalMemory *global = memory();
    uint32_t handle;

    if (global == NULL || failed(global_handle(global, (uint32_t) (uintptr_t) pMem, &handle))) {
        return 0;
    }

    return handle;
}

DWORD WINAPI k32_LocalHandle(const void *pMem)
{
    return k32_GlobalHandle(pMem);
}

DWORD WINAPI k32_LocalAlloc(UINT uFlags, SIZE_T uBytes)
{
    return k32_GlobalAlloc(uFlags, uBytes);
}

/* Unlike GlobalFree, NULL is freed quietly: Windows 95 set no error for it. */
DWORD WINAPI k32_LocalFree(DWORD hMem)
{
    return hMem == 0 ? 0 : free_handle(hMem);
}

DWORD WINAPI k32_LocalReAlloc(DWORD hMem, SIZE_T uBytes, UINT uFlags)
{
    return k32_GlobalReAlloc(hMem, uBytes, uFlags);
}

void *WINAPI k32_LocalLock(DWORD hMem)
{
    return k32_GlobalLock(hMem);
}

BOOL WINAPI k32_LocalUnlock(DWORD hMem)
{
    return k32_GlobalUnlock(hMem);
}

SIZE_T WINAPI k32_LocalSize(DWORD hMem)
{
    return k32_GlobalSize(hMem);
}

UINT WINAPI k32_LocalFlags(DWORD hMem)
{
    return k32_GlobalFlags(hMem);
}
