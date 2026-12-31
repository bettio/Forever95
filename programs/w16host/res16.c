/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * KERNEL's resources, read from the module's own file. A resource's handle is
 * where its entry lies in the module's resource table, counted from the NE
 * header: the same resource answers the same handle every time, and nothing
 * holds a slot (the place's encoding is PROVISIONAL). LoadResource copies the
 * bytes into a block of the global heap that LockResource locks.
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
        return &host->libraries[library]->ne;
    }

    return instance == 0 || instance == host->task.hinstance || instance == host->module ? host->ne
                                                                                         : NULL;
}

/* A resource's name @p name, @p length long: a number written "#n", or a text of its own. */
static bool name_in(const char *name, uint32_t length, uint16_t *number_out, char *text,
                    uint32_t *length_out)
{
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

/* A resource's name or type where the program has it: a number (a selector of 0), or a text. */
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

    return name_in(name, length, number_out, text, length_out);
}

/* The resource a handle names in the module an instance names, if it is one. */
static bool resource_of(W16Host *host, uint16_t instance, uint16_t handle, const W16Ne **ne_out,
                        W16NeResource *where)
{
    const W16Ne *ne = module_of(host, instance);

    *ne_out = ne;

    return ne != NULL && handle != 0 && w16_ne_resource_entry(ne, ne->header + handle, where);
}

const uint8_t *w16_resource_bytes(W16Host *host, uint16_t instance, uint32_t type_far,
                                  uint32_t name_far, uint32_t *length_out, W16ResourcePlace *place)
{
    const W16Ne *ne = module_of(host, instance);
    char type_text[NAME_SIZE];
    char name_text[NAME_SIZE];
    uint16_t type = 0;
    uint16_t name = 0;
    uint32_t type_length = 0;
    uint32_t name_length = 0;
    W16NeResource where;

    *length_out = 0;
    if (ne == NULL || !name_of(host, type_far, &type, type_text, &type_length) ||
        !name_of(host, name_far, &name, name_text, &name_length) ||
        !w16_ne_resource(ne, type, type_length != 0 ? type_text : NULL, type_length, name,
                         name_length != 0 ? name_text : NULL, name_length, &where) ||
        !where.whole) {
        return NULL;
    }
    if (place != NULL) {
        place->module = ne;
        place->entry = where.entry;
    }
    *length_out = where.length;

    return &ne->file[where.offset];
}

const uint8_t *w16_resource_called(W16Host *host, uint16_t instance, uint16_t type,
                                   const char *name, uint32_t length, uint16_t number,
                                   uint32_t *length_out)
{
    const W16Ne *ne = module_of(host, instance);
    char text[NAME_SIZE];
    uint16_t called = (uint16_t) (W16_NE_RESOURCE_INTEGER | number);
    uint32_t text_length = 0;
    W16NeResource where;

    *length_out = 0;
    if (ne == NULL || (name != NULL && !name_in(name, length, &called, text, &text_length)) ||
        !w16_ne_resource(ne, (uint16_t) (W16_NE_RESOURCE_INTEGER | type), NULL, 0, called,
                         text_length != 0 ? text : NULL, text_length, &where) ||
        !where.whole) {
        return NULL;
    }
    *length_out = where.length;

    return &ne->file[where.offset];
}

const uint8_t *w16_resource_of_type(W16Host *host, uint16_t instance, const char *type,
                                    uint32_t name_far, uint32_t *length_out)
{
    const W16Ne *ne = module_of(host, instance);
    char name_text[NAME_SIZE];
    uint16_t name = 0;
    uint32_t name_length = 0;
    uint32_t type_length = 0;
    W16NeResource where;

    while (type[type_length] != '\0') {
        type_length++;
    }
    *length_out = 0;
    if (ne == NULL || !name_of(host, name_far, &name, name_text, &name_length) ||
        !w16_ne_resource(ne, 0, type, type_length, name, name_length != 0 ? name_text : NULL,
                         name_length, &where) ||
        !where.whole) {
        return NULL;
    }
    *length_out = where.length;

    return &ne->file[where.offset];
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
    if (where.entry - ne->header < 0x10000UL) {
        w16_set_ax(regs, (uint16_t) (where.entry - ne->header));
    }

    return CpuGoOn;
}

/* LoadResource(hInstance, hResInfo): the bytes in a block of their own, its handle, or 0, as for
 * one that the file's end cuts short (run.w16_cutres). */
cpu_next_t k16_LoadResource(W16Host *host, GuestRegs *regs)
{
    const W16Ne *ne;
    W16NeResource where;
    uint16_t handle = 0;

    if (resource_of(host, w16_arg16(host, regs, 2), w16_arg16(host, regs, 0), &ne, &where) &&
        where.whole) {
        handle = w16_global_alloc(host->global, 0, where.length);
    }
    if (handle != 0) {
        uint32_t far = (uint32_t) w16_global_selector(handle) << 16;
        const uint8_t *bytes = &ne->file[where.offset];
        uint32_t left = where.length;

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

/* LockResource(hResData): GlobalLock's answer, for an icon's handle too. */
cpu_next_t k16_LockResource(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs,
                  w16_global_lock(host->global, w16_block_of(host, w16_arg16(host, regs, 0))));

    return CpuGoOn;
}

/* FreeResource(hResData): 0 once the block is freed. */
cpu_next_t k16_FreeResource(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_global_free(host->global, w16_arg16(host, regs, 0)) == 0 ? 0U : 1U);

    return CpuGoOn;
}

/* AccessResource(hInstance, hResInfo): the module's file, open at the resource's bytes, or -1. */
cpu_next_t k16_AccessResource(W16Host *host, GuestRegs *regs)
{
    uint16_t instance = w16_arg16(host, regs, 2);
    const char *path = w16_module_path(host, instance);
    const W16Ne *ne;
    W16NeResource where;
    uint16_t handle = 0xFFFFU;

    if (path != NULL && resource_of(host, instance, w16_arg16(host, regs, 0), &ne, &where)) {
        handle = w16_open_at(host, regs, path, where.offset);
    }
    w16_set_ax(regs, handle);

    return CpuGoOn;
}

/* SizeofResource(hInstance, hResInfo): its bytes. */
cpu_next_t k16_SizeofResource(W16Host *host, GuestRegs *regs)
{
    const W16Ne *ne;
    W16NeResource where;

    w16_set_dx_ax(regs,
                  resource_of(host, w16_arg16(host, regs, 2), w16_arg16(host, regs, 0), &ne, &where)
                      ? where.length
                      : 0);

    return CpuGoOn;
}
