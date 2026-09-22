/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _PROCESS_SPAWN_H_
#define _PROCESS_SPAWN_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "boot_objects.h"
#include "format.h"
#include "phys.h"
#include "process.h"

typedef enum
{
    ProcessSpawnOk,
    ProcessSpawnNotFound,
    ProcessSpawnPoolFull,
    ProcessSpawnNoMemory,
    ProcessSpawnBadName,
    ProcessSpawnLoadFailed
} process_spawn_error_t;

/**
 * @brief Make a process for a program, with nothing mapped in it yet
 *
 * Its space is loaded, and its DLLs will be looked up in the catalog as its
 * imports ask for them. It is not the current process: no thread of it runs. The application object
 * is always called APP.EXE, whatever its module was given as a name; any other object is called by
 * its file name.
 *
 * @param catalog Where the program's DLLs are found
 * @param allocator Where the process's memory is claimed from
 * @param program The executable's object, which names the process
 * @param[out] process_out Receives the process
 * @return ProcessSpawnOk, or what was missing
 */
process_spawn_error_t process_spawn_empty(const BootObjectCatalog *catalog,
                                          PhysAllocator *allocator, const BootObject *program,
                                          Win32Process **process_out);

/**
 * @brief Map an executable, and every DLL it needs, into a process
 *
 * The image becomes a region of the process's space before anything can be
 * handed its memory (ADR-011, ADR-054).
 *
 * @param process A process from process_spawn_empty, whose directory is loaded
 * @param program The executable's boot object
 * @return PeOk, or what stopped the load
 */
pe_error_t process_load_executable(Win32Process *process, const BootObject *program);

/**
 * @brief Make a process ready to run a program
 *
 * Protected-runtime spec section 9.3: the process, its space, its handles,
 * its image and DLLs, and its primary thread, whose stack comes last so the
 * program and its DLLs have the arena to themselves while they are placed
 * (ADR-054). The process is current and ready to start; nothing of it has
 * run.
 *
 * @param catalog Where the program and its DLLs are
 * @param allocator Where the process's memory is claimed from
 * @param program The executable's object
 * @param input What its standard input reads, read in place, or NULL
 * @param[out] process_out Receives the process
 * @param[out] load_error_out Receives what stopped the load, for
 *        ProcessSpawnLoadFailed
 * @return ProcessSpawnOk, or why there is no process ready. After
 *         ProcessSpawnLoadFailed the process is left current, so that what
 *         stopped the load can be read from it, and the caller reaps it;
 *         after anything else, nothing is left.
 */
process_spawn_error_t process_spawn(const BootObjectCatalog *catalog, PhysAllocator *allocator,
                                    const BootObject *program, const BootObject *input,
                                    Win32Process **process_out, pe_error_t *load_error_out);

/**
 * @brief process_spawn for the object with a name
 *
 * APP.EXE names the application object, as the boot decided it.
 */
process_spawn_error_t process_spawn_boot_object(const BootObjectCatalog *catalog,
                                                PhysAllocator *allocator, const char *name,
                                                const BootObject *input, Win32Process **process_out,
                                                pe_error_t *load_error_out);

#ifdef __cplusplus
}
#endif

#endif /* _PROCESS_SPAWN_H_ */
