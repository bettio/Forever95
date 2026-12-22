/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "mbr.h"

#define SIGNATURE_AT 440U
#define TABLE_AT 446U
#define ENTRY_SIZE 16U
#define ENTRIES 4U
#define BOOT_SIGN_AT 510U
#define ACTIVE 0x80U
/* A CHS field past cylinder 1023 says so, and the BIOS takes the LBA words. */
#define CYLINDERS_MOST 1024U

static uint32_t read_u32(const uint8_t *at)
{
    return (uint32_t) at[0] | ((uint32_t) at[1] << 8) | ((uint32_t) at[2] << 16) |
           ((uint32_t) at[3] << 24);
}

static void write_u32(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
    at[2] = (uint8_t) (value >> 16);
    at[3] = (uint8_t) (value >> 24);
}

static bool is_fat(uint8_t type)
{
    switch (type) {
    case 0x01U:
    case 0x04U:
    case 0x06U:
    case 0x0BU:
    case SETUP_MBR_FAT32_LBA:
    case SETUP_MBR_FAT16_LBA:
        return true;
    default:
        return false;
    }
}

setup_mbr_kind_t setup_mbr_read(const uint8_t *sector, SetupMbrPartition *partition)
{
    uint32_t used = 0;
    const uint8_t *fat = 0;

    /* With no boot sign, nothing on the disk is a partition table. */
    if (sector[BOOT_SIGN_AT] != 0x55U || sector[BOOT_SIGN_AT + 1] != 0xAAU) {
        return SetupMbrEmpty;
    }
    for (uint32_t i = 0; i < ENTRIES; i++) {
        const uint8_t *entry = sector + TABLE_AT + i * ENTRY_SIZE;

        if (entry[4] == 0) {
            continue;
        }
        used++;
        if (is_fat(entry[4])) {
            fat = entry;
        }
    }
    if (used == 0) {
        return SetupMbrEmpty;
    }
    if (used > 1 || fat == 0) {
        return SetupMbrOther;
    }
    partition->type = fat[4];
    partition->active = fat[0] == ACTIVE;
    partition->first = read_u32(fat + 8);
    partition->count = read_u32(fat + 12);

    return SetupMbrOneFat;
}

/* A sector's place as a partition entry gives it to a BIOS: head, sector, cylinder. */
static void write_chs(uint8_t *at, uint32_t sector, SetupMbrGeometry geometry)
{
    uint32_t track = sector / geometry.sectors;
    uint32_t cylinder = track / geometry.heads;
    uint32_t head = track % geometry.heads;
    uint32_t place = sector % geometry.sectors + 1;

    if (cylinder >= CYLINDERS_MOST) {
        cylinder = CYLINDERS_MOST - 1;
        head = geometry.heads - 1;
        place = geometry.sectors;
    }
    at[0] = (uint8_t) head;
    at[1] = (uint8_t) (place | ((cylinder >> 2) & 0xC0U));
    at[2] = (uint8_t) cylinder;
}

bool setup_mbr_make(uint8_t *sector, const uint8_t *code, uint32_t signature, uint32_t total,
                    uint8_t type, SetupMbrGeometry geometry)
{
    uint8_t *entry = sector + TABLE_AT;

    if (total <= SETUP_MBR_FIRST || geometry.heads == 0 || geometry.heads > 256 ||
        geometry.sectors == 0 || geometry.sectors > 63) {
        return false;
    }
    for (uint32_t i = 0; i < SETUP_MBR_SECTOR; i++) {
        sector[i] = i < SETUP_MBR_CODE && code != 0 ? code[i] : 0;
    }
    write_u32(sector + SIGNATURE_AT, signature);
    entry[0] = ACTIVE;
    write_chs(entry + 1, SETUP_MBR_FIRST, geometry);
    entry[4] = type;
    write_chs(entry + 5, total - 1, geometry);
    write_u32(entry + 8, SETUP_MBR_FIRST);
    write_u32(entry + 12, total - SETUP_MBR_FIRST);
    sector[BOOT_SIGN_AT] = 0x55U;
    sector[BOOT_SIGN_AT + 1] = 0xAAU;

    return true;
}

void setup_mbr_start(uint8_t *sector, const uint8_t *code)
{
    for (uint32_t i = 0; i < SETUP_MBR_CODE; i++) {
        sector[i] = code[i];
    }
    for (uint32_t entry = 0; entry < ENTRIES; entry++) {
        uint8_t *at = sector + TABLE_AT + entry * ENTRY_SIZE;

        at[0] = at[4] != 0 ? ACTIVE : 0;
    }
}
