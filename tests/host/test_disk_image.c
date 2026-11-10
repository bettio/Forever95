/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The F95D decoder (ADR-180) on images of my own: one that holds, its pages
 * found where the image keeps them and nowhere else, and each way of
 * breaking an image refused for its own reason.
 */

#include "host_test.h"

#include <string.h>

#include "forever95/disk_image.h"

/* A disk of 64 pages, keeping pages 0, 7 and 63. */
#define DISK_SECTORS (64U * DISK_IMAGE_PAGE_SECTORS)
#define KEPT 3U
#define MODULE_SIZE (DISK_IMAGE_HEADER_SIZE + KEPT * (4U + DISK_IMAGE_PAGE_SIZE))

static uint8_t disk_image_header[DISK_IMAGE_HEADER_SIZE];

static void disk_image_put(uint32_t offset, uint32_t value)
{
    disk_image_header[offset] = (uint8_t) value;
    disk_image_header[offset + 1] = (uint8_t) (value >> 8);
    disk_image_header[offset + 2] = (uint8_t) (value >> 16);
    disk_image_header[offset + 3] = (uint8_t) (value >> 24);
}

static void disk_image_reset(void)
{
    memset(disk_image_header, 0, sizeof(disk_image_header));
    memcpy(disk_image_header, "F95D", 4);
    disk_image_put(4, DISK_IMAGE_VERSION);
    disk_image_put(8, DISK_IMAGE_SECTOR_SIZE);
    disk_image_put(12, DISK_IMAGE_PAGE_SIZE);
    disk_image_put(16, DISK_SECTORS);
    disk_image_put(20, KEPT);
}

static disk_image_error_t disk_image_refusal(uint32_t offset, uint32_t value, uint32_t size)
{
    DiskImage image;

    disk_image_reset();
    disk_image_put(offset, value);

    return disk_image_read_header(disk_image_header, size, &image);
}

void test_disk_image(void)
{
    DiskImage image = {0, 0};

    disk_image_reset();
    host_expect_u32("an image that holds",
                    disk_image_read_header(disk_image_header, MODULE_SIZE, &image), DiskImageOk);
    host_expect_u32("its disk's sectors", image.sectors, DISK_SECTORS);
    host_expect_u32("its pages kept", image.pages, KEPT);

    const uint32_t index[KEPT] = {0, 7, 63};
    const uint32_t kept_at = DISK_IMAGE_HEADER_SIZE + 4U * KEPT;

    host_expect_u32("its index ascends", disk_image_check_index(&image, index), DiskImageOk);
    host_expect_u32("the first page kept", disk_image_page_offset(&image, index, 0), kept_at);
    host_expect_u32("the second", disk_image_page_offset(&image, index, 7),
                    kept_at + DISK_IMAGE_PAGE_SIZE);
    host_expect_u32("the last page of the disk", disk_image_page_offset(&image, index, 63),
                    kept_at + 2U * DISK_IMAGE_PAGE_SIZE);
    host_expect_u32("a page between, left out", disk_image_page_offset(&image, index, 6), 0);
    host_expect_u32("a page after one kept", disk_image_page_offset(&image, index, 8), 0);
    host_expect_u32("a page past the disk", disk_image_page_offset(&image, index, 64), 0);

    DiskImage empty = {DISK_SECTORS, 0};

    host_expect_u32("an image that keeps nothing", disk_image_page_offset(&empty, index, 0), 0);

    const uint32_t backwards[KEPT] = {0, 63, 7};
    const uint32_t twice[KEPT] = {0, 7, 7};
    const uint32_t outside[KEPT] = {0, 7, 64};

    host_expect_u32("an index out of order", disk_image_check_index(&image, backwards),
                    DiskImageBadIndex);
    host_expect_u32("a page kept twice", disk_image_check_index(&image, twice), DiskImageBadIndex);
    host_expect_u32("a page past the disk kept", disk_image_check_index(&image, outside),
                    DiskImageBadIndex);

    host_expect_u32("another magic", disk_image_refusal(0, 0x44353947U, MODULE_SIZE),
                    DiskImageBadMagic);
    host_expect_u32("a module shorter than a header",
                    disk_image_refusal(4, DISK_IMAGE_VERSION, DISK_IMAGE_HEADER_SIZE - 1U),
                    DiskImageBadMagic);
    host_expect_u32("another version", disk_image_refusal(4, 2, MODULE_SIZE), DiskImageBadVersion);
    host_expect_u32("another sector size", disk_image_refusal(8, 1024, MODULE_SIZE),
                    DiskImageBadGeometry);
    host_expect_u32("another page size", disk_image_refusal(12, 8192, MODULE_SIZE),
                    DiskImageBadGeometry);
    host_expect_u32("no sectors", disk_image_refusal(16, 0, MODULE_SIZE), DiskImageBadGeometry);
    host_expect_u32("a disk ending inside a page",
                    disk_image_refusal(16, DISK_SECTORS - 1U, MODULE_SIZE), DiskImageBadGeometry);
    host_expect_u32("more pages kept than the disk has", disk_image_refusal(20, 65, MODULE_SIZE),
                    DiskImageBadGeometry);
    host_expect_u32("a reserved word set", disk_image_refusal(28, 1, MODULE_SIZE),
                    DiskImageBadGeometry);
    host_expect_u32("a module a byte short", disk_image_refusal(20, KEPT, MODULE_SIZE - 1U),
                    DiskImageBadSize);
    host_expect_u32("a module a byte long", disk_image_refusal(20, KEPT, MODULE_SIZE + 1U),
                    DiskImageBadSize);

    /* 1047553 pages of 4100 bytes wrap a 32-bit size round to 4. */
    disk_image_reset();
    disk_image_put(16, 1047553U * DISK_IMAGE_PAGE_SECTORS);
    disk_image_put(20, 1047553U);
    host_expect_u32("a count whose bytes wrap the size",
                    disk_image_read_header(disk_image_header, DISK_IMAGE_HEADER_SIZE + 4U, &image),
                    DiskImageBadSize);
}
