/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The ZIP archives FreeDOS's packages come in (ADR-603), read from memory:
 * the central directory's entries, each file stored or deflated, its bytes
 * checked against its CRC-32. Deflate goes through the inflater the
 * cabinet reader's MSZIP blocks use. No ZIP64 and no encryption: FreeDOS's
 * packages use neither. No Windows call, so the host tests hold it.
 */

#ifndef _ZIP_H_
#define _ZIP_H_

#include <stdbool.h>
#include <stdint.h>

#include "cab_inflate.h"

typedef struct SetupZip
{
    const uint8_t *data;
    uint32_t size;
    /* The central directory: where it starts and ends, and how many entries it holds. */
    uint32_t directory;
    uint32_t directory_end;
    uint32_t entries;
} SetupZip;

typedef struct SetupZipEntry
{
    /* Its name as the archive spells it, '/' between folders; not ended. */
    const char *name;
    uint32_t name_length;
    bool folder;
    /* When it was last written, as DOS keeps a file's time and date. */
    uint32_t dos_time;
    uint32_t dos_date;
    uint32_t method;
    uint32_t crc;
    uint32_t packed;
    uint32_t size;
    /* Where its bytes start in the archive. */
    uint32_t at;
    /* Where the directory's next entry starts. */
    uint32_t next;
} SetupZipEntry;

typedef enum
{
    SetupZipOk,
    SetupZipNotZip,
    SetupZipBadEntry,
    SetupZipMethod,
    SetupZipInflate,
    SetupZipCrc
} setup_zip_result_t;

/**
 * @brief An archive of @p size bytes at @p data, found by its end record
 */
setup_zip_result_t setup_zip_open(SetupZip *zip, const uint8_t *data, uint32_t size);

/**
 * @brief The directory's entry at @p at: zip->directory for the first, then
 *        each one's next
 */
setup_zip_result_t setup_zip_entry(const SetupZip *zip, uint32_t at, SetupZipEntry *entry);

/**
 * @brief An entry's entry->size bytes into @p out, checked by its CRC-32
 */
setup_zip_result_t setup_zip_extract(const SetupZip *zip, const SetupZipEntry *entry,
                                     CabInflate *inflate, uint8_t *out);

/**
 * @brief The CRC-32 ZIP keeps of a file's bytes
 */
uint32_t setup_zip_crc32(const uint8_t *data, uint32_t size);

#endif
