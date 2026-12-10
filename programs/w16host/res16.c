/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * KERNEL's resources, read from the module's own file: a resource found is
 * a slot of the task's (its handle the slot's number, PROVISIONAL), loaded
 * into a block of the global heap that LockResource locks.
 */

#include "w16_handlers.h"

#include <stddef.h>

#include "dos_calls.h"

#define NAME_SIZE 64U
#define TILE_STEP (8UL << 16)

/* The module an instance names: the task's for 0 or its own, or one of its libraries. */
static const W16Ne *module_of(W16Host *host, uint16_t instance)
{
    int32_t library = w16_library_of(host, instance);

    if (library >= 0) {
        return &host->libraries[library].ne;
    }

    return instance == 0 || instance == host->task.hinstance || instance == host->module ? host->ne
                                                                                         : NULL;
}

/* A resource's name or type: a number (a selector of 0, or "#n") or a name of its own. */
static bool name_of(W16Host *host, uint32_t far, uint16_t *number_out, char *text,
                    uint32_t *length_out)
{
    uint32_t length = 0;
    const char *name;

    *number_out = 0;
    *length_out = 0;
    if ((far >> 16) == 0) {
        *number_out = (uint16_t) (W16_NE_RESOURCE_INTEGER | (far & 0x7FFFU));
        return true;
    }
    name = cpu_string_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, &length);
    if (name == NULL || length >= NAME_SIZE) {
        return false;
    }
    if (name[0] == '#') {
        uint16_t number = 0;

        for (uint32_t at = 1; at < length && name[at] >= '0' && name[at] <= '9'; at++) {
            number = (uint16_t) (number * 10U + (uint16_t) (name[at] - '0'));
        }
        *number_out = (uint16_t) (W16_NE_RESOURCE_INTEGER | number);
        return true;
    }
    for (uint32_t at = 0; at <= length; at++) {
        text[at] = name[at];
    }
    *length_out = length;

    return true;
}

/* FindResource(hInstance, lpName, lpType): its handle, or 0. */
cpu_next_t k16_FindResource(W16Host *host, GuestRegs *regs)
{
    const W16Ne *ne = module_of(host, w16_arg16(host, regs, 8));
    char type_text[NAME_SIZE];
    char name_text[NAME_SIZE];
    uint16_t type = 0;
    uint16_t name = 0;
    uint32_t type_length = 0;
    uint32_t name_length = 0;
    W16NeResource where;

    w16_set_ax(regs, 0);
    if (ne == NULL || !name_of(host, w16_arg32(host, regs, 0), &type, type_text, &type_length) ||
        !name_of(host, w16_arg32(host, regs, 4), &name, name_text, &name_length) ||
        !w16_ne_resource(ne, type, type_length != 0 ? type_text : NULL, type_length, name,
                         name_length != 0 ? name_text : NULL, name_length, &where)) {
        return CpuGoOn;
    }
    for (uint32_t at = 0; at < W16_RESOURCES; at++) {
        W16Resource *resource = &host->resources[at];

        if (!resource->used) {
            resource->used = true;
            resource->ne = ne;
            resource->where = where;
            w16_set_ax(regs, (uint16_t) (at + 1U));
            return CpuGoOn;
        }
    }

    return CpuGoOn;
}

static W16Resource *resource_of(W16Host *host, uint16_t handle)
{
    return handle != 0 && handle <= W16_RESOURCES && host->resources[handle - 1U].used
               ? &host->resources[handle - 1U]
               : NULL;
}

/* LoadResource(hInstance, hResInfo): the bytes in a block of their own, its handle, or 0. */
cpu_next_t k16_LoadResource(W16Host *host, GuestRegs *regs)
{
    W16Resource *resource = resource_of(host, w16_arg16(host, regs, 0));
    uint16_t handle = 0;

    if (resource != NULL && resource->where.offset + resource->where.length <= resource->ne->size) {
        handle = w16_global_alloc(host->global, 0, resource->where.length);
    }
    if (handle != 0) {
        uint32_t far = (uint32_t) w16_global_selector(handle) << 16;
        const uint8_t *bytes = &resource->ne->file[resource->where.offset];
        uint32_t left = resource->where.length;

        while (left != 0) {
            uint32_t piece = left < 0x8000U ? left : 0x8000U;
            uint32_t offset = far & DOS_OFFSET_MASK;

            (void) cpu_write(host->vm, (uint16_t) (far >> 16), offset, bytes, piece);
            bytes += piece;
            left -= piece;
            offset += piece;
            far = offset >= 0x10000U ? (far & 0xFFFF0000UL) + TILE_STEP
                                     : (far & 0xFFFF0000UL) | offset;
        }
    }
    w16_set_ax(regs, handle);

    return CpuGoOn;
}

/* LockResource(hResData): GlobalLock's answer. */
cpu_next_t k16_LockResource(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs, w16_global_lock(host->global, w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* FreeResource(hResData): 0 once the block is freed. */
cpu_next_t k16_FreeResource(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_global_free(host->global, w16_arg16(host, regs, 0)) == 0 ? 0U : 1U);

    return CpuGoOn;
}

/* SizeofResource(hInstance, hResInfo): its bytes. */
cpu_next_t k16_SizeofResource(W16Host *host, GuestRegs *regs)
{
    W16Resource *resource = resource_of(host, w16_arg16(host, regs, 0));

    w16_set_dx_ax(regs, resource != NULL ? resource->where.length : 0);

    return CpuGoOn;
}
