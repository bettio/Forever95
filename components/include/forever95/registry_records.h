/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FOREVER95_REGISTRY_RECORDS_H_
#define _FOREVER95_REGISTRY_RECORDS_H_

/*
 * The registry as INIT.EXE takes it from the kernel to keep it on C:
 * (private call 0xF016, ADR-192): records one after another, each at a
 * 4-byte boundary. A key's record holds its path under its root, its names
 * joined by '\', empty for the root itself; its values' records follow it,
 * each holding its name, then its data. Keys come parents first, siblings in
 * the order they were made, as do values; HKEY_LOCAL_MACHINE's tree comes
 * first, then HKEY_USERS', and HKEY_DYN_DATA is never kept.
 */

#include <stdint.h>

#define REGISTRY_RECORD_KEY 1U
#define REGISTRY_RECORD_VALUE 2U

#define REGISTRY_RECORD_ROOT_MACHINE 0U
#define REGISTRY_RECORD_ROOT_USERS 1U

/* The longest path a key's record holds: a key deeper is left out, and its subkeys. */
#define REGISTRY_RECORD_PATH_MAX 1023U

typedef struct
{
    uint16_t kind;
    uint16_t root;
    /* A key's path's length, or a value's name's; neither has a NUL. */
    uint32_t name_length;
    uint32_t type;
    uint32_t data_length;
} RegistryRecord;

/* A record's bytes: itself, its name or path, its data, up to the next 4-byte boundary. */
#define REGISTRY_RECORD_BYTES(name_length, data_length)                                            \
    ((uint32_t) ((sizeof(RegistryRecord) + (name_length) + (data_length) + 3U) & ~3U))

#endif /* _FOREVER95_REGISTRY_RECORDS_H_ */
