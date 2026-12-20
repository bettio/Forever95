/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client of the ATA component's block calls (ADR-194): the disk's size, its
 * first sector (the MBR's signature and its partition's type), a run of
 * sectors written and read back, longer than two of the blocks a drive in
 * multiple mode moves at a time and ending in part of one, a sync, and the
 * requests refused: none, too
 * many, past the end, and an unknown label. With no disk, each says so. The
 * bytes written depend on the disk's size, so two clients of one component,
 * each on a drive of its own (ADR-195), write differently.
 */

#include <stdint.h>

#include "forever95/block.h"
#include "microkit.h"
#include "test_print.h"

#define ATA 0
#define WRITTEN_SECTOR 1000U
#define WRITTEN_SECTORS 37U
/* The first partition entry's type, in the MBR. */
#define PARTITION_TYPE 450U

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
        microkit_ppcall(ATA, microkit_msginfo_new(label, 2)));
}

static void say(const char *what, uint32_t value)
{
    microkit_dbg_puts(what);
    test_print_number(value);
    microkit_dbg_puts("\n");
}

void init(void)
{
    uint32_t sectors;
    uint32_t same = 1;

    say("info ", call(BLOCK_INFO, 0, 0));
    sectors = (uint32_t) microkit_mr_get(0);
    say("sectors ", sectors);
    if (sectors == 0) {
        say("read with no disk ", call(BLOCK_READ, 0, 1));
        say("sync with no disk ", call(BLOCK_SYNC, 0, 0));
        return;
    }
    say("read sector 0 ", call(BLOCK_READ, 0, 1));
    say("signature ", (uint32_t) window()[510] | ((uint32_t) window()[511] << 8));
    say("type ", window()[PARTITION_TYPE]);
    for (uint32_t i = 0; i < WRITTEN_SECTORS * BLOCK_SECTOR_SIZE; i++) {
        window()[i] = (uint8_t) (i * 7U + i / BLOCK_SECTOR_SIZE + sectors);
    }
    say("write ", call(BLOCK_WRITE, WRITTEN_SECTOR, WRITTEN_SECTORS));
    for (uint32_t i = 0; i < WRITTEN_SECTORS * BLOCK_SECTOR_SIZE; i++) {
        window()[i] = 0;
    }
    say("read back ", call(BLOCK_READ, WRITTEN_SECTOR, WRITTEN_SECTORS));
    for (uint32_t i = 0; i < WRITTEN_SECTORS * BLOCK_SECTOR_SIZE; i++) {
        if (window()[i] != (uint8_t) (i * 7U + i / BLOCK_SECTOR_SIZE + sectors)) {
            same = 0;
        }
    }
    say("same ", same);
    say("sync ", call(BLOCK_SYNC, 0, 0));
    say("none ", call(BLOCK_READ, 0, 0));
    say("too many ", call(BLOCK_READ, 0, BLOCK_WINDOW_SECTORS + 1U));
    say("past the end ", call(BLOCK_READ, sectors - 1U, 2));
    say("unknown ", call(99, 0, 1));
}

void notified(microkit_channel ch)
{
    (void) ch;
}
