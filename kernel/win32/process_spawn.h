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
#include "classify.h"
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
 * @brief Start a program as process_spawn does, on a console it shows
 *
 * A console program's console is shown, and its standard handles are the
 * console's own: its screen buffer for the two outputs, mirrored to the
 * serial line when @p mirrored, and its input, unless @p input gives the
 * program bytes to read, which then stay its standard input as a redirected
 * file would. Anything else starts as process_spawn starts it.
 */
process_spawn_error_t process_spawn_shown(const BootObjectCatalog *catalog,
                                          PhysAllocator *allocator, const BootObject *program,
                                          const BootObject *input, bool mirrored,
                                          Win32Process **process_out, pe_error_t *load_error_out);

/* The console window the boot carries, which every shown console gets one of (ADR-171). */
#define CONSOLE_VIEW_PROGRAM_NAME "CONSOLE.EXE"

/**
 * @brief Start the view of a console a program just made, from inside its call
 *
 * The boot's CONSOLE.EXE, attached to the console as its viewer; without
 * one, the console has no window (ADR-171).
 *
 * @param shown_as The program's start, whose show state the window takes
 *                 when it gives one, or NULL
 */
void process_spawn_view(struct Console *console, const STARTUPINFOA *shown_as);

#ifdef CONFIG_GUI
/**
 * @brief Give a child just started the window of a console made for it
 *
 * Called by its starter once the child is whole, as AllocConsole starts its
 * view from inside its call (ADR-272).
 */
void process_spawn_child_view(Win32Process *child, const STARTUPINFOA *startup);
#endif

/*
 * A program a drive holds, read whole before its start (ADR-200): its bytes
 * and full path, and where the bytes of the DLLs it needs from drives are,
 * asked for before the catalog.
 */
typedef struct
{
    PhysRange program;
    const char *path;
    bool (*library)(const void *context, const char *canonical, PhysRange *file_out);
    /* The full path, every name long, in capitals, of the DLL read by that name, or NULL. */
    const char *(*path_of)(const void *context, const char *canonical);
    /* The same with every name short, which GetModuleHandleA answers to as well. */
    const char *(*short_of)(const void *context, const char *canonical);
    /* Its hold, which the module takes and keeps until it is unloaded. */
    struct FileObject *(*take_hold)(const void *context, const char *canonical);
    const void *context;
} ProcessDriveFiles;

/* A DOS or 16-bit program a VM host is started for (ADR-269). */
typedef struct
{
    pe_file_kind_t kind;
    /* Its whole file, which the host's arena gets a copy of. */
    PhysRange bytes;
    /* Its full path: the process's own, as Toolhelp and its console show it. */
    const char *path;
    /* Read from a drive, which its LOADED line says, rather than one of the boot's modules. */
    bool on_drive;
} ProcessForeign;

/* What a program asks for when it starts another (CreateProcessA, WinExec). */
typedef struct
{
    /* The executable, found in the boot's catalog, or NULL for one a drive holds. */
    const BootObject *program;
    /* The program a drive holds, or NULL for one of the catalog. */
    const ProcessDriveFiles *drive;
    /* The whole command line as the program gave it, which the child reads back. */
    const char *command_line;
    /* SetErrorMode's mode, which the child starts with (PROVISIONAL). */
    uint32_t error_mode;
    /* The parent's STARTUPINFOA, and the title it named, or NULL. */
    const STARTUPINFOA *startup;
    const char *title;
    /* The child's environment block, its entries and the empty one after. */
    const char *environment;
    uint32_t environment_size;
    /* The parent's table, whose inheritable handles the child gets, or NULL. */
    const ProcessHandles *inherit_from;
    /* CREATE_SUSPENDED: the child's thread waits for a ResumeThread. */
    bool suspended;
    /* CREATE_NEW_CONSOLE or DETACHED_PROCESS, if either was asked for. */
    uint32_t console_flags;
    /* The child's current directory, a full path, or NULL for its parent's. */
    const char *directory;
    /* The program the child, a VM host, is started for, or NULL. */
    const ProcessForeign *foreign;
} ProcessChildRequest;

/**
 * @brief The program a name finds in the boot's catalog
 *
 * APP.EXE, in any case, is the application object; any other name is a
 * module's file name. Until there is a file system (T10), the catalog is the
 * whole of what a program can start (ADR-168).
 *
 * @return The object, or NULL when the name is no module's
 */
const BootObject *process_spawn_find_program(const char *name);

/**
 * @brief Start a program's child, from inside the program's call
 *
 * The child gets its own space, image, DLLs, heap and primary thread, which
 * waits for the scheduler; its thread never becomes the current one. The
 * kernel collects the child once it ends. The caller's space is loaded again
 * whatever happens, and the caller's last error is left alone: the caller
 * sets it from what comes back.
 *
 * @param request What the program asked for
 * @param[out] child_out Receives the child, which already runs
 * @param[out] load_error_out Receives what stopped the load, for
 *        ProcessSpawnLoadFailed; nothing is left of the child then
 * @return ProcessSpawnOk, or why there is no child
 */
/**
 * @brief Whether a program of the boot's modules is one a VM host runs (ADR-269)
 *
 * @param[out] kind_out What the program is
 */
bool process_spawn_foreign_kind(const BootObject *program, pe_file_kind_t *kind_out);

/** @brief A program of the boot's modules' path, as its process shows it */
bool process_spawn_program_path(const BootObject *program, char *out, size_t out_size);

process_spawn_error_t process_spawn_child(const ProcessChildRequest *request,
                                          Win32Process **child_out, pe_error_t *load_error_out);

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
