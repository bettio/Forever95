/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "k32_registry.h"

#include <stddef.h>

#include "libk.h"
#include "syscall_limits.h"
#include "sysdll_image.h"
#include "user_startup.h"

typedef struct
{
    const char *name;
    uint32_t arg_bytes;
    /* Windows 95's ordinal, with K32_ORDINAL_NO_NAME for a function it does not name. */
    uint32_t ordinal;
} K32RegistryEntry;

#define K32_REGISTRY_ENTRY(name, arg_bytes, ordinal) {#name, arg_bytes, ordinal},

static const K32RegistryEntry entries[] = {KERNEL32_EXPORTS(K32_REGISTRY_ENTRY)};

#define ENTRIES_LEN (sizeof(entries) / sizeof(entries[0]))

/* Counted on its own list, so an extension can never make up for a lost name. */
#define K32_REGISTRY_COUNT_ENTRY(name, arg_bytes, ordinal) +1

_Static_assert(0 KERNEL32_HISTORICAL(K32_REGISTRY_COUNT_ENTRY) == 17,
               "the historical import set is seventeen names");
_Static_assert(ENTRIES_LEN < K32_REGISTRY_ID_LIMIT, "KERNEL32 outgrew its syscall namespace");

#define K32_ORDINAL_NUMBER(ordinal) ((ordinal) & ~K32_ORDINAL_NO_NAME)

#define K32_REGISTRY_CHECK_BYTES(name, arg_bytes, ordinal)                                         \
    _Static_assert((arg_bytes) % 4 == 0 && (arg_bytes) <= SYSCALL_MAX_ARG_BYTES,                   \
                   #name " removes a whole number of dwords, within the maximum");                 \
    _Static_assert(K32_ORDINAL_NUMBER(ordinal) >= 1 &&                                             \
                       K32_ORDINAL_NUMBER(ordinal) <= K32_REGISTRY_ORDINALS,                       \
                   #name " has one of Windows 95's ordinals");

KERNEL32_EXPORTS(K32_REGISTRY_CHECK_BYTES)

uint32_t k32_registry_count(void)
{
    return (uint32_t) ENTRIES_LEN;
}

bool k32_registry_find(const char *name, uint32_t *id_out)
{
    for (size_t i = 0; i < ENTRIES_LEN; i++) {
        if ((entries[i].ordinal & K32_ORDINAL_NO_NAME) == 0 && strcmp(entries[i].name, name) == 0) {
            *id_out = (uint32_t) i;
            return true;
        }
    }

    return false;
}

const char *k32_registry_name(uint32_t id)
{
    if (id >= ENTRIES_LEN) {
        return NULL;
    }

    return entries[id].name;
}

uint32_t k32_registry_arg_bytes(uint32_t id)
{
    if (id >= ENTRIES_LEN) {
        return 0;
    }

    return entries[id].arg_bytes;
}

bool k32_registry_find_ordinal(uint32_t ordinal, uint32_t *id_out)
{
    for (size_t i = 0; i < ENTRIES_LEN; i++) {
        if (K32_ORDINAL_NUMBER(entries[i].ordinal) == ordinal) {
            *id_out = (uint32_t) i;
            return true;
        }
    }

    return false;
}

uint32_t k32_registry_ordinal(uint32_t id)
{
    if (id >= ENTRIES_LEN) {
        return 0;
    }

    return K32_ORDINAL_NUMBER(entries[id].ordinal);
}

bool k32_registry_named(uint32_t id)
{
    return id < ENTRIES_LEN && (entries[id].ordinal & K32_ORDINAL_NO_NAME) == 0;
}

/* UnhandledExceptionFilter's code enters its body by number, so the number has to be its index. */
_Static_assert(USER_STARTUP_SYSCALL_UNHANDLED_FILTER == K32IndexUnhandledExceptionFilter,
               "UnhandledExceptionFilter's code names its own syscall");
_Static_assert(USER_STARTUP_SYSCALL_ENTER_SECTION == K32IndexEnterCriticalSection &&
                   USER_STARTUP_SYSCALL_LEAVE_SECTION == K32IndexLeaveCriticalSection,
               "EnterCriticalSection's and LeaveCriticalSection's code name their own syscalls");

uint32_t k32_registry_user_entry(uint32_t id)
{
    switch (id) {
    case K32IndexSMapLS:
        return USER_STARTUP_SMAPLS;
    case K32IndexSMapLS_IP_EBP_12:
        return USER_STARTUP_SMAPLS_IP_EBP_12;
    case K32IndexSUnMapLS:
        return USER_STARTUP_SUNMAPLS;
    case K32IndexSUnMapLS_IP_EBP_12:
        return USER_STARTUP_SUNMAPLS_IP_EBP_12;
    case K32IndexUnMapSLFixArray:
        return USER_STARTUP_UNMAPSLFIXARRAY;
    case K32IndexRaiseException:
        return USER_STARTUP_RAISE_EXCEPTION;
    case K32IndexRtlUnwind:
        return USER_STARTUP_RTL_UNWIND;
    case K32IndexIsBadStringPtrW:
        return USER_STARTUP_IS_BAD_STRING_PTR_W;
    case K32IndexUnhandledExceptionFilter:
        return USER_STARTUP_UNHANDLED_FILTER;
    case K32IndexDebugBreak:
        return USER_STARTUP_DEBUG_BREAK;
    case K32IndexEnterCriticalSection:
        return USER_STARTUP_ENTER_SECTION;
    case K32IndexLeaveCriticalSection:
        return USER_STARTUP_LEAVE_SECTION;
    case K32IndexGetLastError:
        return USER_STARTUP_GET_LAST_ERROR;
    case K32IndexSetLastError:
        return USER_STARTUP_SET_LAST_ERROR;
    case K32IndexGetCurrentThreadId:
        return USER_STARTUP_GET_THREAD_ID;
    case K32IndexTlsGetValue:
        return USER_STARTUP_TLS_GET_VALUE;
    case K32IndexTlsSetValue:
        return USER_STARTUP_TLS_SET_VALUE;
    case K32IndexInterlockedIncrement:
        return USER_STARTUP_INTERLOCKED_INCREMENT;
    case K32IndexInterlockedDecrement:
        return USER_STARTUP_INTERLOCKED_DECREMENT;
    case K32IndexInterlockedExchange:
        return USER_STARTUP_INTERLOCKED_EXCHANGE;
    case K32IndexK32Thk1632Prolog:
    case K32IndexK32Thk1632Epilog:
        return USER_STARTUP_THK1632;
    default:
        return SYSDLL_IMAGE_THUNKED;
    }
}
