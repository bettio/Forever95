/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "partition.h"

/* The partition table in a master boot record, and an entry's fields. */
#define TABLE_AT 446U
#define ENTRY_SIZE 16U
#define ENTRIES 4U
#define ENTRY_TYPE 4U
#define ENTRY_FIRST 8U
#define ENTRY_SECTORS 12U
#define SIGN_AT 510U

static uint32_t read_u32(const uint8_t *at)
{
    return (uint32_t) at[0] | ((uint32_t) at[1] << 8) | ((uint32_t) at[2] << 16) |
           ((uint32_t) at[3] << 24);
}

static bool has_record(const uint8_t *record)
{
    return record[SIGN_AT] == 0x55U && record[SIGN_AT + 1U] == 0xAAU;
}

/* FAT12, FAT16 and FAT32, by cylinders or by sector numbers (LBA). */
static bool is_fat(uint8_t type)
{
    switch (type) {
    case 0x01U:
    case 0x04U:
    case 0x06U:
    case 0x0BU:
    case 0x0CU:
    case 0x0EU:
        return true;
    default:
        return false;
    }
}

/* An entry's partition, false for one that is empty or not all on the disk. */
static bool take_entry(const uint8_t *entry, uint32_t disk_sectors, FatPartition *out)
{
    uint32_t first = read_u32(entry + ENTRY_FIRST);
    uint32_t sectors = read_u32(entry + ENTRY_SECTORS);

    if (first == 0 || sectors == 0 || first >= disk_sectors || sectors > disk_sectors - first) {
        return false;
    }
    out->first = first;
    out->sectors = sectors;
    out->type = entry[ENTRY_TYPE];

    return true;
}

bool partition_at(const uint8_t *record, uint32_t first, uint32_t disk_sectors, FatPartition *out)
{
    if (first == 0) {
        out->first = 0;
        out->sectors = disk_sectors;
        out->type = 0;
        return true;
    }
    if (!has_record(record)) {
        return false;
    }
    for (uint32_t i = 0; i < ENTRIES; i++) {
        const uint8_t *entry = record + TABLE_AT + i * ENTRY_SIZE;

        if (read_u32(entry + ENTRY_FIRST) == first) {
            return take_entry(entry, disk_sectors, out);
        }
    }

    return false;
}

/* An entry that runs past the disk's end still keeps what it covers. */
bool partition_overlaps(const uint8_t *record, uint32_t first, uint32_t count)
{
    if (!has_record(record)) {
        return false;
    }
    for (uint32_t i = 0; i < ENTRIES; i++) {
        const uint8_t *entry = record + TABLE_AT + i * ENTRY_SIZE;
        uint32_t start = read_u32(entry + ENTRY_FIRST);
        uint32_t sectors = read_u32(entry + ENTRY_SECTORS);

        if (entry[ENTRY_TYPE] == 0 || sectors == 0) {
            continue;
        }
        if (first >= start ? first - start < sectors : count > start - first) {
            return true;
        }
    }

    return false;
}

bool partition_first_fat(const uint8_t *record, uint32_t disk_sectors, FatPartition *out)
{
    if (!has_record(record)) {
        return false;
    }
    for (uint32_t i = 0; i < ENTRIES; i++) {
        const uint8_t *entry = record + TABLE_AT + i * ENTRY_SIZE;

        if (is_fat(entry[ENTRY_TYPE])) {
            return take_entry(entry, disk_sectors, out);
        }
    }

    return false;
}
