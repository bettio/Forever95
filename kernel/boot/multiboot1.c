/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "multiboot1.h"

#include "libk.h"

/*
 * Field offsets within the Multiboot v1 information block. Fields are read
 * with memcpy at these offsets rather than through an overlaid struct: the
 * block is bootloader-owned external data, and nothing in the handover
 * guarantees it matches this compiler's idea of structure padding.
 */
#define MULTIBOOT1_INFO_FLAGS_OFFSET 0
#define MULTIBOOT1_INFO_CMDLINE_OFFSET 16

#define MULTIBOOT1_FLAG_CMDLINE (1U << 2)

static uint32_t read_u32(uint32_t address)
{
    uint32_t value;

    memcpy(&value, (const void *) (uintptr_t) address, sizeof(value));

    return value;
}

bool multiboot1_is_valid_magic(uint32_t magic)
{
    return magic == MULTIBOOT1_BOOTLOADER_MAGIC;
}

bool multiboot1_copy_command_line(uint32_t info_addr, char out[], size_t out_size)
{
    if (out_size == 0) {
        return false;
    }

    out[0] = '\0';

    if (info_addr == 0) {
        return false;
    }

    uint32_t flags = read_u32(info_addr + MULTIBOOT1_INFO_FLAGS_OFFSET);
    if ((flags & MULTIBOOT1_FLAG_CMDLINE) == 0) {
        return false;
    }

    uint32_t cmdline_addr = read_u32(info_addr + MULTIBOOT1_INFO_CMDLINE_OFFSET);
    if (cmdline_addr == 0) {
        return false;
    }

    const char *cmdline = (const char *) (uintptr_t) cmdline_addr;
    size_t i = 0;
    while (i + 1 < out_size && cmdline[i] != '\0') {
        out[i] = cmdline[i];
        i++;
    }
    out[i] = '\0';

    return cmdline[i] == '\0';
}
