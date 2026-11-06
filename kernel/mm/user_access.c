/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user_access.h"

#include "libk.h"
#include "physmap.h"

#define PAGE_MASK (~(VM_PAGE_SIZE - 1))

static bool range_accessible(const VmSpace *space, uint32_t address, uint32_t size,
                             uint32_t required)
{
    if (size == 0) {
        return true;
    }

    /* Checked before any page is looked at, so a wrapped range is never walked. */
    uint32_t last = address + (size - 1);
    if (last < address || address < VM_USER_BASE || last >= VM_USER_LIMIT) {
        return false;
    }

    for (uint32_t page = address & PAGE_MASK;; page += VM_PAGE_SIZE) {
        uint32_t flags;
        if (!vm_lookup(space, page, NULL, &flags) || (flags & required) != required) {
            return false;
        }

        if (page == (last & PAGE_MASK)) {
            return true;
        }
    }
}

bool user_range_readable(const VmSpace *space, uint32_t address, uint32_t size)
{
    return range_accessible(space, address, size, VmPagePresent | VmPageUser);
}

bool user_range_writable(const VmSpace *space, uint32_t address, uint32_t size)
{
    return range_accessible(space, address, size, VmPagePresent | VmPageUser | VmPageWritable);
}

/* Only called on a range already checked, so every page it reaches is mapped. */
static void *frame_byte(const VmSpace *space, uint32_t address)
{
    uint32_t pa = 0;

    vm_lookup(space, address, &pa, NULL);

    return phys_to_virt(pa);
}

static uint32_t chunk_size(uint32_t address, uint32_t remaining)
{
    uint32_t to_page_end = VM_PAGE_SIZE - (address & (VM_PAGE_SIZE - 1));

    return remaining < to_page_end ? remaining : to_page_end;
}

bool user_copy_from(const VmSpace *space, void *dest, uint32_t address, uint32_t size)
{
    if (!user_range_readable(space, address, size)) {
        return false;
    }

    uint8_t *out = dest;
    while (size != 0) {
        uint32_t chunk = chunk_size(address, size);

        memcpy(out, frame_byte(space, address), chunk);
        out += chunk;
        address += chunk;
        size -= chunk;
    }

    return true;
}

bool user_copy_to(const VmSpace *space, uint32_t address, const void *src, uint32_t size)
{
    if (!user_range_writable(space, address, size)) {
        return false;
    }

    const uint8_t *in = src;
    while (size != 0) {
        uint32_t chunk = chunk_size(address, size);

        memcpy(frame_byte(space, address), in, chunk);
        in += chunk;
        address += chunk;
        size -= chunk;
    }

    return true;
}

user_access_result_t user_copy_string(const VmSpace *space, char *dest, size_t dest_size,
                                      uint32_t address)
{
    for (size_t index = 0; index < dest_size; index++) {
        uint32_t byte_address = address + (uint32_t) index;

        /* One page at a time would be quicker; one byte at a time is obviously right. */
        if (byte_address < address || !user_range_readable(space, byte_address, 1)) {
            return UserAccessFault;
        }

        dest[index] = *(const char *) frame_byte(space, byte_address);
        if (dest[index] == '\0') {
            return UserAccessOk;
        }
    }

    dest[dest_size - 1] = '\0';

    return UserAccessTooLong;
}

bool user_string_readable(const VmSpace *space, uint32_t address, uint32_t max)
{
    for (uint32_t index = 0; index < max; index++) {
        uint32_t byte_address = address + index;

        /* A byte is only read once its page has been checked, the first and each new one. */
        bool new_page = index == 0 || (byte_address & (VM_PAGE_SIZE - 1)) == 0;

        if (byte_address < address || (new_page && !user_range_readable(space, byte_address, 1))) {
            return false;
        }

        if (*(const char *) frame_byte(space, byte_address) == '\0') {
            return true;
        }
    }

    return true;
}
