/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * TOOLHELP's modules and global blocks, as this task has them: the system's
 * modules first, KERNEL before all, then its libraries, then its own; and the
 * blocks of its global heap, a module's segments known by their numbers.
 * On Windows 95 the walks go over every task's together, as its documentation
 * has it.
 */

#include "w16_handlers.h"

#include <stddef.h>

#include "dos_calls.h"

/* MODULEENTRY, by its fields' places. */
#define MODULE_SIZE 276U
#define MODULE_NAME 4U
#define MODULE_NAME_SIZE 10U
#define MODULE_HANDLE 14U
#define MODULE_USAGE 16U
#define MODULE_PATH 18U
#define MODULE_PATH_SIZE 256U
#define MODULE_NEXT 274U

/* GLOBALENTRY. */
#define BLOCK_SIZE 36U
#define BLOCK_ADDRESS 4U
#define BLOCK_BYTES 8U
#define BLOCK_HANDLE 12U
#define BLOCK_LOCKS 14U
#define BLOCK_FLAGS 18U
#define BLOCK_LOCAL_HEAP 20U
#define BLOCK_OWNER 22U
#define BLOCK_TYPE 24U
#define BLOCK_DATA 26U
#define BLOCK_NEXT 28U
#define BLOCK_NEXT_ALIKE 32U

#define GF_PDB_OWNER 0x0100U
/* How a DGROUP's block shows that it has a local heap. */
#define GF_LOCAL_HEAP 0x0004U
#define GMEM_SHARE 0x2000U
#define GT_DGROUP 1U
#define GT_DATA 2U
#define GT_CODE 3U
#define GT_MODULE 6U
#define GLOBAL_ALL 0U

#define INFO_SIZE 10U
#define TIMER_SIZE 12U
#define HEAPS_SIZE 12U
/* What GetFreeSystemResources says of the two heaps (user16.c). */
#define USER_FREE 98U
#define GDI_FREE 99U

/* A module, the system's or the task's; no file of its own for one of the system's. */
typedef struct
{
    const char *name;
    uint32_t name_length;
    uint16_t handle;
    uint16_t usage;
    const char *path;
    const W16Ne *ne;
    const W16Loaded *loaded;
} Module;

static void put16(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
}

static void put32(uint8_t *at, uint32_t value)
{
    put16(at, value);
    put16(at + 2, value >> 16);
}

static uint32_t long_in(const uint8_t *at)
{
    return (uint32_t) at[0] | (uint32_t) at[1] << 8 | (uint32_t) at[2] << 16 |
           (uint32_t) at[3] << 24;
}

/* The program's structure at @p far, when it says that it is one of @p size bytes. */
static uint8_t *entry_at(W16Host *host, uint32_t far, uint32_t size)
{
    uint8_t *entry =
        cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, size, true);

    return entry != NULL && long_in(entry) == size ? entry : NULL;
}

static cpu_next_t answer(GuestRegs *regs, bool done)
{
    w16_set_ax(regs, done ? 1U : 0U);

    return CpuGoOn;
}

/* The number of modules' places: the system's, the libraries', the task's own. */
static uint32_t module_places(const W16Host *host)
{
    return (uint32_t) W16ModuleCount + host->library_count + 1U;
}

/* The module at @p place, or false where a library has gone from it. */
static bool module_at(W16Host *host, uint32_t place, Module *out)
{
    uint32_t library = place - (uint32_t) W16ModuleCount;

    if (place < (uint32_t) W16ModuleCount) {
        w16_module_t system = (w16_module_t) place;

        out->name = w16_modules[place].name;
        for (out->name_length = 0; out->name[out->name_length] != '\0'; out->name_length++) {
        }
        out->handle = w16_system_handle(host, system, false);
        out->usage = 1;
        out->path = w16_system_path(host, system);
        out->ne = NULL;
        out->loaded = NULL;
        return out->handle != 0;
    }
    if (library < host->library_count) {
        const W16Library *there = host->libraries[library];

        out->name = there->name;
        out->name_length = there->name_length;
        out->handle = there->loaded.module;
        out->usage = there->usage;
        out->path = there->path;
        out->ne = &there->ne;
        out->loaded = &there->loaded;
        return there->used;
    }
    out->name = "";
    out->name_length = 0;
    (void) w16_ne_module_name(host->ne, &out->name, &out->name_length);
    out->handle = host->module;
    out->usage = 1;
    out->path = host->path;
    out->ne = host->ne;
    out->loaded = host->loaded;

    return true;
}

static void put_text(uint8_t *to, uint32_t size, const char *text, uint32_t length)
{
    for (uint32_t at = 0; at < size; at++) {
        to[at] = at < length && at + 1U < size ? (uint8_t) text[at] : 0U;
    }
}

/* The MODULEENTRY filled with the first module from @p place on; false where there is none. */
static bool module_from(W16Host *host, uint8_t *entry, uint32_t place)
{
    uint32_t places = module_places(host);
    Module module;
    uint32_t length = 0;

    while (place < places && !module_at(host, place, &module)) {
        place++;
    }
    if (place >= places) {
        return false;
    }
    while (module.path != NULL && module.path[length] != '\0') {
        length++;
    }
    put_text(entry + MODULE_NAME, MODULE_NAME_SIZE, module.name, module.name_length);
    put16(entry + MODULE_HANDLE, module.handle);
    put16(entry + MODULE_USAGE, module.usage);
    put_text(entry + MODULE_PATH, MODULE_PATH_SIZE, module.path, length);
    put16(entry + MODULE_NEXT, place + 1U);

    return true;
}

/* ModuleFirst(lpme) and ModuleNext(lpme): wNext is the place to go on from. */
cpu_next_t th16_ModuleFirst(W16Host *host, GuestRegs *regs)
{
    uint8_t *entry = entry_at(host, w16_arg32(host, regs, 0), MODULE_SIZE);

    return answer(regs, entry != NULL && module_from(host, entry, 0));
}

cpu_next_t th16_ModuleNext(W16Host *host, GuestRegs *regs)
{
    uint8_t *entry = entry_at(host, w16_arg32(host, regs, 0), MODULE_SIZE);
    uint32_t next =
        entry != NULL ? entry[MODULE_NEXT] | (uint32_t) entry[MODULE_NEXT + 1U] << 8 : 0;

    return answer(regs, next != 0 && module_from(host, entry, next));
}

/* The place of the module that @p handle names, or of the one called @p name; else past them all.
 */
static uint32_t place_of(W16Host *host, uint16_t handle, const char *name)
{
    uint32_t places = module_places(host);
    uint32_t place = 0;

    for (; place < places; place++) {
        Module module;
        uint32_t same = 0;

        if (!module_at(host, place, &module)) {
            continue;
        }
        while (name != NULL && same < module.name_length && name[same] == module.name[same]) {
            same++;
        }
        if (name != NULL ? same == module.name_length && name[same] == '\0'
                         : handle != 0 && module.handle == handle) {
            break;
        }
    }

    return place;
}

/* ModuleFindHandle(lpme, hModule): a module's handle alone, no instance's; the handle again, or 0.
 */
cpu_next_t th16_ModuleFindHandle(W16Host *host, GuestRegs *regs)
{
    uint16_t handle = w16_arg16(host, regs, 0);
    uint8_t *entry = entry_at(host, w16_arg32(host, regs, 2), MODULE_SIZE);
    bool found = entry != NULL && module_from(host, entry, place_of(host, handle, NULL));

    w16_set_ax(regs, found ? handle : 0U);

    return CpuGoOn;
}

/* ModuleFindName(lpme, lpstrName): by its letters as they are; the module's handle, or 0. */
cpu_next_t th16_ModuleFindName(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint8_t *entry = entry_at(host, w16_arg32(host, regs, 4), MODULE_SIZE);
    uint32_t length = 0;
    const char *name =
        cpu_string_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, &length);
    bool found = entry != NULL && name != NULL && module_from(host, entry, place_of(host, 0, name));

    w16_set_ax(regs, found ? entry[MODULE_HANDLE] | (uint32_t) entry[MODULE_HANDLE + 1U] << 8 : 0U);

    return CpuGoOn;
}

/* What a module's segment, or its database, is; false for a block that is no module's. */
static bool put_owner(W16Host *host, uint8_t *entry, uint16_t handle)
{
    uint32_t places = module_places(host);

    for (uint32_t place = (uint32_t) W16ModuleCount; place < places; place++) {
        Module module;

        if (!module_at(host, place, &module) || module.loaded == NULL) {
            continue;
        }
        if ((module.handle | 1U) == (handle | 1U)) {
            put16(entry + BLOCK_OWNER, module.handle);
            put16(entry + BLOCK_TYPE, GT_MODULE);
            return true;
        }
        for (uint32_t at = 0; at < module.ne->segment_count; at++) {
            uint16_t selector = module.loaded->selectors[at];

            if (selector != 0 && selector == (handle | 1U)) {
                bool dgroup = selector == module.loaded->dgroup;

                put16(entry + BLOCK_OWNER, module.handle);
                put16(entry + BLOCK_TYPE,
                      dgroup                                                       ? GT_DGROUP
                      : (module.ne->segments[at].flags & W16_NE_SEGMENT_DATA) != 0 ? GT_DATA
                                                                                   : GT_CODE);
                put16(entry + BLOCK_DATA, at + 1U);
                put16(entry + BLOCK_FLAGS, dgroup ? GF_LOCAL_HEAP : 0U);
                put16(entry + BLOCK_LOCAL_HEAP, dgroup ? 1U : 0U);
                return true;
            }
        }
    }

    return false;
}

/* The GLOBALENTRY filled with the block that @p handle names, or its first selector. */
static bool put_block(W16Host *host, uint8_t *entry, uint16_t handle)
{
    const W16GlobalBlock *block = handle != 0 ? w16_global_block(host->global, handle) : NULL;
    uint16_t first;

    if (block == NULL) {
        return false;
    }
    first = (uint16_t) (handle & ~1U);
    for (uint32_t at = BLOCK_ADDRESS; at < BLOCK_SIZE; at++) {
        entry[at] = 0;
    }
    put32(entry + BLOCK_ADDRESS, block->base);
    put32(entry + BLOCK_BYTES, block->size);
    put16(entry + BLOCK_HANDLE, first);
    put16(entry + BLOCK_LOCKS, block->locks);
    if (!put_owner(host, entry, first)) {
        bool shared = (block->flags & GMEM_SHARE) != 0;

        put16(entry + BLOCK_OWNER, shared ? host->module : host->task.htask);
        put16(entry + BLOCK_FLAGS, shared ? 0U : GF_PDB_OWNER);
    }

    return true;
}

/* GlobalEntryHandle(lpge, hItem). */
cpu_next_t th16_GlobalEntryHandle(W16Host *host, GuestRegs *regs)
{
    uint8_t *entry = entry_at(host, w16_arg32(host, regs, 2), BLOCK_SIZE);

    return answer(regs, entry != NULL && put_block(host, entry, w16_arg16(host, regs, 0)));
}

/* GlobalEntryModule(lpge, hModule, wSeg): the block of the module's segment, numbered from 1. */
cpu_next_t th16_GlobalEntryModule(W16Host *host, GuestRegs *regs)
{
    uint16_t number = w16_arg16(host, regs, 0);
    uint32_t place = place_of(host, w16_arg16(host, regs, 2), NULL);
    uint8_t *entry = entry_at(host, w16_arg32(host, regs, 4), BLOCK_SIZE);
    Module module;

    return answer(regs, entry != NULL && place < module_places(host) &&
                            module_at(host, place, &module) && module.loaded != NULL &&
                            number != 0 && number <= module.ne->segment_count &&
                            put_block(host, entry, module.loaded->selectors[number - 1U]));
}

/* The GLOBALENTRY filled with the first block from the heap's slot @p slot on. */
static bool block_from(W16Host *host, uint8_t *entry, uint32_t slot)
{
    while (slot < CPU_SELECTORS && !host->global->blocks[slot].used) {
        slot++;
    }
    if (slot >= CPU_SELECTORS || !put_block(host, entry, (uint16_t) (slot << 3 | 6U))) {
        return false;
    }
    put32(entry + BLOCK_NEXT, slot + 1U);
    put32(entry + BLOCK_NEXT_ALIKE, slot + 1U);

    return true;
}

/*
 * GlobalFirst(lpge, wFlags) and GlobalNext(lpge, wFlags): every block; there
 * is no list of free ones or of those that can be thrown away.
 */
cpu_next_t th16_GlobalFirst(W16Host *host, GuestRegs *regs)
{
    uint8_t *entry = entry_at(host, w16_arg32(host, regs, 2), BLOCK_SIZE);

    return answer(regs, entry != NULL && w16_arg16(host, regs, 0) == GLOBAL_ALL &&
                            block_from(host, entry, 0));
}

cpu_next_t th16_GlobalNext(W16Host *host, GuestRegs *regs)
{
    uint8_t *entry = entry_at(host, w16_arg32(host, regs, 2), BLOCK_SIZE);
    uint32_t next = entry != NULL ? long_in(entry + BLOCK_NEXT) : 0;

    return answer(regs, next != 0 && w16_arg16(host, regs, 0) == GLOBAL_ALL &&
                            block_from(host, entry, next));
}

/* GlobalInfo(lpgi): how many blocks there are, one of them free as the rest of the memory is. */
cpu_next_t th16_GlobalInfo(W16Host *host, GuestRegs *regs)
{
    uint8_t *info = entry_at(host, w16_arg32(host, regs, 0), INFO_SIZE);
    uint32_t count = 1;

    if (info != NULL) {
        for (uint32_t slot = 0; slot < CPU_SELECTORS; slot++) {
            count += host->global->blocks[slot].used ? 1U : 0U;
        }
        put16(info + 4, count);
        put16(info + 6, 1);
        put16(info + 8, 0);
    }

    return answer(regs, info != NULL);
}

/* GlobalHandleToSel(hItem). */
cpu_next_t th16_GlobalHandleToSel(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_arg16(host, regs, 0) | 1U);

    return CpuGoOn;
}

/* TimerCount(lpti): since Windows started, and in this virtual machine, which has run as long. */
cpu_next_t th16_TimerCount(W16Host *host, GuestRegs *regs)
{
    uint8_t *info = entry_at(host, w16_arg32(host, regs, 0), TIMER_SIZE);

    if (info != NULL) {
        uint32_t ticks = host->os->tick_count(host->os_context);

        put32(info + 4, ticks);
        put32(info + 8, ticks);
    }

    return answer(regs, info != NULL);
}

/* SystemHeapInfo(lpshi): USER's and GDI's heaps, how much is free of each and where it is. */
cpu_next_t th16_SystemHeapInfo(W16Host *host, GuestRegs *regs)
{
    uint8_t *info = entry_at(host, w16_arg32(host, regs, 0), HEAPS_SIZE);

    if (info != NULL) {
        put16(info + 4, USER_FREE);
        put16(info + 6, GDI_FREE);
        put16(info + 8, w16_system_handle(host, W16ModuleUser, true));
        put16(info + 10, w16_system_handle(host, W16ModuleGdi, true));
    }

    return answer(regs, info != NULL);
}
