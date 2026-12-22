/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "disk_shape.h"
#include "fat_volume.h"
#include "mbr.h"

#define MIB 2048U

static uint32_t u16_at(const uint8_t *at)
{
    return (uint32_t) at[0] | (uint32_t) at[1] << 8;
}

static uint32_t u32_at(const uint8_t *at)
{
    return u16_at(at) | u16_at(at + 2) << 16;
}

/* What 440Dh's 60h answers of a partition over a whole disk of @p megabytes, not formatted. */
static void parameters_of(uint32_t megabytes, uint8_t type, uint8_t *parameters)
{
    DiskShape shape;

    memset(parameters, 0, SETUP_VOLUME_PARAMETERS);
    disk_shape_default(SETUP_MBR_FIRST, megabytes * MIB - SETUP_MBR_FIRST, type,
                       disk_shape_geometry(megabytes * MIB, NULL), &shape);
    disk_shape_parameters(&shape, true, parameters);
}

/* The disks FreeDOS is to start from: every volume whole, each FAT with room for its clusters. */
static void check_sizes(void)
{
    static const struct
    {
        uint32_t megabytes;
        uint8_t type;
    } disks[] = {{64, SETUP_MBR_FAT16_LBA},   {511, SETUP_MBR_FAT16_LBA},
                 {512, SETUP_MBR_FAT16_LBA},  {513, SETUP_MBR_FAT32_LBA},
                 {2048, SETUP_MBR_FAT32_LBA}, {9216, SETUP_MBR_FAT32_LBA},
                 {40960, SETUP_MBR_FAT32_LBA}};
    uint8_t parameters[SETUP_VOLUME_PARAMETERS];
    SetupVolume volume;

    for (uint32_t i = 0; i < sizeof(disks) / sizeof(disks[0]); i++) {
        bool fat32 = disks[i].type == SETUP_MBR_FAT32_LBA;

        parameters_of(disks[i].megabytes, disks[i].type, parameters);
        host_expect("volume.readable", setup_volume_read(parameters, &volume));
        host_expect("volume.kind", volume.fat32 == fat32);
        host_expect_u32("volume.sectors", volume.sectors, (disks[i].megabytes - 1) * MIB);
        host_expect("volume.fat_holds_clusters",
                    volume.fat_sectors * (fat32 ? 128U : 256U) >= volume.clusters + 2);
        host_expect_u32("volume.cleared", volume.cleared,
                        volume.reserved + 2 * volume.fat_sectors +
                            (fat32 ? volume.cluster_sectors : 32));
        host_expect("volume.clusters_on_it", volume.cleared - (fat32 ? volume.cluster_sectors : 0) +
                                                     volume.clusters * volume.cluster_sectors <=
                                                 volume.sectors);
    }
}

static void check_refused(void)
{
    uint8_t parameters[SETUP_VOLUME_PARAMETERS];
    uint8_t changed[SETUP_VOLUME_PARAMETERS];
    SetupVolume volume;

    parameters_of(64, SETUP_MBR_FAT16_LBA, parameters);
    memcpy(changed, parameters, sizeof(changed));
    changed[7 + 5] = 1;
    host_expect("volume.one_fat", !setup_volume_read(changed, &volume));
    memcpy(changed, parameters, sizeof(changed));
    changed[7 + 1] = 4;
    host_expect("volume.big_sectors", !setup_volume_read(changed, &volume));
    memcpy(changed, parameters, sizeof(changed));
    changed[7 + 2] = 0;
    host_expect("volume.no_clusters", !setup_volume_read(changed, &volume));
    memcpy(changed, parameters, sizeof(changed));
    changed[7 + 3] = 0;
    host_expect("volume.no_reserved", !setup_volume_read(changed, &volume));
    /* 64 MiB in clusters of 128 sectors is a FAT12's. */
    memcpy(changed, parameters, sizeof(changed));
    changed[7 + 2] = 128;
    host_expect("volume.fat12", !setup_volume_read(changed, &volume));
    /* A volume that ends inside its own FATs. */
    memcpy(changed, parameters, sizeof(changed));
    changed[7 + 8] = 60;
    changed[7 + 9] = 0;
    host_expect("volume.no_room", !setup_volume_read(changed, &volume));
    /* FAT32 on 64 MiB in clusters of 4 KiB has too few. */
    parameters_of(64, SETUP_MBR_FAT32_LBA, parameters);
    host_expect("volume.small_fat32", setup_volume_read(parameters, &volume));
    parameters[7 + 2] = 8;
    host_expect("volume.few_clusters", !setup_volume_read(parameters, &volume));
    /* FAT32 with no sector kept for the copy of its second one, and with just that one. */
    parameters_of(2048, SETUP_MBR_FAT32_LBA, parameters);
    parameters[7 + 3] = 7;
    host_expect("volume.no_room_for_copy", !setup_volume_read(parameters, &volume));
    parameters[7 + 3] = 8;
    host_expect("volume.room_for_copy", setup_volume_read(parameters, &volume));
}

static bool holds(const uint8_t *sector, uint32_t from, uint32_t to, const uint8_t *code)
{
    return memcmp(sector + from, code + from, to - from) == 0;
}

/* The code keeps every byte that is not the volume's. */
static void check_boot(uint32_t megabytes, uint8_t type)
{
    bool fat32 = type == SETUP_MBR_FAT32_LBA;
    uint32_t tail = fat32 ? 64 : 36;
    uint8_t parameters[SETUP_VOLUME_PARAMETERS];
    uint8_t code[SETUP_VOLUME_SECTOR];
    uint8_t sector[SETUP_VOLUME_SECTOR];
    uint8_t over[SETUP_VOLUME_SECTOR];

    parameters_of(megabytes, type, parameters);
    for (uint32_t i = 0; i < sizeof(code); i++) {
        code[i] = (uint8_t) (i * 7 + 1);
    }
    code[510] = 0x55;
    code[511] = 0xAA;
    memset(sector, 0xCC, sizeof(sector));
    setup_volume_boot(parameters, code, 0x19970824U, sector);
    host_expect("volume.jump", holds(sector, 0, 3, code));
    host_expect("volume.maker", memcmp(sector + 3, "FRDOS5.1", 8) == 0);
    host_expect("volume.parameters", memcmp(sector + 11, parameters + 7, tail - 11) == 0);
    host_expect_u32("volume.hidden", u32_at(sector + 28), SETUP_MBR_FIRST);
    host_expect("volume.drive", sector[tail] == 0x80 && sector[tail + 1] == 0);
    host_expect("volume.serial",
                sector[tail + 2] == 0x29 && u32_at(sector + tail + 3) == 0x19970824U);
    host_expect("volume.label", memcmp(sector + tail + 7, "NO NAME    ", 11) == 0);
    host_expect("volume.code", holds(sector, tail + 18, 512, code));

    /* Over a volume with files: its own fields stay, but the maker and the drive. */
    memcpy(over, sector, sizeof(over));
    memcpy(over + 3, "MSWIN4.1", 8);
    memcpy(over + tail + 7, "MY FILES   ", 11);
    memcpy(over + tail + 18, "FATxx   ", 8);
    over[tail] = 0x81;
    over[tail + 1] = 0x01;
    memset(over + tail + 26, 0x90, 510 - tail - 26);
    host_expect("volume.over", setup_volume_boot_over(over, code, fat32, sector));
    host_expect("volume.over_maker", memcmp(sector + 3, "FRDOS5.1", 8) == 0);
    host_expect("volume.over_parameters", memcmp(sector + 11, over + 11, tail - 11) == 0);
    host_expect("volume.over_drive", sector[tail] == 0x80);
    host_expect("volume.over_fields", memcmp(sector + tail + 1, over + tail + 1, 25) == 0);
    host_expect("volume.over_code",
                holds(sector, 0, 3, code) && holds(sector, tail + 26, 512, code));
    host_expect("volume.over_other_fat", !setup_volume_boot_over(over, code, !fat32, sector));
    over[510] = 0;
    host_expect("volume.over_nothing", !setup_volume_boot_over(over, code, fat32, sector));
    over[510] = 0x55;
    over[12] = 8;
    host_expect("volume.over_big_sectors", !setup_volume_boot_over(over, code, fat32, sector));
}

static void check_tables(void)
{
    uint8_t sector[SETUP_VOLUME_SECTOR];
    uint8_t parameters[SETUP_VOLUME_PARAMETERS];
    SetupVolume volume;

    parameters_of(64, SETUP_MBR_FAT16_LBA, parameters);
    host_expect("volume.fat16", setup_volume_read(parameters, &volume));
    memset(sector, 0xCC, sizeof(sector));
    setup_volume_fat(&volume, sector);
    host_expect("volume.fat16_first", u32_at(sector) == 0xFFFFFFF8U && u32_at(sector + 4) == 0 &&
                                          u32_at(sector + 508) == 0);
    parameters_of(2048, SETUP_MBR_FAT32_LBA, parameters);
    host_expect("volume.fat32", setup_volume_read(parameters, &volume));
    memset(sector, 0xCC, sizeof(sector));
    setup_volume_fat(&volume, sector);
    host_expect("volume.fat32_first",
                u32_at(sector) == 0x0FFFFFF8U && u32_at(sector + 4) == 0x0FFFFFFFU &&
                    u32_at(sector + 8) == 0x0FFFFFFFU && u32_at(sector + 12) == 0);
    memset(sector, 0xCC, sizeof(sector));
    setup_volume_info(&volume, sector);
    host_expect("volume.info_marks", memcmp(sector, "RRaA", 4) == 0 &&
                                         memcmp(sector + 484, "rrAa", 4) == 0 &&
                                         u32_at(sector + 508) == 0xAA550000U);
    host_expect_u32("volume.info_free", u32_at(sector + 488), volume.clusters - 1);
    host_expect_u32("volume.info_last", u32_at(sector + 492), 2);
    host_expect("volume.info_empty", u32_at(sector + 4) == 0 && u32_at(sector + 496) == 0);
}

void test_setup_volume(void)
{
    check_sizes();
    check_refused();
    check_boot(64, SETUP_MBR_FAT16_LBA);
    check_boot(2048, SETUP_MBR_FAT32_LBA);
    check_tables();
}
