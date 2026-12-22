/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A hard disk's master boot record as Setup reads and writes it on a disk
 * it installs FreeDOS on (ADR-603). Setup assumes one FAT partition a disk,
 * as the FAT server does; several partitions wait for a later design. So a
 * disk is either empty (no partition), Setup's kind (one FAT partition, the
 * other entries empty), or something Setup leaves alone. On an empty disk
 * it makes one partition over the whole disk from 1 MiB, active, its CHS
 * fields as a BIOS of the disk's geometry reads them. No Windows call, so
 * the host tests hold it.
 */

#ifndef _MBR_H_
#define _MBR_H_

#include <stdbool.h>
#include <stdint.h>

#define SETUP_MBR_SECTOR 512U
/* The boot code's room, before the disk's signature and the partition table. */
#define SETUP_MBR_CODE 440U
/* The partition's first sector: 1 MiB in, where disks have put it since. */
#define SETUP_MBR_FIRST 2048U
/* FAT32 and FAT16 over LBA, as Windows 95 OSR2 marks them. */
#define SETUP_MBR_FAT32_LBA 0x0CU
#define SETUP_MBR_FAT16_LBA 0x0EU

typedef enum
{
    SetupMbrEmpty,
    SetupMbrOneFat,
    SetupMbrOther
} setup_mbr_kind_t;

/* A BIOS's view of the disk: what a cylinder holds. */
typedef struct SetupMbrGeometry
{
    uint32_t heads;
    uint32_t sectors;
} SetupMbrGeometry;

typedef struct SetupMbrPartition
{
    uint8_t type;
    bool active;
    uint32_t first;
    uint32_t count;
} SetupMbrPartition;

/**
 * @brief What a disk's first sector says of it; its one FAT partition into
 *        @p partition when it has one
 */
setup_mbr_kind_t setup_mbr_read(const uint8_t *sector, SetupMbrPartition *partition);

/**
 * @brief A record for a disk of @p total sectors into @p sector: @p code's
 *        boot code (zeros for NULL), @p signature, one active partition of
 *        @p type over the whole disk from SETUP_MBR_FIRST, the boot sign;
 *        false when the disk is too small for it
 */
bool setup_mbr_make(uint8_t *sector, const uint8_t *code, uint32_t signature, uint32_t total,
                    uint8_t type, SetupMbrGeometry geometry);

/**
 * @brief The record of a disk with one FAT partition made to start it:
 *        @p code's boot code over @p sector's, its partition active; its
 *        table and its signature stay
 */
void setup_mbr_start(uint8_t *sector, const uint8_t *code);

#endif
