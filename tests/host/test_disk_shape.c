/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * A volume's shape as 440Dh hands it out, against what Windows 95 answered of
 * the reference machine's C: (Q111VW32, a volume its own FORMAT made) and of
 * the two scratch disks (Q111VW2W, Q111VW16).
 */

#include "host_test.h"

#include <string.h>

#include "disk_shape.h"

static uint32_t u16_at(const uint8_t *at)
{
    return (uint32_t) at[0] | ((uint32_t) at[1] << 8);
}

static uint32_t u32_at(const uint8_t *at)
{
    return u16_at(at) | (u16_at(at + 2) << 16);
}

static void set_u16(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
}

static void set_u32(uint8_t *at, uint32_t value)
{
    set_u16(at, value);
    set_u16(at + 2, value >> 16);
}

/* A FAT32 boot sector with C:'s numbers, or Q111B's. */
static void fat32_sector(uint8_t *sector, uint8_t cluster, uint32_t heads, uint32_t hidden,
                         uint32_t total, uint32_t fat_sectors)
{
    memset(sector, 0, 512);
    set_u16(sector + 11, 512);
    sector[13] = cluster;
    set_u16(sector + 14, 32);
    sector[16] = 2;
    sector[21] = 0xF8;
    set_u16(sector + 24, 63);
    set_u16(sector + 26, heads);
    set_u32(sector + 28, hidden);
    set_u32(sector + 32, total);
    set_u32(sector + 36, fat_sectors);
    set_u32(sector + 44, 2);
    set_u16(sector + 48, 1);
    set_u16(sector + 50, 6);
    set_u32(sector + 67, 0x19950825U);
    memcpy(sector + 71, "Q111B      FAT32   ", 19);
    set_u16(sector + 510, 0xAA55);
}

static void check_fat32(void)
{
    uint8_t sector[512];
    uint8_t block[64];
    DiskShape shape;

    memset(&shape, 0, sizeof(shape));
    fat32_sector(sector, 8, 255, 63, 8385867, 8182);
    host_expect("C:'s boot sector is one", disk_shape_read(sector, &shape));

    memset(block, 0xEE, sizeof(block));
    block[0] = 1;
    disk_shape_parameters(&shape, false, block);
    host_expect_u32("the first byte is as asked", block[0], 1);
    host_expect_u32("a fixed disk", block[1], 5);
    host_expect_u32("not removable", u16_at(block + 2), 1);
    host_expect_u32("522 cylinders", u16_at(block + 4), 522);
    host_expect_u32("medium 0", block[6], 0);
    host_expect_u32("8 sectors a cluster", block[9], 8);
    host_expect_u32("DOS's form has a root", u16_at(block + 13), 512);
    host_expect_u32("and the FAT's size in 16 bits", u16_at(block + 18), 8182);
    host_expect_u32("63 sectors a track", u16_at(block + 20), 63);
    host_expect_u32("255 heads", u16_at(block + 22), 255);
    host_expect_u32("63 hidden", u32_at(block + 24), 63);
    host_expect_u32("the volume's sectors", u32_at(block + 28), 8385867);
    host_expect_u32("DOS's form ends there", block[DISK_SHAPE_PARAMETERS_SIZE], 0xEE);

    disk_shape_parameters(&shape, true, block);
    host_expect_u32("FAT32's form has no root", u16_at(block + 13), 0);
    host_expect_u32("nor a 16-bit FAT size", u16_at(block + 18), 0);
    host_expect_u32("the FAT's size in 32", u32_at(block + 32), 8182);
    host_expect_u32("the root's cluster", u32_at(block + 40), 2);
    host_expect_u32("the FSInfo sector", u16_at(block + 44), 1);
    host_expect_u32("the backup sector", u16_at(block + 46), 6);
    host_expect_u32("FAT32's form ends there", block[DISK_SHAPE_PARAMETERS32_SIZE], 0xEE);

    fat32_sector(sector, 1, 16, 2048, 127984, 985);
    host_expect("Q111B's boot sector is one", disk_shape_read(sector, &shape));
    disk_shape_parameters(&shape, false, block);
    host_expect_u32("a part of a cylinder is one more", u16_at(block + 4), 127);

    memset(block, 0xEE, sizeof(block));
    disk_shape_media_id(&shape, block);
    host_expect_u32("the media ID's level", u16_at(block), 0);
    host_expect_u32("its serial", u32_at(block + 2), 0x19950825U);
    host_expect("its label and system", memcmp(block + 6, "Q111B      FAT32   ", 19) == 0);
    host_expect_u32("the media ID ends there", block[DISK_SHAPE_MEDIA_ID_SIZE], 0xEE);
}

static void check_fat16(void)
{
    uint8_t sector[512];
    uint8_t block[64];
    DiskShape shape;

    /* Q111A's, its code where FAT32's fields would be. */
    memset(sector, 0x90, sizeof(sector));
    set_u16(sector + 11, 512);
    sector[13] = 2;
    set_u16(sector + 14, 1);
    sector[16] = 2;
    set_u16(sector + 17, 512);
    set_u16(sector + 19, 64449);
    sector[21] = 0xF8;
    set_u16(sector + 22, 126);
    set_u16(sector + 24, 63);
    set_u16(sector + 26, 16);
    set_u32(sector + 28, 63);
    set_u32(sector + 32, 0);
    memcpy(sector + 43, "Q111A      FAT16   ", 19);
    set_u16(sector + 510, 0xAA55);
    host_expect("Q111A's boot sector is one", disk_shape_read(sector, &shape) && !shape.fat32);

    memset(block, 0xEE, sizeof(block));
    disk_shape_parameters(&shape, true, block);
    host_expect_u32("64 cylinders", u16_at(block + 4), 64);
    host_expect_u32("its sectors in 16 bits", u16_at(block + 15), 64449);
    host_expect_u32("and none in 32", u32_at(block + 28), 0);
    host_expect_u32("its FAT's size", u16_at(block + 18), 126);
    host_expect_u32("no FAT32 FAT size", u32_at(block + 32), 0);
    host_expect_u32("no FAT32 root", u32_at(block + 40), 0);
    host_expect_u32("no FSInfo sector", u16_at(block + 44), 0xFFFF);
    host_expect_u32("no backup sector", u16_at(block + 46), 0xFFFF);

    disk_shape_media_id(&shape, block);
    host_expect("FAT16's label and system", memcmp(block + 6, "Q111A      FAT16   ", 19) == 0);
}

static void check_no_shape(void)
{
    uint8_t sector[512];
    DiskShape shape;

    memset(&shape, 0, sizeof(shape));
    fat32_sector(sector, 8, 255, 63, 8385867, 8182);
    sector[510] = 0;
    host_expect("no sign, no boot sector", !disk_shape_read(sector, &shape));
    fat32_sector(sector, 3, 255, 63, 8385867, 8182);
    host_expect("3 sectors are no cluster", !disk_shape_read(sector, &shape));
    fat32_sector(sector, 8, 255, 63, 0, 8182);
    host_expect("a volume has sectors", !disk_shape_read(sector, &shape));
    memset(sector, 0, sizeof(sector));
    host_expect("nor is a wiped one", !disk_shape_read(sector, &shape));
    host_expect("nothing was written", !shape.known);
}

/* What Windows 95's FORMAT made of C:, and both kinds at their tables' edges. */
static void check_default(void)
{
    uint8_t block[64];
    DiskShape shape;

    disk_shape_default(63, 8385867, 0x0C, 8388608, &shape);
    disk_shape_parameters(&shape, true, block);
    host_expect_u32("C:'s clusters", block[9], 8);
    host_expect_u32("C:'s FAT", u32_at(block + 32), 8182);
    host_expect_u32("C:'s heads", u16_at(block + 22), 255);
    host_expect_u32("C:'s cylinders", u16_at(block + 4), 522);
    host_expect_u32("C:'s hidden sectors", u32_at(block + 24), 63);
    host_expect_u32("C:'s root", u32_at(block + 40), 2);
    host_expect_u32("C:'s FSInfo", u16_at(block + 44), 1);
    host_expect_u32("C:'s backup", u16_at(block + 46), 6);

    disk_shape_default(63, 64449, 0x06, 65520, &shape);
    disk_shape_parameters(&shape, false, block);
    host_expect("a FAT16 partition gets FAT16", !shape.fat32);
    host_expect_u32("4 sectors a cluster at 32 MB", block[9], 4);
    host_expect_u32("its size in 16 bits", u16_at(block + 15), 64449);
    host_expect_u32("16 heads", u16_at(block + 22), 16);
    host_expect_u32("its FAT", u16_at(block + 18), 63);

    disk_shape_default(63, 65536, 0x06, 70560, &shape);
    disk_shape_parameters(&shape, false, block);
    host_expect_u32("one sector more takes the 32-bit field", u32_at(block + 28), 65536);
    host_expect_u32("and leaves the other", u16_at(block + 15), 0);

    disk_shape_default(2048, 532480, 0x0B, 1032192, &shape);
    disk_shape_parameters(&shape, true, block);
    host_expect_u32("512-byte clusters up to 260 MB", block[9], 1);
    host_expect_u32("16 heads up to 504 MB", u16_at(block + 22), 16);
    disk_shape_default(2048, 532481, 0x0B, 1032193, &shape);
    disk_shape_parameters(&shape, true, block);
    host_expect_u32("4 KiB ones past it", block[9], 8);
    host_expect_u32("32 heads past 504 MB", u16_at(block + 22), 32);
}

void test_disk_shape(void)
{
    check_fat32();
    check_fat16();
    check_no_shape();
    check_default();
}
