/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_text_store.h"

#include "libk.h"

static bool block_taken(const GuiTextStore *store, uint32_t block)
{
    return (store->taken[block / 32U] & (1U << (block % 32U))) != 0;
}

static void mark_blocks(GuiTextStore *store, uint32_t first, uint32_t count, bool taken)
{
    for (uint32_t block = first; block < first + count; block++) {
        if (taken) {
            store->taken[block / 32U] |= 1U << (block % 32U);
        } else {
            store->taken[block / 32U] &= ~(1U << (block % 32U));
        }
    }
}

void gui_text_store_init(GuiTextStore *store, char *bytes, uint32_t size)
{
    memset(store, 0, sizeof(*store));
    store->bytes = bytes;
    if (bytes != NULL) {
        store->blocks = (size < GUI_TEXT_STORE_SIZE ? size : GUI_TEXT_STORE_SIZE) / GUI_TEXT_BLOCK;
    }
}

bool gui_text_store_reserve(GuiTextStore *store, GuiTextRun *run, uint32_t size)
{
    uint32_t blocks = (size + GUI_TEXT_BLOCK - 1U) / GUI_TEXT_BLOCK;

    if (blocks == 0) {
        blocks = 1;
    }
    if (blocks > store->blocks) {
        return false;
    }
    if (blocks <= run->blocks) {
        mark_blocks(store, run->first + blocks, run->blocks - blocks, false);
        run->blocks = (uint16_t) blocks;
        return true;
    }

    /* A run grows where it is when the blocks after it are free. */
    if (run->blocks != 0 && run->first + blocks <= store->blocks) {
        uint32_t block = run->first + run->blocks;

        while (block < run->first + blocks && !block_taken(store, block)) {
            block++;
        }
        if (block == run->first + blocks) {
            mark_blocks(store, run->first + run->blocks, blocks - run->blocks, true);
            run->blocks = (uint16_t) blocks;
            return true;
        }
    }

    uint32_t free_run = 0;

    for (uint32_t block = 0; block < store->blocks; block++) {
        free_run = block_taken(store, block) ? 0 : free_run + 1U;
        if (free_run == blocks) {
            uint32_t first = block + 1U - blocks;

            if (run->blocks != 0) {
                memcpy(store->bytes + first * GUI_TEXT_BLOCK,
                       store->bytes + run->first * GUI_TEXT_BLOCK, run->blocks * GUI_TEXT_BLOCK);
                mark_blocks(store, run->first, run->blocks, false);
            }
            mark_blocks(store, first, blocks, true);
            run->first = (uint16_t) first;
            run->blocks = (uint16_t) blocks;
            return true;
        }
    }

    return false;
}

void gui_text_store_release(GuiTextStore *store, GuiTextRun *run)
{
    mark_blocks(store, run->first, run->blocks, false);
    run->first = 0;
    run->blocks = 0;
}

char *gui_text_store_at(const GuiTextStore *store, GuiTextRun run)
{
    return run.blocks != 0 ? store->bytes + run.first * GUI_TEXT_BLOCK : NULL;
}

uint32_t gui_text_store_used(const GuiTextStore *store)
{
    uint32_t used = 0;

    for (uint32_t block = 0; block < store->blocks; block++) {
        used += block_taken(store, block) ? 1U : 0U;
    }

    return used;
}
