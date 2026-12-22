/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "disk_shape.h"

#include <stddef.h>

#include "libk.h"

#define SECTOR_SIZE 512U
#define SIGN_AT 510U
/* Where the BPB starts in a boot sector, and its fields from there. */
#define BPB_AT 11U
#define BPB_BYTES 0U
#define BPB_CLUSTER 2U
#define BPB_RESERVED 3U
#define BPB_FATS 5U
#define BPB_ROOT 6U
#define BPB_FEW 8U
#define BPB_MEDIA 10U
#define BPB_FAT_SECTORS 11U
#define BPB_TRACK 13U
#define BPB_HEADS 15U
#define BPB_HIDDEN 17U
#define BPB_TOTAL 21U
/* What DOS's block has of it; FAT32's fields follow. */
#define BPB_DOS_SIZE 25U
#define BPB_FAT32_SECTORS 25U
#define BPB_FAT32_ROOT 33U
#define BPB_FAT32_INFO 37U
#define BPB_FAT32_BACKUP 39U
/* The serial, the label and the system's name, after FAT12's and FAT16's BPB and after FAT32's. */
#define TAIL_AT 39U
#define TAIL_FAT32_AT 67U
#define TAIL_LABEL 4U
#define TAIL_SYSTEM 15U

/* 440Dh's 60h. */
#define BLOCK_TYPE 1U
#define BLOCK_ATTRIBUTES 2U
#define BLOCK_CYLINDERS 4U
#define BLOCK_MEDIUM 6U
#define BLOCK_BPB 7U
#define BLOCK_ROOT (BLOCK_BPB + BPB_ROOT)
#define BLOCK_FAT_SECTORS (BLOCK_BPB + BPB_FAT_SECTORS)
#define BLOCK_FAT32 (BLOCK_BPB + BPB_DOS_SIZE)
#define BLOCK_INFO (BLOCK_BPB + BPB_FAT32_INFO)
#define BLOCK_BACKUP (BLOCK_BPB + BPB_FAT32_BACKUP)
#define DEVICE_FIXED_DISK 5U
#define DEVICE_NOT_REMOVABLE 1U
#define NO_SECTOR 0xFFFFU

/* What every volume's BPB has. */
#define ROOT_ENTRIES 512U
#define ROOT_SECTORS 32U
#define FAT32_RESERVED 32U
#define FATS 2U
#define MEDIA_FIXED 0xF8U
#define TRACK_SECTORS 63U

/* A BIOS's fixed disk parameter table, from its cylinders on. */
#define TABLE_HEADS 2U
#define TABLE_SECTORS 14U
#define CYLINDERS_MOST 1024U
#define CYLINDERS_KEPT_BACK 3U

static uint16_t read_u16(const uint8_t *at)
{
    return (uint16_t) (at[0] | (uint16_t) (at[1] << 8));
}

static uint32_t read_u32(const uint8_t *at)
{
    return (uint32_t) read_u16(at) | ((uint32_t) read_u16(at + 2) << 16);
}

static void write_u16(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
}

static void write_u32(uint8_t *at, uint32_t value)
{
    write_u16(at, value);
    write_u16(at + 2, value >> 16);
}

static bool power_of_two(uint32_t value)
{
    return value != 0 && (value & (value - 1)) == 0;
}

bool disk_shape_read(const uint8_t *sector, DiskShape *out)
{
    const uint8_t *bpb = sector + BPB_AT;

    if (sector[SIGN_AT] != 0x55U || sector[SIGN_AT + 1] != 0xAAU ||
        read_u16(bpb + BPB_BYTES) != SECTOR_SIZE || !power_of_two(bpb[BPB_CLUSTER]) ||
        read_u16(bpb + BPB_RESERVED) == 0 || bpb[BPB_FATS] == 0 ||
        (read_u16(bpb + BPB_FEW) == 0 && read_u32(bpb + BPB_TOTAL) == 0)) {
        return false;
    }

    out->known = true;
    out->fat32 = read_u16(bpb + BPB_FAT_SECTORS) == 0;

    const uint8_t *tail = sector + (out->fat32 ? TAIL_FAT32_AT : TAIL_AT);

    memcpy(out->bpb, bpb, sizeof(out->bpb));
    if (!out->fat32) {
        /* A FAT12 or FAT16 volume's BPB ends here: what follows it is no field. */
        memset(out->bpb + BPB_DOS_SIZE, 0, sizeof(out->bpb) - BPB_DOS_SIZE);
    }
    out->serial = read_u32(tail);
    memcpy(out->label, tail + TAIL_LABEL, sizeof(out->label));
    memcpy(out->system, tail + TAIL_SYSTEM, sizeof(out->system));

    return true;
}

/* A size up to which a new volume has clusters of this many sectors. */
typedef struct
{
    uint32_t sectors;
    uint8_t cluster;
} ClusterSize;

static uint8_t cluster_for(const ClusterSize *sizes, uint32_t sizes_len, uint32_t sectors,
                           uint8_t beyond)
{
    for (uint32_t i = 0; i < sizes_len; i++) {
        if (sectors <= sizes[i].sectors) {
            return sizes[i].cluster;
        }
    }

    return beyond;
}

/*
 * The table's logical cylinders, heads and sectors, which stand at the same
 * places in a translated disk's (Phoenix's EDD). A BIOS stops at 1024
 * cylinders and may keep the last ones back; a table that fits the disk's
 * size no better is another disk's, or none.
 */
static bool table_geometry(const uint8_t *table, uint32_t disk_sectors, DiskGeometry *out)
{
    uint32_t cylinders = read_u16(table);
    uint32_t heads = table[TABLE_HEADS];
    uint32_t sectors = table[TABLE_SECTORS];

    if (cylinders == 0 || cylinders > CYLINDERS_MOST || heads == 0 || sectors == 0 ||
        sectors > TRACK_SECTORS) {
        return false;
    }

    uint32_t cylinder = heads * sectors;

    if (cylinders * cylinder > disk_sectors ||
        (cylinders + CYLINDERS_KEPT_BACK < CYLINDERS_MOST &&
         (cylinders + CYLINDERS_KEPT_BACK) * cylinder <= disk_sectors)) {
        return false;
    }
    out->heads = heads;
    out->sectors = sectors;

    return true;
}

DiskGeometry disk_shape_geometry(uint32_t disk_sectors, const uint8_t *table)
{
    DiskGeometry geometry = {16, TRACK_SECTORS};

    if (table != NULL && table_geometry(table, disk_sectors, &geometry)) {
        return geometry;
    }
    /* A BIOS doubles the heads until 1024 cylinders reach the disk's end (PROVISIONAL). */
    while (geometry.heads < 128U &&
           disk_sectors > CYLINDERS_MOST * geometry.heads * TRACK_SECTORS) {
        geometry.heads *= 2;
    }
    if (disk_sectors > CYLINDERS_MOST * geometry.heads * TRACK_SECTORS) {
        geometry.heads = 255;
    }

    return geometry;
}

static bool is_fat32_type(uint8_t type)
{
    return type == 0x0BU || type == 0x0CU;
}

void disk_shape_default(uint32_t first, uint32_t sectors, uint8_t type, DiskGeometry geometry,
                        DiskShape *out)
{
    static const ClusterSize fat32_sizes[] = {
        {532480U, 1}, {16777216U, 8}, {33554432U, 16}, {67108864U, 32}};
    static const ClusterSize fat16_sizes[] = {
        {32680U, 2}, {262144U, 4}, {524288U, 8}, {1048576U, 16}, {2097152U, 32}};
    bool fat32 = is_fat32_type(type);
    uint8_t cluster =
        fat32 ? cluster_for(fat32_sizes, sizeof(fat32_sizes) / sizeof(fat32_sizes[0]), sectors, 64)
              : cluster_for(fat16_sizes, sizeof(fat16_sizes) / sizeof(fat16_sizes[0]), sectors, 64);
    uint32_t reserved = fat32 ? FAT32_RESERVED : 1U + ROOT_SECTORS;
    uint32_t divisor = 256U * cluster + FATS;
    uint8_t *bpb = out->bpb;

    if (fat32) {
        divisor /= 2;
    }

    uint32_t fat_sectors = sectors > reserved ? (sectors - reserved + divisor - 1) / divisor : 0;

    memset(out, 0, sizeof(*out));
    out->known = true;
    out->fat32 = fat32;
    write_u16(bpb + BPB_BYTES, SECTOR_SIZE);
    bpb[BPB_CLUSTER] = cluster;
    write_u16(bpb + BPB_RESERVED, fat32 ? FAT32_RESERVED : 1U);
    bpb[BPB_FATS] = FATS;
    bpb[BPB_MEDIA] = MEDIA_FIXED;
    write_u16(bpb + BPB_TRACK, geometry.sectors);
    write_u16(bpb + BPB_HEADS, geometry.heads);
    write_u32(bpb + BPB_HIDDEN, first);
    if (fat32) {
        write_u32(bpb + BPB_TOTAL, sectors);
        write_u32(bpb + BPB_FAT32_SECTORS, fat_sectors);
        write_u32(bpb + BPB_FAT32_ROOT, 2);
        write_u16(bpb + BPB_FAT32_INFO, 1);
        write_u16(bpb + BPB_FAT32_BACKUP, 6);
        return;
    }
    write_u16(bpb + BPB_ROOT, ROOT_ENTRIES);
    write_u16(bpb + BPB_FAT_SECTORS, fat_sectors);
    if (sectors <= 0xFFFFU) {
        write_u16(bpb + BPB_FEW, sectors);
    } else {
        write_u32(bpb + BPB_TOTAL, sectors);
    }
}

/*
 * Q111VW32, Q111VW2W and Q111VW16 params08 and params48: the cylinders are the
 * volume's sectors over a cylinder's, rounded up. A FAT32 volume asked for in
 * DOS's form has a root of 512 entries and its FAT's size in the 16-bit field,
 * which its boot sector says nothing of; a FAT16 one in FAT32's form has no
 * FAT32 fields, and no FSInfo or backup sector, which is FFFFh.
 */
void disk_shape_parameters(const DiskShape *shape, bool fat32_form, uint8_t *block)
{
    const uint8_t *bpb = shape->bpb;
    uint32_t total = read_u16(bpb + BPB_FEW);
    uint32_t cylinder = (uint32_t) read_u16(bpb + BPB_TRACK) * read_u16(bpb + BPB_HEADS);

    if (total == 0) {
        total = read_u32(bpb + BPB_TOTAL);
    }

    uint32_t cylinders = cylinder != 0 ? total / cylinder + (total % cylinder != 0 ? 1U : 0U) : 0;

    block[BLOCK_TYPE] = DEVICE_FIXED_DISK;
    write_u16(block + BLOCK_ATTRIBUTES, DEVICE_NOT_REMOVABLE);
    write_u16(block + BLOCK_CYLINDERS, cylinders);
    block[BLOCK_MEDIUM] = 0;
    memcpy(block + BLOCK_BPB, bpb, BPB_DOS_SIZE);
    if (!fat32_form) {
        if (shape->fat32) {
            write_u16(block + BLOCK_ROOT, ROOT_ENTRIES);
            write_u16(block + BLOCK_FAT_SECTORS, read_u32(bpb + BPB_FAT32_SECTORS));
        }
        return;
    }
    memcpy(block + BLOCK_FAT32, bpb + BPB_DOS_SIZE, DISK_SHAPE_BPB_SIZE - BPB_DOS_SIZE);
    if (!shape->fat32) {
        write_u16(block + BLOCK_INFO, NO_SECTOR);
        write_u16(block + BLOCK_BACKUP, NO_SECTOR);
    }
}

void disk_shape_media_id(const DiskShape *shape, uint8_t *block)
{
    write_u16(block, 0);
    write_u32(block + 2, shape->serial);
    memcpy(block + 6, shape->label, sizeof(shape->label));
    memcpy(block + 17, shape->system, sizeof(shape->system));
}
