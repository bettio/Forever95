/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "load_set.h"

#include "app_load.h"
#include "file.h"
#include "libk.h"
#include "physmap.h"
#include "system_dlls.h"
#include "thread.h"
#include "vm_host.h"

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
    set->outer = thread_current()->wait.load_set;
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
    if (kernel32_path_forms(full, file->path, file->short_path) != ERROR_SUCCESS) {
        copy_name(file->path, sizeof(file->path), full);
        for (char *c = file->path; *c != '\0'; c++) {
            *c = *c >= 'a' && *c <= 'z' ? (char) (*c - 'a' + 'A') : *c;
        }
        memcpy(file->short_path, file->path, sizeof(file->path));
    }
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

    file->kind = pe_classify(bytes, file->bytes.size, full);

    /* A program a VM host runs is the host's to check, not ours (ADR-269). */
    if (kind != PeImageLibrary && vm_host_name(file->kind) != NULL) {
        return ERROR_SUCCESS;
    }

    pe_error_t valid = check ? pe_validate(bytes, file->bytes.size, kind, &set->checked) : PeOk;

    if (valid != PeOk) {
        return kind != PeImageLibrary ? ERROR_BAD_EXE_FORMAT : k32_load_error(valid);
    }

    return ERROR_SUCCESS;
}

/* A program as the boot would run it: a windowed one only in a kernel with windows. */
DWORD load_set_program(LoadSet *set, const char *full)
{
    return add_file(set, full, "", APP_PROGRAM_KIND, true);
}

DWORD load_set_library(LoadSet *set, const char *full, const char *canonical)
{
    return add_file(set, full, canonical, PeImageLibrary, true);
}

DWORD load_set_file(LoadSet *set, const char *full)
{
    return add_file(set, full, "", PeImageExecutable, false);
}

static bool has(const LoadSet *set, const char *canonical)
{
    for (uint32_t i = 0; i < set->count; i++) {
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
        (walk->places->loaded != NULL && modules_find(walk->places->loaded, canonical) != NULL) ||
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

        if (pe_validate(bytes, file->bytes.size,
                        file->canonical[0] == '\0' ? APP_PROGRAM_KIND : PeImageLibrary,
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

/* The set's file a module name names: a program's set starts at its DLLs, a DLL's at itself. */
static LoadFile *named(const LoadSet *set, const char *canonical)
{
    for (uint32_t i = 0; i < set->count; i++) {
        if (set->files[i].canonical[0] != '\0' && strcmp(set->files[i].canonical, canonical) == 0) {
            return (LoadFile *) &set->files[i];
        }
    }

    return NULL;
}

const char *load_set_path_of(const LoadSet *set, const char *canonical)
{
    const LoadFile *file = named(set, canonical);

    return file != NULL ? file->path : NULL;
}

const char *load_set_short_path_of(const LoadSet *set, const char *canonical)
{
    const LoadFile *file = named(set, canonical);

    return file != NULL ? file->short_path : NULL;
}

FileObject *load_set_take_hold(LoadSet *set, const char *canonical)
{
    LoadFile *file = named(set, canonical);
    FileObject *hold = file != NULL ? file->hold : NULL;

    if (file != NULL) {
        file->hold = NULL;
    }

    return hold;
}

bool load_set_find(const LoadSet *set, const char *canonical, PhysRange *bytes_out)
{
    for (uint32_t i = 0; i < set->count; i++) {
        if (set->files[i].canonical[0] != '\0' && strcmp(set->files[i].canonical, canonical) == 0) {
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
    thread_current()->wait.load_set = set->outer;
    give_back(set);
}

/* A thread destroyed in a DllMain's load gives back every set it nested. */
void kernel32_load_set_abandon(void *set)
{
    LoadSet *inner = set;

    while (inner != NULL) {
        LoadSet *outer = inner->outer;

        give_back(inner);
        inner = outer;
    }
}
