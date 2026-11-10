/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Asks the RAM disk for blocks, all from init() (components/tests/
 * ramdisk.system, a store of four pages): the disk's size; the partition
 * table, the volume's boot sector and its FSInfo as the image keeps them,
 * and a page it leaves out; a sector written beside the FSInfo and read back
 * with it; two pages written whole; then a write needing two pages more
 * than the store has, refused whole, and a write into a page it holds,
 * which still goes; and the requests it refuses.
 */

#include <string.h>
#include <stdint.h>

#include "forever95/block.h"
#include "microkit.h"
#include "test_print.h"

#define RAMDISK 0
#define FAR_SECTOR 1000000U
#define WHOLE_SECTOR 2000000U
#define REFUSED_SECTOR 3000000U

/* Where the start list maps the window. */
uintptr_t block_window;

static uint8_t *window(void)
{
    return (uint8_t *) block_window;
}

static uint32_t call(uint32_t label, uint32_t first, uint32_t count)
{
    microkit_mr_set(0, first);
    microkit_mr_set(1, count);

    return (uint32_t) microkit_msginfo_get_label(
        microkit_ppcall(RAMDISK, microkit_msginfo_new(label, 2)));
}

static void say(const char *what, uint32_t value)
{
    microkit_dbg_puts(what);
    test_print_number(value);
    microkit_dbg_puts("\n");
}

static uint32_t all_zero(const uint8_t *bytes, uint32_t size)
{
    for (uint32_t i = 0; i < size; i++) {
        if (bytes[i] != 0) {
            return 0;
        }
    }

    return 1;
}

static void fill(uint32_t sectors, uint8_t seed)
{
    for (uint32_t i = 0; i < sectors * BLOCK_SECTOR_SIZE; i++) {
        window()[i] = (uint8_t) (seed + i / BLOCK_SECTOR_SIZE);
    }
}

static uint32_t filled(uint32_t sectors, uint8_t seed)
{
    for (uint32_t i = 0; i < sectors * BLOCK_SECTOR_SIZE; i++) {
        if (window()[i] != (uint8_t) (seed + i / BLOCK_SECTOR_SIZE)) {
            return 0;
        }
    }

    return 1;
}

void init(void)
{
    microkit_mr_set(0, 0);
    microkit_msginfo info = microkit_ppcall(RAMDISK, microkit_msginfo_new(BLOCK_INFO, 0));

    say("info ", (uint32_t) microkit_msginfo_get_label(info));
    say("sectors ", (uint32_t) microkit_mr_get(0));

    say("mbr ", call(BLOCK_READ, 0, 1));
    say("mbr_signature ", (uint32_t) (window()[510] == 0x55 && window()[511] == 0xAA));
    say("partition_type ", window()[450]);
    say("boot ", call(BLOCK_READ, 63, 2));
    say("fat32 ", (uint32_t) (memcmp(window() + 82, "FAT32   ", 8) == 0));
    say("fsinfo_lead ", (uint32_t) (window()[512] == 'R' && window()[513] == 'R' &&
                                    window()[514] == 'a' && window()[515] == 'A'));
    say("far ", call(BLOCK_READ, FAR_SECTOR, 8));
    say("far_zero ", all_zero(window(), 8U * BLOCK_SECTOR_SIZE));

    fill(1, 0x40);
    say("beside ", call(BLOCK_WRITE, 66, 1));
    say("beside_read ", call(BLOCK_READ, 64, 4));
    say("beside_fsinfo ", (uint32_t) (window()[0] == 'R' && window()[3] == 'A'));
    say("beside_kept ", (uint32_t) (window()[2U * BLOCK_SECTOR_SIZE] == 0x40 &&
                                    window()[3U * BLOCK_SECTOR_SIZE - 1U] == 0x40));

    fill(1, 0x50);
    say("far_write ", call(BLOCK_WRITE, FAR_SECTOR + 3U, 1));
    fill(16, 0x60);
    say("whole ", call(BLOCK_WRITE, WHOLE_SECTOR, 16));
    memset(window(), 0, 16U * BLOCK_SECTOR_SIZE);
    say("whole_read ", call(BLOCK_READ, WHOLE_SECTOR, 16));
    say("whole_kept ", filled(16, 0x60));

    fill(16, 0x70);
    say("refused ", call(BLOCK_WRITE, REFUSED_SECTOR, 16));
    say("refused_read ", call(BLOCK_READ, REFUSED_SECTOR, 16));
    say("refused_zero ", all_zero(window(), 16U * BLOCK_SECTOR_SIZE));
    fill(1, 0x7F);
    say("into_held ", call(BLOCK_WRITE, WHOLE_SECTOR + 5U, 1));
    say("far_read ", call(BLOCK_READ, FAR_SECTOR + 2U, 2));
    say("far_kept ",
        (uint32_t) (all_zero(window(), BLOCK_SECTOR_SIZE) && window()[BLOCK_SECTOR_SIZE] == 0x50));

    say("past_end ", call(BLOCK_READ, 8388607U, 2));
    say("none ", call(BLOCK_READ, 0, 0));
    say("too_many ", call(BLOCK_READ, 0, BLOCK_WINDOW_SECTORS + 1U));
    say("unknown ", call(9, 0, 1));
    microkit_dbg_puts("done\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
