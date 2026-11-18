/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "load_set.h"

#include "file.h"
#include "libk.h"
#include "physmap.h"
#include "system_dlls.h"
#include "thread.h"

static uint32_t whole_frames(uint32_t size)
{
    return (size + PHYS_FRAME_SIZE - 1U) & ~(PHYS_FRAME_SIZE - 1U);
}

/* The caller's room starts past the set, on a boundary any of its fields can sit on. */
static uint32_t room_offset(void)
{
    return (sizeof(LoadSet) + 7U) & ~7U;
}

DWORD load_set_begin(LoadSet **set_out, uint32_t room, void **room_out)
{
    PhysAllocator *allocator = process_address_space()->allocator;
    PhysRange storage;

    if (phys_allocate_aligned_range(allocator, whole_frames(room_offset() + room), PHYS_FRAME_SIZE,
                                    &storage) != PhysOk) {
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    uint8_t *bytes = phys_to_virt(storage.base);
    LoadSet *set = (LoadSet *) bytes;

    memset(bytes, 0, room_offset() + room);
    set->storage = storage;
    set->allocator = allocator;
    thread_current()->wait.load_set = set;
    *set_out = set;
    *room_out = bytes + room_offset();

    return ERROR_SUCCESS;
}

/* At most size - 1 bytes of a name, and its end. */
static void copy_name(char *out, size_t size, const char *name)
{
    size_t length = strlen(name);

    if (length >= size) {
        length = size - 1U;
    }
    memcpy(out, name, length);
    out[length] = '\0';
}

/* A file's own frames, as many as its bytes take. */
static PhysRange frames_of(const LoadFile *file)
{
    PhysRange frames = {file->bytes.base, whole_frames(file->bytes.size)};

    return frames;
}

/*
 * One file, held, read whole into frames of its own and checked as @p kind.
 * It is counted in the set as soon as it is held, so that whatever fails
 * after gives its hold back with the rest.
 */
static DWORD add_file(LoadSet *set, const char *full, const char *canonical, pe_image_kind_t kind,
                      bool check)
{
    uint32_t got = 0;

    if (set->count >= PROCESS_FILES_KEPT) {
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    LoadFile *file = &set->files[set->count];
    DWORD error = kernel32_file_hold(full, &file->hold, &file->bytes.size);

    if (error != ERROR_SUCCESS) {
        return error;
    }
    set->count++;
    copy_name(file->path, sizeof(file->path), full);
    copy_name(file->canonical, sizeof(file->canonical), canonical);
    if (file->bytes.size == 0) {
        return ERROR_BAD_EXE_FORMAT;
    }

    PhysRange frames;

    if (phys_allocate_aligned_range(set->allocator, whole_frames(file->bytes.size), PHYS_FRAME_SIZE,
                                    &frames) != PhysOk) {
        file->bytes.size = 0;
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    file->bytes.base = frames.base;

    uint8_t *bytes = phys_to_virt(file->bytes.base);

    error = kernel32_file_read_at(file->hold, 0, bytes, file->bytes.size, &got);
    if (error != ERROR_SUCCESS) {
        return error;
    }
    if (got != file->bytes.size) {
        return ERROR_GEN_FAILURE;
    }

    pe_error_t valid = check ? pe_validate(bytes, file->bytes.size, kind, &set->checked) : PeOk;

    if (valid != PeOk) {
        return kind == PeImageExecutable ? ERROR_BAD_EXE_FORMAT : k32_load_error(valid);
    }

    return ERROR_SUCCESS;
}

DWORD load_set_program(LoadSet *set, const char *full)
{
    return add_file(set, full, "", PeImageExecutable, true);
}

DWORD load_set_file(LoadSet *set, const char *full)
{
    return add_file(set, full, "", PeImageExecutable, false);
}

static bool has(const LoadSet *set, const char *canonical)
{
    for (uint32_t i = 1; i < set->count; i++) {
        if (strcmp(set->files[i].canonical, canonical) == 0) {
            return true;
        }
    }

    return false;
}

typedef struct
{
    LoadSet *set;
    const LoadPlaces *places;
    DWORD error;
} ImportWalk;

static bool take_import(void *context, const char *dll_name)
{
    ImportWalk *walk = context;
    char canonical[MODULES_NAME_SIZE];
    char full[FILE_PATH_MAX];

    if (!modules_canonical_name(dll_name, canonical) || system_dll_named(canonical) != NULL ||
        has(walk->set, canonical) ||
        !kernel32_search(walk->places->program, walk->places->current, walk->places->path_list,
                         canonical, full)) {
        return true;
    }

    walk->error = add_file(walk->set, full, canonical, PeImageLibrary, true);

    return walk->error == ERROR_SUCCESS;
}

/* Breadth first: each file read is walked in its turn, so a DLL's own imports come too. */
DWORD load_set_imports(LoadSet *set, const LoadPlaces *places)
{
    for (uint32_t i = 0; i < set->count; i++) {
        const LoadFile *file = &set->files[i];
        const uint8_t *bytes = phys_to_virt(file->bytes.base);
        ImportWalk walk = {set, places, ERROR_SUCCESS};

        if (pe_validate(bytes, file->bytes.size, i == 0 ? PeImageExecutable : PeImageLibrary,
                        &set->walked) != PeOk) {
            continue;
        }

        pe_error_t error =
            pe_import_names(&set->walked, bytes, file->bytes.size, take_import, &walk);

        if (walk.error != ERROR_SUCCESS) {
            return walk.error;
        }
        if (error != PeOk) {
            return k32_load_error(error);
        }
    }

    return ERROR_SUCCESS;
}

bool load_set_find(const LoadSet *set, const char *canonical, PhysRange *bytes_out)
{
    for (uint32_t i = 1; i < set->count; i++) {
        if (strcmp(set->files[i].canonical, canonical) == 0) {
            *bytes_out = set->files[i].bytes;
            return true;
        }
    }

    return false;
}

void load_set_give(LoadSet *set, Win32Process *keeper)
{
    for (uint32_t i = 0; i < set->count; i++) {
        LoadFile *file = &set->files[i];

        if (file->hold != NULL && process_keep_file(keeper, file->hold)) {
            file->hold = NULL;
        }
    }
}

static void give_back(LoadSet *set)
{
    for (uint32_t i = 0; i < set->count; i++) {
        LoadFile *file = &set->files[i];

        if (file->hold != NULL) {
            file_object_release(file->hold);
            file->hold = NULL;
        }
        if (file->bytes.base != 0) {
            phys_release_range(set->allocator, frames_of(file));
        }
    }

    phys_release_range(set->allocator, set->storage);
}

void load_set_end(LoadSet *set)
{
    thread_current()->wait.load_set = NULL;
    give_back(set);
}

void kernel32_load_set_abandon(void *set)
{
    give_back(set);
}
