/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _MODULES_H_
#define _MODULES_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "format.h"
#include "phys.h"

/*
 * A registry's modules come in chunks its owner gives as a process holds
 * more DLLs at once (a game's plug-in framework holds more than 16), none
 * of them in the kernel's image. A slot is a byte in the registry's lists,
 * so a process holds 256 at most.
 */
#define MODULES_CHUNK 8
#define MODULES_CHUNKS 32
#define MODULES_SLOTS (MODULES_CHUNK * MODULES_CHUNKS)

/* A module's long and short paths: MAX_PATH, as FILE_PATH_MAX is. */
#define MODULES_PATH_SIZE 260

/* Longer than any 8.3 name, and a longer one is simply never found. */
#define MODULES_NAME_SIZE 64

/*
 * What the registry needs from whoever owns memory. Placing an image means
 * validating the file as a DLL, choosing where it goes, mapping it there and
 * relocating it, and making the region map aware of it; taking it away undoes
 * all of that. The registry decides only which DLLs are loaded, and why, so
 * it never learns where memory comes from (ADR-022, ADR-042).
 */
typedef struct
{
    /*
     * The bytes of the DLL file called canonical, which the registry reads and
     * never writes. They outlive every module mapped from them, so a DLL that
     * is freed can be loaded again (ADR-048).
     */
    bool (*source)(void *context, const char *canonical, PhysRange *file_out);
    pe_error_t (*map)(void *context, PhysRange file, PeHeaders *headers, PhysRange *image);
    void (*unmap)(void *context, PhysRange image);
    /*
     * The system DLLs, whose images the kernel maps into every process
     * (ADR-072). False when canonical names none of them. Otherwise *error_out
     * says whether it exports symbol_name, or with a NULL symbol_name the
     * ordinal, and *address_out receives where: PeOk, PeUnknownImport, or
     * PeOrdinalImportUnsupported for an ordinal of a DLL whose ordinals are not
     * Windows 95's (ADR-164).
     */
    bool (*system)(const char *canonical, const char *symbol_name, uint32_t ordinal,
                   uint32_t *address_out, pe_error_t *error_out);
    /*
     * Room for MODULES_CHUNK more modules, zeroed, or NULL when there is none;
     * and that room given back, once the registry is destroyed.
     */
    struct Module *(*chunk)(void *context);
    void (*unchunk)(void *context, struct Module *chunk);
    /*
     * A slot has taken a new module, before its imports are resolved: whoever
     * owns memory learns where it came from (ADR-200). May be NULL.
     */
    void (*made)(void *context, size_t slot, const char *canonical);
    /*
     * A module is about to be unloaded: it has had its detach, and its code
     * and all that it imports are still there. Whoever keeps what it made in
     * the program's name takes that away now (ADR-827). May be NULL.
     */
    void (*leaving)(void *context, uint32_t base);
    void *context;
} ModuleLoader;

typedef struct Module
{
    char name[MODULES_NAME_SIZE];
    PeHeaders headers;
    PeExports exports;
    PhysRange image;
    PhysRange file;
    /* The imports are resolved, so everything this module needs is loaded too. */
    bool ready;
    /*
     * Reached from the program's own import table, directly or through other
     * static imports. Such a module stays loaded until the process ends,
     * whatever FreeLibrary is asked to do (ADR-045).
     */
    bool pinned;
    bool in_use;
    /* DllMain has been sent DLL_PROCESS_ATTACH, or is about to be, and not yet the detach. */
    bool attached;
    /*
     * Loaded as data (LOAD_LIBRARY_AS_DATAFILE): mapped for its resources,
     * with no imports, no DllMain and no name any later load finds.
     */
    bool data;
    uint32_t references;
    /*
     * When it was loaded, counted per registry: of two modules of one name,
     * from two directories, a name answers the one loaded last (Q73NAME again).
     */
    uint32_t sequence;
    /* Registry slots this module holds a reference on through its imports: one an import DLL. */
    uint8_t dependencies[PE_MAX_IMPORT_DLLS];
    size_t dependencies_len;
    /* Per module, because resolving one module's imports loads the next. */
    PeImportSummary imports;
    /* Its slot in the registry. */
    uint8_t slot;
    /* What its owner keeps for it: a drive's hold on its file (ADR-200). */
    void *held;
    /* The file it was loaded from, long and short, or empty for one of the boot's. */
    char path[MODULES_PATH_SIZE];
    char short_path[MODULES_PATH_SIZE];
} Module;

/* Kept in .bss: at 16 modules the registry is far too large for any stack. */
typedef struct
{
    ModuleLoader loader;
    /* The chunks taken so far, each MODULES_CHUNK modules. */
    Module *chunks[MODULES_CHUNKS];
    size_t chunks_len;
    /* Slots of ready modules, each moved to the end when its attach ends. */
    uint8_t order[MODULES_SLOTS];
    size_t order_len;
    /* Whose imports are being resolved: a slot, or MODULES_PROGRAM. */
    int importer;
    /* The module being loaded is loaded as data. */
    bool loading_data;
    /* The next module's sequence. */
    uint32_t sequence;
    uint8_t program_dependencies[PE_MAX_IMPORT_DLLS];
    size_t program_dependencies_len;
    /*
     * The first import to fail, which is the innermost one: a DLL missing from
     * a dependency's dependency is worth naming, and the program's import that
     * led there is not.
     */
    bool failed;
    char failed_dll[MODULES_NAME_SIZE];
    char failed_symbol[PE_MAX_IMPORT_NAME_LENGTH + 1];
} ModuleRegistry;

#define MODULES_PROGRAM (-1)

/**
 * @brief Start with nothing loaded
 *
 * @param registry Registry to reset
 * @param loader How images are placed, copied in
 */
void modules_init(ModuleRegistry *registry, const ModuleLoader *loader);

/** @brief Give the registry's room back; its modules are already gone with their space */
void modules_destroy(ModuleRegistry *registry);

/** @brief The module in a slot below modules_slots(), in use or not */
Module *modules_at(const ModuleRegistry *registry, size_t slot);

/** @brief How many slots the registry has room for now */
size_t modules_slots(const ModuleRegistry *registry);

/**
 * @brief Spell a DLL name the way the registry compares it
 *
 * Any directory is dropped, the rest is upper case, and ".DLL" is added to a
 * name without an extension, which is what LoadLibraryA does with the name it
 * is given (ADR-042).
 *
 * @param name Name as a program or a module command line wrote it
 * @param[out] out Receives the canonical name
 * @return false when the result would not fit, or name is empty
 */
bool modules_canonical_name(const char *name, char out[MODULES_NAME_SIZE]);

/**
 * @brief The pe_resolver_t for every image in the process
 *
 * The system DLLs answer from their synthetic registries, by name, and by
 * ordinal where their ordinals are Windows 95's, which today is KERNEL32's
 * (ADR-164). Any other DLL is loaded on first use, with everything it imports
 * in turn, and then looked up by name or ordinal. context is the
 * ModuleRegistry.
 */
pe_error_t modules_resolve_import(void *context, const char *dll_name, const char *symbol_name,
                                  uint32_t ordinal, uint32_t *address_out);

/**
 * @brief Find a loaded module by name
 *
 * Of two modules of one name, loaded from two directories, the one loaded
 * last answers, and the other again once it is gone (Q73NAME again).
 *
 * @return The module, or NULL when none of that name is loaded
 */
const Module *modules_find(const ModuleRegistry *registry, const char *name);

/**
 * @brief Find a loaded module by its handle, which is its load base
 *
 * @return The module, or NULL when no loaded module starts at base
 */
const Module *modules_find_handle(const ModuleRegistry *registry, uint32_t base);

/**
 * @brief Look up an export of a loaded module
 *
 * @param module A module the registry holds
 * @param symbol_name Name to look for, or NULL to look for ordinal
 * @param ordinal Ordinal to look for when symbol_name is NULL
 * @param[out] address_out Receives the export's address in the loaded image
 * @return PeOk, PeUnknownImport, or PeForwardedExport
 */
pe_error_t modules_export(const Module *module, const char *symbol_name, uint32_t ordinal,
                          uint32_t *address_out);

/**
 * @brief The ready modules in the order their attaches ended
 *
 * Those not attached yet come in the order they became ready, which is after
 * everything they import. The reverse is the order in which to detach.
 *
 * @return The index-th module, or NULL past the end
 */
const Module *modules_in_order(const ModuleRegistry *registry, size_t index);

/*
 * Calls a module's entry point with one DLL_PROCESS_* reason. The registry
 * decides who is called and in what order; how a call into the program's
 * address space is made is the caller's business.
 */
typedef bool (*module_entry_call_t)(const Module *module, uint32_t reason);

/**
 * @brief Attach what the program imports, dependencies first
 *
 * A module with no entry point has nothing to call and counts as attached.
 *
 * @param registry Registry whose modules to attach
 * @param call Makes the DLL_PROCESS_ATTACH call; false is a refusal
 * @return Whether every module accepted; nothing after a refusal is called
 */
bool modules_attach(ModuleRegistry *registry, module_entry_call_t call);

/**
 * @brief Detach every attached module, in the reverse of the attach order
 *
 * Each module is marked detached before it is called, so a detach that ends
 * the process part way through never calls the same module twice.
 */
void modules_detach(ModuleRegistry *registry, module_entry_call_t call);

/**
 * @brief LoadLibraryA's half of the registry
 *
 * The module and everything it imports are loaded if they are not already,
 * then those of them that have not been are attached. A module loaded this
 * way can be freed again.
 *
 * @param registry Registry to load into
 * @param name The name LoadLibraryA was given
 * @param fresh The module itself is loaded again even if one of its name is:
 * a copy of it from another directory is a module of its own (Q73NAME again);
 * its imports still answer by name
 * @param call Makes the attach calls, and the detach calls when one refuses
 * @param[out] handle_out Receives the module's handle, its load base
 * @return PeOk, PeDllInitFailed when a DllMain refused, in which case nothing
 * this load brought in stays loaded, or the loader error that stopped it
 */
pe_error_t modules_load_library(ModuleRegistry *registry, const char *name, bool fresh,
                                module_entry_call_t call, uint32_t *handle_out);

/**
 * @brief Load a DLL or program as data, LoadLibraryExA's LOAD_LIBRARY_AS_DATAFILE
 *
 * Its image is mapped for its resources alone: none of its imports is
 * loaded, no DllMain is called, and no load by name finds it. It is a module
 * of its own however many times it is loaded.
 *
 * @param[out] handle_out Receives its load base
 */
pe_error_t modules_load_data(ModuleRegistry *registry, const char *name, uint32_t *handle_out);

/**
 * @brief One more reference on a loaded module, as a second LoadLibraryA of it takes
 *
 * @return false when no loaded module has that handle
 */
bool modules_retain(ModuleRegistry *registry, uint32_t handle);

/**
 * @brief FreeLibrary's half of the registry
 *
 * Drops one reference. A module that runs out is detached and unloaded, and so
 * is anything it imported that nothing else holds. A module loaded with the
 * program is never unloaded before the process ends (ADR-045).
 *
 * @param call Makes the detach calls
 * @return false when no loaded module has that handle
 */
bool modules_free(ModuleRegistry *registry, uint32_t handle, module_entry_call_t call);

/**
 * @brief Name the innermost import that failed since modules_init
 *
 * @param[out] dll_out Receives the canonical DLL name
 * @param[out] symbol_out Receives the symbol, or "#" and an ordinal
 * @return false when nothing has failed
 */
bool modules_failure(const ModuleRegistry *registry, const char **dll_out, const char **symbol_out);

#ifdef __cplusplus
}
#endif

#endif /* _MODULES_H_ */
