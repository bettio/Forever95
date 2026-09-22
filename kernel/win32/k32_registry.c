/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "k32_registry.h"

#include <stddef.h>

#include "libk.h"
#include "syscall_limits.h"

typedef struct
{
    const char *name;
    uint32_t arg_bytes;
} K32RegistryEntry;

#define K32_REGISTRY_ENTRY(name, arg_bytes) {#name, arg_bytes},

static const K32RegistryEntry entries[] = {KERNEL32_EXPORTS(K32_REGISTRY_ENTRY)};

#define ENTRIES_LEN (sizeof(entries) / sizeof(entries[0]))

/* Counted on its own list, so an extension can never make up for a lost name. */
#define K32_REGISTRY_COUNT_ENTRY(name, arg_bytes) +1

_Static_assert(0 KERNEL32_HISTORICAL(K32_REGISTRY_COUNT_ENTRY) == 17,
               "the historical import set is seventeen names");
_Static_assert(ENTRIES_LEN < K32_REGISTRY_ID_LIMIT, "KERNEL32 outgrew its syscall namespace");

#define K32_REGISTRY_CHECK_BYTES(name, arg_bytes)                                                  \
    _Static_assert((arg_bytes) % 4 == 0 && (arg_bytes) <= SYSCALL_MAX_ARG_BYTES,                   \
                   #name " removes a whole number of dwords, within the maximum");

KERNEL32_EXPORTS(K32_REGISTRY_CHECK_BYTES)

uint32_t k32_registry_count(void)
{
    return (uint32_t) ENTRIES_LEN;
}

bool k32_registry_find(const char *name, uint32_t *id_out)
{
    for (size_t i = 0; i < ENTRIES_LEN; i++) {
        if (strcmp(entries[i].name, name) == 0) {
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
