/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "mbr.h"

/* QEMU's BIOS gives a disk of this size 16 heads and 63 sectors a track. */
static const SetupMbrGeometry geometry = {16, 63};

static void check_make(void)
{
    uint8_t sector[SETUP_MBR_SECTOR];
    uint8_t code[SETUP_MBR_CODE];
    SetupMbrPartition partition;

    memset(code, 0xC3, sizeof(code));
    /* 64 MiB: 131072 sectors. */
    host_expect("mbr.make",
                setup_mbr_make(sector, code, 0x12345678U, 131072, SETUP_MBR_FAT16_LBA, geometry));
    host_expect("mbr.code", sector[0] == 0xC3 && sector[SETUP_MBR_CODE - 1] == 0xC3);
    host_expect_u32("mbr.signature", sector[440] | (uint32_t) sector[443] << 24, 0x12000078U);
    host_expect_u32("mbr.active", sector[446], 0x80);
    /* Sector 2048: cylinder 2, head 0, sector 33. */
    host_expect_u32("mbr.chs_first_head", sector[447], 0);
    host_expect_u32("mbr.chs_first_sector", sector[448], 33);
    host_expect_u32("mbr.chs_first_cylinder", sector[449], 2);
    host_expect_u32("mbr.type", sector[450], SETUP_MBR_FAT16_LBA);
    /* Sector 131071: cylinder 130, head 0, sector 32. */
    host_expect_u32("mbr.chs_last_head", sector[451], 0);
    host_expect_u32("mbr.chs_last_sector", sector[452], 32);
    host_expect_u32("mbr.chs_last_cylinder", sector[453], 130);
    host_expect_u32("mbr.first", sector[454] | (uint32_t) sector[455] << 8, 2048);
    host_expect_u32("mbr.count",
                    sector[458] | (uint32_t) sector[459] << 8 | (uint32_t) sector[460] << 16,
                    129024);
    host_expect("mbr.others_empty",
                sector[462 + 4] == 0 && sector[478 + 4] == 0 && sector[494 + 4] == 0);
    host_expect("mbr.boot_sign", sector[510] == 0x55 && sector[511] == 0xAA);
    /* Read back: Setup's own kind. */
    host_expect_u32("mbr.read_own", setup_mbr_read(sector, &partition), SetupMbrOneFat);
    host_expect("mbr.read_fields", partition.active && partition.first == 2048 &&
                                       partition.count == 129024 &&
                                       partition.type == SETUP_MBR_FAT16_LBA);

    /* Past cylinder 1023 (8 GiB at this geometry), the end says so. */
    host_expect("mbr.big",
                setup_mbr_make(sector, NULL, 0, 16777216, SETUP_MBR_FAT32_LBA, geometry));
    host_expect("mbr.no_code", sector[0] == 0 && sector[SETUP_MBR_CODE - 1] == 0);
    host_expect_u32("mbr.big_head", sector[451], 15);
    host_expect_u32("mbr.big_sector", sector[452], 63 | 0xC0);
    host_expect_u32("mbr.big_cylinder", sector[453], 0xFF);

    host_expect("mbr.too_small",
                !setup_mbr_make(sector, NULL, 0, 2048, SETUP_MBR_FAT32_LBA, geometry));
    host_expect("mbr.no_geometry", !setup_mbr_make(sector, NULL, 0, 131072, SETUP_MBR_FAT32_LBA,
                                                   (SetupMbrGeometry) {16, 0}));
}

static void check_read(void)
{
    uint8_t sector[SETUP_MBR_SECTOR];
    SetupMbrPartition partition;

    memset(sector, 0, sizeof(sector));
    host_expect_u32("mbr.blank", setup_mbr_read(sector, &partition), SetupMbrEmpty);
    sector[510] = 0x55;
    sector[511] = 0xAA;
    host_expect_u32("mbr.no_entries", setup_mbr_read(sector, &partition), SetupMbrEmpty);
    /* An NTFS partition: left alone. */
    sector[446 + 4] = 0x07;
    host_expect_u32("mbr.ntfs", setup_mbr_read(sector, &partition), SetupMbrOther);
    /* A FAT32 partition beside it: still more than Setup assumes. */
    sector[462 + 4] = SETUP_MBR_FAT32_LBA;
    host_expect_u32("mbr.two", setup_mbr_read(sector, &partition), SetupMbrOther);
    /* A FAT32 partition alone, in the second entry, not active. */
    sector[446 + 4] = 0;
    sector[462 + 8] = 63;
    host_expect_u32("mbr.fat_alone", setup_mbr_read(sector, &partition), SetupMbrOneFat);
    host_expect("mbr.fat_alone_fields", !partition.active && partition.first == 63);
    /* An extended partition: not a FAT one. */
    sector[462 + 4] = 0x05;
    host_expect_u32("mbr.extended", setup_mbr_read(sector, &partition), SetupMbrOther);
}

/* A disk partitioned already: its table and signature stay, its partition starts it. */
static void check_start(void)
{
    uint8_t before[SETUP_MBR_SECTOR];
    uint8_t sector[SETUP_MBR_SECTOR];
    uint8_t code[SETUP_MBR_CODE];

    memset(code, 0xC3, sizeof(code));
    host_expect("mbr.start_made",
                setup_mbr_make(before, NULL, 0x12345678U, 131072, SETUP_MBR_FAT16_LBA, geometry));
    memmove(before + 478, before + 446, 16);
    memset(before + 446, 0, 16);
    before[478] = 0;
    before[494] = 0x80;
    memcpy(sector, before, sizeof(sector));
    setup_mbr_start(sector, code);
    host_expect("mbr.start_code", sector[0] == 0xC3 && sector[SETUP_MBR_CODE - 1] == 0xC3);
    host_expect_u32("mbr.start_active", sector[478], 0x80);
    host_expect("mbr.start_others", sector[446] == 0 && sector[462] == 0 && sector[494] == 0);
    host_expect("mbr.start_table", memcmp(sector + 440, before + 440, 38) == 0 &&
                                       memcmp(sector + 479, before + 479, 15) == 0 &&
                                       sector[510] == 0x55 && sector[511] == 0xAA);
}

void test_setup_mbr(void)
{
    check_make();
    check_read();
    check_start();
}
