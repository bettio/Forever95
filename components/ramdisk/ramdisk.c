/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The RAM disk (ADR-180): the disk the boot carries as an F95D image, served
 * through the block calls (forever95/block.h). The image is read where it
 * lies, through the kernel's module call, and never written. A page that is
 * written is first copied into the store, a region of the RAM disk's own,
 * and served from there after; with too little store left a write fails
 * whole, so the disk never holds half of one.
 */

#include <stddef.h>
#include <string.h>
#include <stdint.h>

#include "forever95/block.h"
#include "forever95/disk_image.h"
#include "forever95/module.h"
#include "microkit.h"

#define RAMDISK_MODULE "C.DSK"
/* The pages an image may keep: 64 MiB of them. */
#define RAMDISK_INDEX_MAX 16384U
/* A store of 16 MiB, a region's most. */
#define RAMDISK_SLOTS_MAX 4096U
#define RAMDISK_HASH_SIZE (2U * RAMDISK_SLOTS_MAX)
#define RAMDISK_FREE 0xFFFFFFFFU

/* Where the start list maps the window and the store, and their sizes. */
uintptr_t block_window;
uint64_t block_window_size;
uintptr_t store;
uint64_t store_size;

static DiskImage image;
static uint32_t kept[RAMDISK_INDEX_MAX];
static int have_disk;
static uint32_t slots;
static uint32_t slots_used;
/* The pages written, each with its slot in the store: open addressing, nothing ever removed. */
static uint32_t written_page[RAMDISK_HASH_SIZE];
static uint32_t written_slot[RAMDISK_HASH_SIZE];

static void say_number(const char *before, uint32_t value)
{
    char digits[10];
    uint32_t count = 0;

    microkit_dbg_puts(before);
    do {
        digits[count++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);
    while (count != 0) {
        microkit_dbg_putc(digits[--count]);
    }
}

/* Where page sits in the table, or the free place it would take. */
static uint32_t written_at(uint32_t page)
{
    uint32_t at = (page * 0x9E3779B1U) & (RAMDISK_HASH_SIZE - 1U);

    while (written_page[at] != RAMDISK_FREE && written_page[at] != page) {
        at = (at + 1U) & (RAMDISK_HASH_SIZE - 1U);
    }

    return at;
}

static uint8_t *slot_bytes(uint32_t slot)
{
    return (uint8_t *) store + (size_t) slot * DISK_IMAGE_PAGE_SIZE;
}

/* Part of a page as the disk holds it: written, kept in the image, or zeros. */
static void read_page(uint32_t page, uint32_t offset, uint8_t *to, uint32_t length)
{
    uint32_t at = written_at(page);

    if (written_page[at] == page) {
        memcpy(to, slot_bytes(written_slot[at]) + offset, length);
        return;
    }

    uint32_t where = disk_image_page_offset(&image, kept, page);

    if (where == 0) {
        memset(to, 0, length);
        return;
    }
    forever95_module_read(RAMDISK_MODULE, where + offset, to, length);
}

/* How many pages from first, count sectors long, have no slot yet. */
static uint32_t pages_unwritten(uint32_t first, uint32_t count)
{
    uint32_t last = (first + count - 1U) / DISK_IMAGE_PAGE_SECTORS;
    uint32_t missing = 0;

    for (uint32_t page = first / DISK_IMAGE_PAGE_SECTORS; page <= last; page++) {
        if (written_page[written_at(page)] != page) {
            missing++;
        }
    }

    return missing;
}

/* The page's slot, taken and filled with what the disk held there when it has none. */
static uint8_t *page_slot(uint32_t page)
{
    uint32_t at = written_at(page);

    if (written_page[at] != page) {
        read_page(page, 0, slot_bytes(slots_used), DISK_IMAGE_PAGE_SIZE);
        written_page[at] = page;
        written_slot[at] = slots_used++;
    }

    return slot_bytes(written_slot[at]);
}

static void transfer(uint32_t label, uint32_t first, uint32_t count)
{
    uint8_t *window = (uint8_t *) block_window;
    uint32_t sector = first;
    uint32_t done = 0;

    while (done < count * BLOCK_SECTOR_SIZE) {
        uint32_t page = sector / DISK_IMAGE_PAGE_SECTORS;
        uint32_t offset = (sector % DISK_IMAGE_PAGE_SECTORS) * BLOCK_SECTOR_SIZE;
        uint32_t length = DISK_IMAGE_PAGE_SIZE - offset;

        if (length > count * BLOCK_SECTOR_SIZE - done) {
            length = count * BLOCK_SECTOR_SIZE - done;
        }
        if (label == BLOCK_READ) {
            read_page(page, offset, window + done, length);
        } else {
            memcpy(page_slot(page) + offset, window + done, length);
        }
        done += length;
        sector += length / BLOCK_SECTOR_SIZE;
    }
}

void init(void)
{
    uint8_t header[DISK_IMAGE_HEADER_SIZE];
    uint32_t size = forever95_module_size(RAMDISK_MODULE);

    for (uint32_t i = 0; i < RAMDISK_HASH_SIZE; i++) {
        written_page[i] = RAMDISK_FREE;
    }
    slots = (uint32_t) (store_size / DISK_IMAGE_PAGE_SIZE);
    if (slots > RAMDISK_SLOTS_MAX) {
        slots = RAMDISK_SLOTS_MAX;
    }

    if (size == FOREVER95_NO_MODULE) {
        microkit_dbg_puts("no " RAMDISK_MODULE " in the boot\n");
        return;
    }
    if (forever95_module_read(RAMDISK_MODULE, 0, header, sizeof(header)) != sizeof(header) ||
        disk_image_read_header(header, size, &image) != DiskImageOk ||
        image.pages > RAMDISK_INDEX_MAX ||
        forever95_module_read(RAMDISK_MODULE, DISK_IMAGE_HEADER_SIZE, kept, 4U * image.pages) !=
            4U * image.pages ||
        disk_image_check_index(&image, kept) != DiskImageOk) {
        microkit_dbg_puts(RAMDISK_MODULE " is no disk image\n");
        return;
    }
    have_disk = 1;
    say_number(RAMDISK_MODULE ": ", image.sectors);
    say_number(" sectors, ", image.pages);
    say_number(" pages kept, ", slots);
    microkit_dbg_puts(" pages of store\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}

microkit_msginfo protected(microkit_channel ch, microkit_msginfo msginfo)
{
    uint32_t label = (uint32_t) microkit_msginfo_get_label(msginfo);

    (void) ch;
    if (label == BLOCK_INFO) {
        microkit_mr_set(0, have_disk ? image.sectors : 0);
        microkit_mr_set(1, BLOCK_SECTOR_SIZE);
        return microkit_msginfo_new(have_disk ? BLOCK_OK : BLOCK_ERROR_NO_DISK, 2);
    }
    /* What is written is in the store at once: nothing is left to put anywhere. */
    if (label == BLOCK_SYNC) {
        return microkit_msginfo_new(have_disk ? BLOCK_OK : BLOCK_ERROR_NO_DISK, 0);
    }
    if ((label != BLOCK_READ && label != BLOCK_WRITE) || microkit_msginfo_get_count(msginfo) != 2 ||
        block_window_size < BLOCK_WINDOW_SIZE) {
        return microkit_msginfo_new(BLOCK_ERROR_REQUEST, 0);
    }
    if (!have_disk) {
        return microkit_msginfo_new(BLOCK_ERROR_NO_DISK, 0);
    }

    uint32_t first = (uint32_t) microkit_mr_get(0);
    uint32_t count = (uint32_t) microkit_mr_get(1);

    if (count == 0 || count > BLOCK_WINDOW_SECTORS) {
        return microkit_msginfo_new(BLOCK_ERROR_REQUEST, 0);
    }
    if (first >= image.sectors || count > image.sectors - first) {
        return microkit_msginfo_new(BLOCK_ERROR_RANGE, 0);
    }
    if (label == BLOCK_WRITE && pages_unwritten(first, count) > slots - slots_used) {
        return microkit_msginfo_new(BLOCK_ERROR_FULL, 0);
    }
    transfer(label, first, count);

    return microkit_msginfo_new(BLOCK_OK, 0);
}
