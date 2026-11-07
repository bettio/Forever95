/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "process_spawn.h"

#include "app_load.h"
#include "boot_info.h"
#include "handle_table.h"
#include "libk.h"
#include "modules.h"
#include "system_dlls.h"
#include "thread.h"

/*
 * Where the DLL files are: the boot's catalog, the same for every process.
 * Each process's registry calls back with the process as its context, since
 * a DLL is mapped into the process that loads it.
 */
static const BootObjectCatalog *library_catalog;

/*
 * Every boot object other than the program and its input is a DLL file,
 * called by its module's file name (ADR-042, ADR-048).
 */
static bool find_library(void *context, const char *canonical, PhysRange *file_out)
{
    const BootObjectCatalog *catalog = library_catalog;

    (void) context;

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
    return app_map_library(process_address_space_of(context), file, headers, image);
}

static void unmap_library(void *context, PhysRange image)
{
    app_unmap_library(process_address_space_of(context), image);
}

/*
 * A system DLL's import by ordinal is bound only when its ordinals are
 * Windows 95's, so that the number means what it means there (ADR-164); an
 * ordinal Windows 95 has and nothing here answers is unknown, as a name is.
 */
static bool resolve_system(const char *canonical, const char *symbol_name, uint32_t ordinal,
                           uint32_t *address_out, pe_error_t *error_out)
{
    const SysDllImage *dll = system_dll_named(canonical);

    if (dll == NULL) {
        return false;
    }

    if (symbol_name != NULL) {
        *error_out = system_dll_export(dll, symbol_name, address_out) ? PeOk : PeUnknownImport;
    } else if (!sysdll_image_has_ordinals(dll)) {
        *error_out = PeOrdinalImportUnsupported;
    } else {
        *error_out = system_dll_export_ordinal(dll, ordinal, address_out) ? PeOk : PeUnknownImport;
    }

    return true;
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
    char arguments[BOOT_MODULE_NAME_SIZE];

    if (!image_name(program, name, sizeof(name)) ||
        !boot_object_arguments(program, arguments, sizeof(arguments))) {
        return ProcessSpawnBadName;
    }

    switch (process_create(allocator, name, arguments, process_out)) {
    case ProcessCreateOk:
        break;

    case ProcessCreatePoolFull:
        return ProcessSpawnPoolFull;

    case ProcessCreateBadName:
        return ProcessSpawnBadName;

    default:
        return ProcessSpawnNoMemory;
    }

    library_catalog = catalog;

    const ModuleLoader loader = {find_library, map_library, unmap_library, resolve_system,
                                 *process_out};

    modules_init(process_modules_of(*process_out), &loader);

    return ProcessSpawnOk;
}

pe_error_t process_load_executable(Win32Process *process, const BootObject *program)
{
    pe_error_t error =
        app_load_image(process_address_space_of(process), program->bytes, modules_resolve_import,
                       process_modules_of(process), process_loaded_image_of(process),
                       process_import_summary_of(process));

    if (error == PeOk) {
        process_set_image(process, process_loaded_image_of(process)->image);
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
        handle_table_set_input(process_handles_of(process), boot_object_data(input),
                               input->bytes.size);
    }

    /*
     * What stopped the load is recorded in the process, the failing DLL's
     * name included, so it is left to the caller to read before reaping.
     */
    *load_error_out = process_load_executable(process, program);
    if (*load_error_out != PeOk) {
        *process_out = process;
        return ProcessSpawnLoadFailed;
    }

    /*
     * Windows 95 places the heap after the image and its static DLLs and
     * before the stack (Q17HEAP): D13RELO's moved DLL keeps its address.
     */
    if (!process_heap_create(process) || process_create_primary_thread(process) != ThreadOk) {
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
