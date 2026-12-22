/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * The FAT server's partition finder (ADR-601): the entry of a mounted volume,
 * the first FAT partition of a disk with none mounted, whatever its kind,
 * and every record it must find nothing in.
 */

#include "host_test.h"

#include <string.h>

#include "partition.h"

#define SECTOR 512U
#define DISK_SECTORS 131040U
#define TABLE_AT 446U

static void put_u32(uint8_t *at, uint32_t value)
{
    for (int i = 0; i < 4; i++) {
        at[i] = (uint8_t) (value >> (8 * i));
    }
}

static void put_entry(uint8_t *record, int index, uint8_t type, uint32_t first, uint32_t sectors)
{
    uint8_t *entry = record + TABLE_AT + index * 16;

    entry[4] = type;
    put_u32(entry + 8, first);
    put_u32(entry + 12, sectors);
}

/* A record with its sign and no partition in it. */
static void start(uint8_t record[SECTOR])
{
    memset(record, 0, SECTOR);
    record[510] = 0x55;
    record[511] = 0xAA;
}

static void check_fat_types(void)
{
    static const uint8_t fat_types[] = {0x01, 0x04, 0x06, 0x0B, 0x0C, 0x0E};
    /* Extended partitions, NTFS, Linux, GPT's protective one, and a hidden FAT32. */
    static const uint8_t other_types[] = {0x05, 0x0F, 0x07, 0x83, 0xEE, 0x1C};
    uint8_t record[SECTOR];
    FatPartition found;
    bool all = true;

    for (size_t i = 0; i < sizeof(fat_types); i++) {
        start(record);
        put_entry(record, 0, fat_types[i], 2048, 1000);
        all = all && partition_first_fat(record, DISK_SECTORS, &found) &&
              found.type == fat_types[i] && found.first == 2048 && found.sectors == 1000;
    }
    host_expect("every FAT type is found", all);

    all = true;
    for (size_t i = 0; i < sizeof(other_types); i++) {
        start(record);
        put_entry(record, 0, other_types[i], 2048, 1000);
        all = all && !partition_first_fat(record, DISK_SECTORS, &found);
    }
    host_expect("no other type is", all);
}

/* What lies outside every partition, FAT or not: the record, the gap after it, the disk's end. */
static void check_overlaps(void)
{
    uint8_t record[SECTOR];

    start(record);
    host_expect("no partition, nothing to keep", !partition_overlaps(record, 0, DISK_SECTORS));
    put_entry(record, 1, 0x83, 2048, 1000);
    host_expect("the record is free", !partition_overlaps(record, 0, 1));
    host_expect("so is the gap to the partition", !partition_overlaps(record, 0, 2048));
    host_expect("but not one sector more", partition_overlaps(record, 0, 2049));
    host_expect("nor its first", partition_overlaps(record, 2048, 1));
    host_expect("nor its last", partition_overlaps(record, 3047, 1));
    host_expect("nor all around it", partition_overlaps(record, 1, DISK_SECTORS - 1));
    host_expect("past it is free", !partition_overlaps(record, 3048, 1000));
    put_entry(record, 3, 0x07, 4000, 0xFFFFFFFFU);
    host_expect("one that runs past the disk keeps the rest",
                partition_overlaps(record, 4000, 1) && !partition_overlaps(record, 3999, 1));
    put_entry(record, 3, 0, 4000, 1000);
    host_expect("an entry of no type keeps nothing", !partition_overlaps(record, 4000, 1));
    record[511] = 0;
    host_expect("nor does a sector that is no record", !partition_overlaps(record, 2048, 1));
}

void test_fat_partition(void)
{
    uint8_t record[SECTOR];
    FatPartition found = {7, 7, 7};

    check_fat_types();
    check_overlaps();

    start(record);
    put_entry(record, 0, 0x07, 63, 1000);
    put_entry(record, 2, 0x0C, 2048, 127984);
    put_entry(record, 3, 0x06, 1100, 500);
    host_expect("the first FAT entry is taken past another's",
                partition_first_fat(record, DISK_SECTORS, &found));
    host_expect_u32("its first sector", found.first, 2048);
    host_expect_u32("its sectors", found.sectors, 127984);

    host_expect("a mounted volume's entry is the one it starts at",
                partition_at(record, 1100, DISK_SECTORS, &found));
    host_expect_u32("its sectors too", found.sectors, 500);
    host_expect_u32("and its type", found.type, 0x06);
    host_expect("no entry starts there", !partition_at(record, 1101, DISK_SECTORS, &found));

    host_expect("a volume at sector 0 is the whole disk",
                partition_at(record, 0, DISK_SECTORS, &found));
    host_expect_u32("from its first sector", found.first, 0);
    host_expect_u32("to its last", found.sectors, DISK_SECTORS);
    host_expect_u32("with no type", found.type, 0);

    /* One sector more than the disk has, then exactly to its end. */
    start(record);
    put_entry(record, 0, 0x0C, 2048, DISK_SECTORS - 2048 + 1);
    host_expect("a partition past the disk's end is none",
                !partition_first_fat(record, DISK_SECTORS, &found));
    put_entry(record, 0, 0x0C, 2048, DISK_SECTORS - 2048);
    host_expect("one that ends with it is one", partition_first_fat(record, DISK_SECTORS, &found));
    put_entry(record, 0, 0x0C, DISK_SECTORS, 1);
    host_expect("one that starts past it is none",
                !partition_first_fat(record, DISK_SECTORS, &found));
    put_entry(record, 0, 0x0C, 2048, 0);
    host_expect("one of no sectors is none", !partition_first_fat(record, DISK_SECTORS, &found));
    put_entry(record, 0, 0x0C, 0, 1000);
    host_expect("one over the record itself is none",
                !partition_first_fat(record, DISK_SECTORS, &found));

    start(record);
    host_expect("an empty record has none", !partition_first_fat(record, DISK_SECTORS, &found));
    put_entry(record, 0, 0x0C, 2048, 1000);
    record[510] = 0;
    host_expect("without its sign a sector is no record",
                !partition_first_fat(record, DISK_SECTORS, &found) &&
                    !partition_at(record, 2048, DISK_SECTORS, &found));
}
