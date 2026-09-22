/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "process_spawn.h"

#include "app_load.h"
#include "boot_info.h"
#include "exports.h"
#include "libk.h"
#include "modules.h"
#include "thread.h"

/*
 * What the module registry's callbacks reach: the DLL files. The catalog is
 * the boot's, the same for every process, so one context serves them all.
 */
typedef struct
{
    const BootObjectCatalog *catalog;
} LoaderContext;

static LoaderContext loader_context;

/*
 * Every boot object other than the program and its input is a DLL file,
 * called by its module's file name (ADR-042, ADR-048).
 */
static bool find_library(void *context, const char *canonical, PhysRange *file_out)
{
    const BootObjectCatalog *catalog = ((const LoaderContext *) context)->catalog;

    for (size_t i = 0; i < catalog->objects_len; i++) {
        const BootObject *object = &catalog->objects[i];
        char name[BOOT_MODULE_NAME_SIZE];
        char library[MODULES_NAME_SIZE];

        if ((object->flags & (BOOT_OBJECT_APPLICATION | BOOT_OBJECT_INPUT)) != 0 ||
            !boot_object_file_name(object, name, sizeof(name)) ||
            !modules_canonical_name(name, library)) {
            continue;
        }

        if (strcmp(library, canonical) == 0) {
            *file_out = object->bytes;
            return true;
        }
    }

    return false;
}

/*
 * A DLL is placed like the program, as a region of the address space of the
 * process that loads it, the moment it is mapped (ADR-042, ADR-054).
 */
static pe_error_t map_library(void *context, PhysRange file, PeHeaders *headers, PhysRange *image)
{
    (void) context;

    return app_map_library(process_address_space(), file, headers, image);
}

static void unmap_library(void *context, PhysRange image)
{
    (void) context;

    app_unmap_library(process_address_space(), image);
}

static bool resolve_kernel32(const char *symbol_name, uint32_t *address_out)
{
    return win32_resolve_export(PE_SUPPORTED_DLL_NAME, symbol_name, address_out);
}

static bool image_name(const BootObject *program, char *name, size_t name_size)
{
    if ((program->flags & BOOT_OBJECT_APPLICATION) != 0) {
        if (sizeof(BOOT_APPLICATION_MODULE_NAME) > name_size) {
            return false;
        }

        memcpy(name, BOOT_APPLICATION_MODULE_NAME, sizeof(BOOT_APPLICATION_MODULE_NAME));
        return true;
    }

    return boot_object_file_name(program, name, name_size);
}

process_spawn_error_t process_spawn_empty(const BootObjectCatalog *catalog,
                                          PhysAllocator *allocator, const BootObject *program,
                                          Win32Process **process_out)
{
    char name[BOOT_MODULE_NAME_SIZE];

    if (!image_name(program, name, sizeof(name))) {
        return ProcessSpawnBadName;
    }

    switch (process_create(allocator, name, process_out)) {
    case ProcessCreateOk:
        break;

    case ProcessCreatePoolFull:
        return ProcessSpawnPoolFull;

    case ProcessCreateBadName:
        return ProcessSpawnBadName;

    default:
        return ProcessSpawnNoMemory;
    }

    loader_context.catalog = catalog;

    const ModuleLoader loader = {find_library, map_library, unmap_library, resolve_kernel32,
                                 &loader_context};

    modules_init(process_modules(), &loader);

    return ProcessSpawnOk;
}

pe_error_t process_load_executable(const BootObject *program)
{
    pe_error_t error =
        app_load_image(process_address_space(), program->bytes, modules_resolve_import,
                       process_modules(), process_loaded_image(), process_import_summary());

    if (error == PeOk) {
        process_set_image(process_loaded_image()->image);
    }

    return error;
}

process_spawn_error_t process_spawn(const BootObjectCatalog *catalog, PhysAllocator *allocator,
                                    const BootObject *program, const BootObject *input,
                                    Win32Process **process_out, pe_error_t *load_error_out)
{
    Win32Process *process;

    process_spawn_error_t error = process_spawn_empty(catalog, allocator, program, &process);
    if (error != ProcessSpawnOk) {
        return error;
    }

    if (input != NULL) {
        process_set_input(boot_object_data(input), input->bytes.size);
    }

    /*
     * What stopped the load is recorded in the process, the failing DLL's
     * name included, so it is left to the caller to read before reaping.
     */
    *load_error_out = process_load_executable(program);
    if (*load_error_out != PeOk) {
        *process_out = process;
        return ProcessSpawnLoadFailed;
    }

    if (process_create_primary_thread() != ThreadOk) {
        process_reap(process);
        return ProcessSpawnNoMemory;
    }

    *process_out = process;

    return ProcessSpawnOk;
}

process_spawn_error_t process_spawn_boot_object(const BootObjectCatalog *catalog,
                                                PhysAllocator *allocator, const char *name,
                                                const BootObject *input, Win32Process **process_out,
                                                pe_error_t *load_error_out)
{
    const BootObject *program = strcmp(name, BOOT_APPLICATION_MODULE_NAME) == 0
                                    ? boot_objects_application(catalog)
                                    : boot_objects_find(catalog, name);

    if (program == NULL) {
        return ProcessSpawnNotFound;
    }

    return process_spawn(catalog, allocator, program, input, process_out, load_error_out);
}
