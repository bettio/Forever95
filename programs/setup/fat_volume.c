/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#include "fat_volume.h"

/* The parameters' BPB, and its fields from there: a boot sector has it at byte 11. */
#define PARAMETERS_BPB 7U
#define BOOT_BPB 11U
#define BPB_SIZE 25U
#define BPB_FAT32_SIZE 53U
#define BPB_BYTES 0U
#define BPB_CLUSTER 2U
#define BPB_RESERVED 3U
#define BPB_FATS 5U
#define BPB_ROOT 6U
#define BPB_FEW 8U
#define BPB_FAT_SECTORS 11U
#define BPB_TOTAL 21U
#define BPB_FAT32_SECTORS 25U

/* After the BPB: the drive, the mark of the fields that follow, the serial, the label, the FAT. */
#define TAIL_DRIVE 0U
#define TAIL_MARK 2U
#define TAIL_SERIAL 3U
#define TAIL_LABEL 7U
#define TAIL_SIZE 26U
#define MARK 0x29U
#define FIRST_HARD_DISK 0x80U

#define MAKER 3U
#define BOOT_SIGN 510U
#define ROOT_ENTRY 32U
#define FAT16_CLUSTERS_LEAST 4085U
#define FAT32_CLUSTERS_LEAST 65525U
#define FAT32_CLUSTERS_MOST 0x0FFFFFF5U
/* The entries of clusters 0 and 1, and of FAT32's root folder, one cluster long. */
#define FAT32_END 0x0FFFFFFFU
#define FAT16_END 0xFFFFU
#define ROOT_CLUSTER 2U

static uint32_t read_u16(const uint8_t *at)
{
    return (uint32_t) at[0] | (uint32_t) at[1] << 8;
}

static uint32_t read_u32(const uint8_t *at)
{
    return read_u16(at) | read_u16(at + 2) << 16;
}

static void write_u32(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
    at[2] = (uint8_t) (value >> 16);
    at[3] = (uint8_t) (value >> 24);
}

static void copy(uint8_t *to, const uint8_t *from, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        to[i] = from[i];
    }
}

static void clear(uint8_t *sector)
{
    for (uint32_t i = 0; i < SETUP_VOLUME_SECTOR; i++) {
        sector[i] = 0;
    }
}

bool setup_volume_read(const uint8_t *parameters, SetupVolume *volume)
{
    const uint8_t *bpb = parameters + PARAMETERS_BPB;
    uint32_t root_sectors;
    uint32_t before_clusters;

    volume->fat32 = read_u16(bpb + BPB_FAT_SECTORS) == 0;
    volume->sectors =
        read_u16(bpb + BPB_FEW) != 0 ? read_u16(bpb + BPB_FEW) : read_u32(bpb + BPB_TOTAL);
    volume->cluster_sectors = bpb[BPB_CLUSTER];
    volume->reserved = read_u16(bpb + BPB_RESERVED);
    volume->fat_sectors =
        volume->fat32 ? read_u32(bpb + BPB_FAT32_SECTORS) : read_u16(bpb + BPB_FAT_SECTORS);
    if (read_u16(bpb + BPB_BYTES) != SETUP_VOLUME_SECTOR || bpb[BPB_FATS] != 2 ||
        volume->cluster_sectors == 0 || volume->reserved == 0 ||
        (volume->fat32 && volume->reserved <= SETUP_VOLUME_BACKUP + SETUP_VOLUME_INFO) ||
        volume->fat_sectors == 0 || volume->fat_sectors > volume->sectors / 2) {
        return false;
    }
    root_sectors =
        (read_u16(bpb + BPB_ROOT) * ROOT_ENTRY + SETUP_VOLUME_SECTOR - 1) / SETUP_VOLUME_SECTOR;
    before_clusters = volume->reserved + 2 * volume->fat_sectors + root_sectors;
    if (volume->sectors <= before_clusters) {
        return false;
    }
    volume->clusters = (volume->sectors - before_clusters) / volume->cluster_sectors;
    /* FAT32's root folder is the first cluster. */
    volume->cleared = before_clusters + (volume->fat32 ? volume->cluster_sectors : 0);

    return volume->fat32
               ? volume->clusters >= FAT32_CLUSTERS_LEAST && volume->clusters < FAT32_CLUSTERS_MOST
               : volume->clusters >= FAT16_CLUSTERS_LEAST &&
                     volume->clusters < FAT32_CLUSTERS_LEAST;
}

/* FreeDOS's code with the volume's parameters over it, as its SYS leaves a boot sector. */
static uint8_t *fill_in(const uint8_t *code, const uint8_t *bpb, bool fat32, uint8_t *sector)
{
    static const uint8_t maker[8] = {'F', 'R', 'D', 'O', 'S', '5', '.', '1'};
    uint32_t size = fat32 ? BPB_FAT32_SIZE : BPB_SIZE;
    uint8_t *tail = sector + BOOT_BPB + size;

    copy(sector, code, SETUP_VOLUME_SECTOR);
    copy(sector + MAKER, maker, sizeof(maker));
    copy(sector + BOOT_BPB, bpb, size);

    return tail;
}

void setup_volume_boot(const uint8_t *parameters, const uint8_t *code, uint32_t serial,
                       uint8_t *sector)
{
    static const uint8_t no_label[11] = {'N', 'O', ' ', 'N', 'A', 'M', 'E', ' ', ' ', ' ', ' '};
    const uint8_t *bpb = parameters + PARAMETERS_BPB;
    bool fat32 = read_u16(bpb + BPB_FAT_SECTORS) == 0;
    uint8_t *tail = fill_in(code, bpb, fat32, sector);

    tail[TAIL_DRIVE] = FIRST_HARD_DISK;
    tail[TAIL_DRIVE + 1] = 0;
    tail[TAIL_MARK] = MARK;
    write_u32(tail + TAIL_SERIAL, serial);
    /* The name of the FAT after it is the code's own. */
    copy(tail + TAIL_LABEL, no_label, sizeof(no_label));
}

bool setup_volume_boot_over(const uint8_t *old, const uint8_t *code, bool fat32, uint8_t *sector)
{
    const uint8_t *bpb = old + BOOT_BPB;
    const uint8_t *old_tail = bpb + (fat32 ? BPB_FAT32_SIZE : BPB_SIZE);
    uint8_t *tail;

    if (old[BOOT_SIGN] != 0x55U || old[BOOT_SIGN + 1] != 0xAAU ||
        read_u16(bpb + BPB_BYTES) != SETUP_VOLUME_SECTOR ||
        (read_u16(bpb + BPB_FAT_SECTORS) == 0) != fat32) {
        return false;
    }
    tail = fill_in(code, bpb, fat32, sector);
    /* The volume keeps its serial, its label and the name of its FAT. */
    copy(tail, old_tail, TAIL_SIZE);
    tail[TAIL_DRIVE] = FIRST_HARD_DISK;

    return true;
}

void setup_volume_fat(const SetupVolume *volume, uint8_t *sector)
{
    clear(sector);
    if (volume->fat32) {
        write_u32(sector, FAT32_END & 0xFFFFFFF8U);
        write_u32(sector + 4, FAT32_END);
        write_u32(sector + 4 * ROOT_CLUSTER, FAT32_END);
    } else {
        write_u32(sector, FAT16_END << 16 | (FAT16_END & 0xFFF8U));
    }
}

void setup_volume_info(const SetupVolume *volume, uint8_t *sector)
{
    clear(sector);
    write_u32(sector, 0x41615252U);
    write_u32(sector + 484, 0x61417272U);
    /* All but the root folder's, and the last one taken. */
    write_u32(sector + 488, volume->clusters - 1);
    write_u32(sector + 492, ROOT_CLUSTER);
    write_u32(sector + 508, 0xAA550000U);
}
