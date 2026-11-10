/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FOREVER95_DISK_IMAGE_H_
#define _FOREVER95_DISK_IMAGE_H_

/*
 * A disk as a boot carries it (ADR-180): only the pages that hold anything.
 * tools/disk_image.py writes it, the RAM disk serves it, and both build from
 * the description here. Every word is little-endian:
 *
 *   header, 32 bytes: "F95D", the version, the sector size, the page size,
 *       the disk's sectors, the number of pages kept, two words of zeros;
 *   the kept pages' numbers, ascending, a word each;
 *   the kept pages, a page size each, in the same order.
 *
 * A page the image leaves out holds zeros.
 */

#include <stdint.h>

#define DISK_IMAGE_MAGIC 0x44353946U
#define DISK_IMAGE_VERSION 1U
#define DISK_IMAGE_HEADER_SIZE 32U
#define DISK_IMAGE_SECTOR_SIZE 512U
#define DISK_IMAGE_PAGE_SIZE 4096U
#define DISK_IMAGE_PAGE_SECTORS (DISK_IMAGE_PAGE_SIZE / DISK_IMAGE_SECTOR_SIZE)

typedef enum
{
    DiskImageOk,
    DiskImageBadMagic,
    DiskImageBadVersion,
    DiskImageBadGeometry,
    DiskImageBadSize,
    DiskImageBadIndex
} disk_image_error_t;

typedef struct
{
    /* The disk's, whole. */
    uint32_t sectors;
    /* How many pages the image keeps. */
    uint32_t pages;
} DiskImage;

/**
 * @brief Read an image's header, held to the module's whole size
 *
 * @param header The image's first DISK_IMAGE_HEADER_SIZE bytes
 * @param module_size The size of the module holding the image
 * @param[out] image Receives the disk's size and the pages kept
 */
disk_image_error_t disk_image_read_header(const uint8_t *header, uint32_t module_size,
                                          DiskImage *image);

/**
 * @brief Whether the kept pages' numbers ascend and lie on the disk
 */
disk_image_error_t disk_image_check_index(const DiskImage *image, const uint32_t *index);

/**
 * @brief Where a page of the disk lies in the image, or 0 when the image leaves it out
 *
 * @param index The kept pages' numbers, checked by disk_image_check_index
 */
uint32_t disk_image_page_offset(const DiskImage *image, const uint32_t *index, uint32_t page);

#endif /* _FOREVER95_DISK_IMAGE_H_ */
