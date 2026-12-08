/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _LOAD_SET_H_
#define _LOAD_SET_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "kernel32.h"

#include "classify.h"
#include "file_object.h"
#include "file_path.h"
#include "modules.h"
#include "phys.h"
#include "process.h"
#include "process_spawn.h"

/*
 * The files a start from a drive needs, read whole before the child's space
 * is made (ADR-200): its program, then every DLL its imports reach that a
 * drive holds. A child's space is loaded while it is built, and a wait would
 * come back in the parent's, so the load itself never waits; and what a drive
 * gave is copied into the child, so a server that restarts later leaves the
 * running program alone.
 */

typedef struct
{
    /* Where it was found, every name long, in capitals: a module's name (Q73NAME). */
    char path[FILE_PATH_MAX];
    /* The same with every name short, which GetModuleHandleA answers to as well. */
    char short_path[FILE_PATH_MAX];
    /* The module name the loader asks for it by; empty for the program. */
    char canonical[MODULES_NAME_SIZE];
    /* The whole file. */
    PhysRange bytes;
    uint32_t size;
    /* Its open, read and shared for reading, which the child keeps while it runs. */
    FileObject *hold;
    /* What the file is to the loader, once read (ADR-269). */
    pe_file_kind_t kind;
} LoadFile;

typedef struct LoadSet
{
    uint32_t count;
    LoadFile files[PROCESS_FILES_KEPT];
    /*
     * Headers read during the walk, kept here rather than on the stack, at
     * whose depth a start is already nested (ADR-200): one for the file
     * whose imports are walked, one for the file a walk reads.
     */
    PeHeaders walked;
    PeHeaders checked;
    /* The frames the set itself lives in, and whose they are. */
    PhysRange storage;
    PhysAllocator *allocator;
    /* The set the thread was reading when this one began: a DllMain's load nests in another. */
    struct LoadSet *outer;
} LoadSet;

/* Where a child's imports are searched for: its own places, not its parent's (Q73LOAD). */
typedef struct
{
    /* The child's program's full path. */
    const char *program;
    /* Its current directory. */
    const char *current;
    /* Its PATH, entries separated by ';', or NULL. */
    const char *path_list;
    /* The modules a load finds without reading: LoadLibraryA's caller's, or NULL for a start. */
    const ModuleRegistry *loaded;
} LoadPlaces;

/**
 * @brief Take an empty set, in frames of its own, named by the current thread
 *
 * The same frames give the caller @p room bytes for what its start keeps,
 * zeroed: never a static or the stack, since a start from a drive waits and
 * another may start meanwhile. A thread ended before load_set_end gives the
 * set and the room back (ThreadWait.load_set).
 *
 * @return ERROR_SUCCESS, or ERROR_NOT_ENOUGH_MEMORY
 */
DWORD load_set_begin(LoadSet **set_out, uint32_t room, void **room_out);

/**
 * @brief Read the program a full path names, held, as the set's first file
 *
 * @return ERROR_SUCCESS; the server's error; ERROR_BAD_EXE_FORMAT for a file
 *         that is no program (Q54PROC rev, 193)
 */
DWORD load_set_program(LoadSet *set, const char *full);

/**
 * @brief Read a file whole as the set's next file, unchecked
 *
 * For a reader of a program's resources (ExtractIconA), which checks the
 * bytes itself; its hold goes with the set, no child taking it.
 */
DWORD load_set_file(LoadSet *set, const char *full);

/**
 * @brief Read every DLL the set's files import that a drive holds, searched for in @p places
 *
 * A system DLL is never looked for, nor one already in the set; one no drive
 * holds is left to the boot's catalog.
 *
 * @return ERROR_SUCCESS, or the error that stopped a DLL found from being read
 */
DWORD load_set_imports(LoadSet *set, const LoadPlaces *places);

/**
 * @brief The bytes of the DLL the loader asks for by its canonical name, if the set has it
 */
bool load_set_find(const LoadSet *set, const char *canonical, PhysRange *bytes_out);

/**
 * @brief Read a DLL a full path names, held, as the set's first file, called @p canonical
 *
 * LoadLibraryA's file; its imports follow with load_set_imports.
 */
DWORD load_set_library(LoadSet *set, const char *full, const char *canonical);

/**
 * @brief The full path of the DLL the set read by a canonical name, or NULL
 */
const char *load_set_path_of(const LoadSet *set, const char *canonical);

/**
 * @brief The same path with every name short, or NULL
 */
const char *load_set_short_path_of(const LoadSet *set, const char *canonical);

/**
 * @brief Take the hold of the DLL the set read by a canonical name, for its module to keep
 */
FileObject *load_set_take_hold(LoadSet *set, const char *canonical);

/**
 * @brief Hand the files' holds to the child they were read for, which keeps them while it runs
 *
 * Called the moment the child is made, before anything can run.
 */
void load_set_give(LoadSet *set, Win32Process *keeper);

/**
 * @brief Give the set back: the holds no child took, closed, and every frame, its room's too
 */
void load_set_end(LoadSet *set);

/**
 * @brief The bytes of a program's file a drive holds, read whole before a gateway is entered
 *
 * For ExtractIconA, whose resource reading may not wait (ADR-200): the name
 * is found as WinExec finds one, and the bytes stay until load_set_end gives
 * @p set_out back. NULL, with no set, when no drive holds it.
 */
const uint8_t *k32_program_file(const char *name, LoadSet **set_out, uint32_t *size_out);

/**
 * @brief A file, not a directory, on a drive a server offers
 */
bool k32_file_on_drive(const char *full);

/**
 * @brief What a load from @p set tells the spawn and the module registry
 */
void k32_drive_files_of(LoadSet *set, PhysRange program, const char *path,
                        ProcessDriveFiles *drive_out);

#ifdef __cplusplus
}
#endif

#endif /* _LOAD_SET_H_ */
