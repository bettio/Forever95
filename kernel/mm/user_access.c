/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user_access.h"

#include "libk.h"
#include "physmap.h"

#define PAGE_MASK (~(VM_PAGE_SIZE - 1))

static user_access_page_fn page_asked;

void user_access_ask(user_access_page_fn ask)
{
    page_asked = ask;
}

static bool page_flags(const VmSpace *space, uint32_t page, uint32_t *flags_out)
{
    bool mapped = vm_lookup(space, page, NULL, flags_out);

    /* A page that is kept but open to nobody may be a stack's next one. */
    if ((!mapped || (*flags_out & VmPagePresent) == 0) && page_asked != NULL &&
        page_asked(space, page)) {
        mapped = vm_lookup(space, page, NULL, flags_out);
    }

    return mapped;
}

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
        if (!page_flags(space, page, &flags) || (flags & required) != required) {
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

/*
 * Only called on a range already checked, so every page it reaches is mapped.
 * The page is marked as the processor marks one the program reads or writes,
 * so a ReadFile into a file mapping's view leaves that page written (ADR-201).
 */
static void *frame_byte(const VmSpace *space, uint32_t address, bool written)
{
    uint32_t pa = 0;

    vm_lookup(space, address, &pa, NULL);
    vm_mark_used(space, address, written);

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

        memcpy(out, frame_byte(space, address, false), chunk);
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

        memcpy(frame_byte(space, address, true), in, chunk);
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

        dest[index] = *(const char *) frame_byte(space, byte_address, false);
        if (dest[index] == '\0') {
            return UserAccessOk;
        }
    }

    dest[dest_size - 1] = '\0';

    return UserAccessTooLong;
}

bool user_string_length(const VmSpace *space, uint32_t address, uint32_t most, uint32_t *length_out)
{
    for (uint32_t index = 0; index <= most; index++) {
        uint32_t byte_address = address + index;
        bool new_page = index == 0 || (byte_address & (VM_PAGE_SIZE - 1)) == 0;

        if (byte_address < address || (new_page && !user_range_readable(space, byte_address, 1))) {
            return false;
        }
        if (*(const char *) frame_byte(space, byte_address, false) == '\0') {
            *length_out = index;
            return true;
        }
    }
    *length_out = most + 1U;

    return true;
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

        if (*(const char *) frame_byte(space, byte_address, false) == '\0') {
            return true;
        }
    }

    return true;
}
