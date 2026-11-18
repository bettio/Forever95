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

#include "file_object.h"
#include "file_path.h"
#include "modules.h"
#include "phys.h"
#include "process.h"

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
    /* Where it was found. */
    char path[FILE_PATH_MAX];
    /* The module name the loader asks for it by; empty for the program. */
    char canonical[MODULES_NAME_SIZE];
    /* The whole file. */
    PhysRange bytes;
    uint32_t size;
    /* Its open, read and shared for reading, which the child keeps while it runs. */
    FileObject *hold;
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

#ifdef __cplusplus
}
#endif

#endif /* _LOAD_SET_H_ */
