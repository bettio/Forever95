/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "fw_cfg.h"

#include <stdbool.h>

#include "ioport.h"

/* The device's ports on a PC: the item to read, then its bytes one at a time. */
#define SELECTOR_PORT 0x510
#define DATA_PORT 0x511

#define ITEM_SIGNATURE 0x0000U
#define ITEM_FILE_DIRECTORY 0x0019U

/* A directory entry's name field; QEMU's names are shorter and end in NUL. */
#define FILE_NAME_SIZE 56U

static void select_item(uint16_t item)
{
    ioport_outw(SELECTOR_PORT, item);
}

static uint32_t read_big_endian(uint32_t bytes)
{
    uint32_t value = 0;

    for (uint32_t i = 0; i < bytes; i++) {
        value = (value << 8) | ioport_inb(DATA_PORT);
    }

    return value;
}

static bool device_present(void)
{
    static const char signature[] = "QEMU";

    select_item(ITEM_SIGNATURE);
    for (uint32_t i = 0; i < sizeof(signature) - 1; i++) {
        if (ioport_inb(DATA_PORT) != (uint8_t) signature[i]) {
            return false;
        }
    }

    return true;
}

/* The entry's name, read whole so the next entry starts where it should. */
static bool name_matches(const char *name)
{
    bool same = true;
    bool ended = false;

    for (uint32_t i = 0; i < FILE_NAME_SIZE; i++) {
        char c = (char) ioport_inb(DATA_PORT);

        if (ended) {
            continue;
        }
        if (c != name[i]) {
            same = false;
        }
        if (c == '\0' || name[i] == '\0') {
            ended = true;
        }
    }

    return same && ended;
}

uint32_t fw_cfg_read_file(const char *name, uint8_t *out, uint32_t size)
{
    if (!device_present()) {
        return 0;
    }

    select_item(ITEM_FILE_DIRECTORY);

    uint32_t count = read_big_endian(4);

    for (uint32_t i = 0; i < count; i++) {
        uint32_t file_size = read_big_endian(4);
        uint16_t item = (uint16_t) read_big_endian(2);

        (void) read_big_endian(2);
        if (!name_matches(name)) {
            continue;
        }

        uint32_t length = file_size < size ? file_size : size;

        select_item(item);
        for (uint32_t j = 0; j < length; j++) {
            out[j] = ioport_inb(DATA_PORT);
        }

        return length;
    }

    return 0;
}
