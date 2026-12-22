/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DISK_SHAPE_H_
#define _DISK_SHAPE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * A FAT volume's shape: what its boot sector says of it, and how INT 21h's
 * 440Dh hands that to a program (Q111VW32, Q111VW2W and Q111VW16; ADR-601).
 * Pure, so that the host tests hold it to what Windows 95 answered.
 */

/* The boot sector's bytes 11 to 63: the BPB, then FAT32's own fields. */
#define DISK_SHAPE_BPB_SIZE 53U
/* 440Dh's 60h: DOS's block, and the one the FAT32 category asks for. */
#define DISK_SHAPE_PARAMETERS_SIZE 32U
#define DISK_SHAPE_PARAMETERS32_SIZE 60U
/* 440Dh's 66h. */
#define DISK_SHAPE_MEDIA_ID_SIZE 25U

typedef struct
{
    /* Whether there is one: a drive whose boot sector was never seen has none. */
    bool known;
    bool fat32;
    uint8_t bpb[DISK_SHAPE_BPB_SIZE];
    uint32_t serial;
    char label[11];
    char system[8];
} DiskShape;

/* A disk as its BIOS cuts it into tracks. */
typedef struct
{
    uint32_t heads;
    uint32_t sectors;
} DiskGeometry;

/**
 * @brief The heads and sectors a disk's BIOS gives it
 *
 * By the BIOS's own table when that can be this disk's; else by what a PC's
 * BIOS gives a disk of its size when it reaches it by sector number.
 *
 * @param table The BIOS's fixed disk parameter table, 16 bytes, or NULL for none
 */
DiskGeometry disk_shape_geometry(uint32_t disk_sectors, const uint8_t *table);

/**
 * @brief The shape a boot sector gives
 *
 * @param sector The volume's first sector, 512 bytes
 * @return false, with nothing written, for a sector that is no FAT boot sector
 */
bool disk_shape_read(const uint8_t *sector, DiskShape *out);

/**
 * @brief The shape DOS would give a new volume, for a partition not formatted yet
 *
 * The clusters by Microsoft's tables and the FAT's size by its formula, which
 * gave the reference machine's C: the size it has.
 *
 * @param first The partition's first sector
 * @param sectors Its size
 * @param type Its record's type byte
 */
void disk_shape_default(uint32_t first, uint32_t sectors, uint8_t type, DiskGeometry geometry,
                        DiskShape *out);

/**
 * @brief 440Dh's 60h: the device parameters, but for their first byte, which stays as asked
 *
 * @param fat32_form Whether the FAT32 category (48h) asks, with room for FAT32's fields
 * @param[in,out] block DISK_SHAPE_PARAMETERS_SIZE bytes, or DISK_SHAPE_PARAMETERS32_SIZE
 */
void disk_shape_parameters(const DiskShape *shape, bool fat32_form, uint8_t *block);

/**
 * @brief 440Dh's 66h: the media ID, its level 0
 *
 * @param[out] block DISK_SHAPE_MEDIA_ID_SIZE bytes
 */
void disk_shape_media_id(const DiskShape *shape, uint8_t *block);

#ifdef __cplusplus
}
#endif

#endif /* _DISK_SHAPE_H_ */
