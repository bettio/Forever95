/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "modules.h"

#include "libk.h"

#define DEFAULT_EXTENSION ".DLL"

/* winnt.h's values, which DllMain receives as fdwReason. */
#define DLL_PROCESS_DETACH 0
#define DLL_PROCESS_ATTACH 1

void modules_init(ModuleRegistry *registry, const ModuleLoader *loader)
{
    memset(registry, 0, sizeof(*registry));
    registry->loader = *loader;
    registry->importer = MODULES_PROGRAM;
}

void modules_destroy(ModuleRegistry *registry)
{
    for (size_t i = 0; i < registry->chunks_len; i++) {
        registry->loader.unchunk(registry->loader.context, registry->chunks[i]);
        registry->chunks[i] = NULL;
    }
    registry->chunks_len = 0;
}

Module *modules_at(const ModuleRegistry *registry, size_t slot)
{
    return &registry->chunks[slot / MODULES_CHUNK][slot % MODULES_CHUNK];
}

size_t modules_slots(const ModuleRegistry *registry)
{
    return registry->chunks_len * MODULES_CHUNK;
}

/*
 * The last chunks given back while no module of theirs is in use, so that a
 * process's FreeLibrary returns what its LoadLibraryA took; a slot keeps its
 * number, as only the chunks after every one in use go.
 */
static void give_back_empty(ModuleRegistry *registry)
{
    while (registry->chunks_len > 0) {
        Module *chunk = registry->chunks[registry->chunks_len - 1];

        for (size_t i = 0; i < MODULES_CHUNK; i++) {
            if (chunk[i].in_use) {
                return;
            }
        }
        registry->loader.unchunk(registry->loader.context, chunk);
        registry->chunks[--registry->chunks_len] = NULL;
    }
}

/* A free slot, from a chunk taken now when every one held is in use; -1 when none can be. */
static int free_slot(ModuleRegistry *registry)
{
    for (size_t slot = 0; slot < modules_slots(registry); slot++) {
        if (!modules_at(registry, slot)->in_use) {
            return (int) slot;
        }
    }
    if (registry->chunks_len == MODULES_CHUNKS || registry->loader.chunk == NULL) {
        return -1;
    }

    Module *chunk = registry->loader.chunk(registry->loader.context);

    if (chunk == NULL) {
        return -1;
    }
    registry->chunks[registry->chunks_len++] = chunk;

    return (int) (modules_slots(registry) - MODULES_CHUNK);
}

bool modules_canonical_name(const char *name, char out[MODULES_NAME_SIZE])
{
    const char *file = name;

    for (const char *c = name; *c != '\0'; c++) {
        if (*c == '\\' || *c == '/') {
            file = c + 1;
        }
    }

    size_t length = strlen(file);
    bool has_extension = false;

    for (size_t i = 0; i < length; i++) {
        has_extension = has_extension || file[i] == '.';
    }

    size_t total = length + (has_extension ? 0 : sizeof(DEFAULT_EXTENSION) - 1);

    if (length == 0 || total >= MODULES_NAME_SIZE) {
        return false;
    }

    for (size_t i = 0; i < length; i++) {
        char c = file[i];
        out[i] = (c >= 'a' && c <= 'z') ? (char) (c - 'a' + 'A') : c;
    }

    if (!has_extension) {
        memcpy(&out[length], DEFAULT_EXTENSION, sizeof(DEFAULT_EXTENSION) - 1);
    }

    out[total] = '\0';

    return true;
}

/*
 * A module's image is read where the program sees it, which works because the
 * program's directory is loaded whenever a module is loaded or looked up
 * (ADR-054).
 */
static void *image_of(const Module *module)
{
    return (void *) (uintptr_t) module->image.base;
}

/* The module of that name loaded last: two can come from two directories (Q73NAME again). */
static int find_loaded(const ModuleRegistry *registry, const char *canonical)
{
    int found = -1;

    for (int slot = 0; slot < (int) modules_slots(registry); slot++) {
        const Module *module = modules_at(registry, (size_t) slot);

        if (module->in_use && !module->data && strcmp(module->name, canonical) == 0 &&
            (found < 0 || module->sequence > modules_at(registry, (size_t) found)->sequence)) {
            found = slot;
        }
    }

    return found;
}

static void record_failure(ModuleRegistry *registry, const char *dll_name, const char *symbol_name,
                           uint32_t ordinal)
{
    if (registry->failed) {
        return;
    }

    registry->failed = true;

    size_t dll_length = strlen(dll_name);
    if (dll_length >= sizeof(registry->failed_dll)) {
        dll_length = sizeof(registry->failed_dll) - 1;
    }
    memcpy(registry->failed_dll, dll_name, dll_length);
    registry->failed_dll[dll_length] = '\0';

    if (symbol_name == NULL) {
        registry->failed_symbol[0] = '#';
        libk_u32_to_dec(ordinal, &registry->failed_symbol[1]);
        return;
    }

    size_t symbol_length = strlen(symbol_name);
    if (symbol_length >= sizeof(registry->failed_symbol)) {
        symbol_length = sizeof(registry->failed_symbol) - 1;
    }
    memcpy(registry->failed_symbol, symbol_name, symbol_length);
    registry->failed_symbol[symbol_length] = '\0';
}

static void remove_from_order(ModuleRegistry *registry, int slot)
{
    size_t kept = 0;

    for (size_t i = 0; i < registry->order_len; i++) {
        if (registry->order[i] != slot) {
            registry->order[kept++] = registry->order[i];
        }
    }

    registry->order_len = kept;
}

/*
 * Drops one reference. A pinned module ignores it, and a module that reaches
 * zero is detached, drops the references its own imports took, then goes:
 * its DllMain hears about it, and its windows are told, while everything it
 * imports is still there.
 */
static void release(ModuleRegistry *registry, int slot, module_entry_call_t detach)
{
    Module *module = modules_at(registry, (size_t) slot);

    if (module->pinned || module->references == 0) {
        return;
    }

    module->references--;

    if (module->references != 0) {
        return;
    }

    if (module->attached) {
        module->attached = false;

        if (detach != NULL && !module->data && module->headers.address_of_entry_point != 0) {
            detach(module, DLL_PROCESS_DETACH);
        }
    }
    if (detach != NULL && !module->data && registry->loader.leaving != NULL) {
        registry->loader.leaving(registry->loader.context, module->image.base);
    }

    for (size_t i = 0; i < module->dependencies_len; i++) {
        release(registry, module->dependencies[i], detach);
    }

    registry->loader.unmap(registry->loader.context, module->image);
    remove_from_order(registry, slot);
    memset(module, 0, sizeof(*module));
    give_back_empty(registry);
}

static pe_error_t load(ModuleRegistry *registry, const char *canonical, bool pinned, bool fresh,
                       int *slot_out)
{
    int slot = fresh ? -1 : find_loaded(registry, canonical);

    if (slot >= 0) {
        Module *loaded = modules_at(registry, (size_t) slot);
        loaded->references++;
        loaded->pinned = loaded->pinned || pinned;
        *slot_out = slot;
        return PeOk;
    }

    PhysRange file;

    if (!registry->loader.source(registry->loader.context, canonical, &file)) {
        return PeDllNotFound;
    }

    slot = free_slot(registry);
    if (slot < 0) {
        return PeOutOfMemory;
    }

    Module *module = modules_at(registry, (size_t) slot);

    memset(module, 0, sizeof(*module));
    module->slot = (uint8_t) slot;
    memcpy(module->name, canonical, sizeof(module->name));
    module->file = file;

    pe_error_t error =
        registry->loader.map(registry->loader.context, file, &module->headers, &module->image);

    if (error != PeOk) {
        give_back_empty(registry);
        return error;
    }

    void *image = image_of(module);

    error = pe_exports_read(module->headers.data_directory[IMAGE_DIRECTORY_ENTRY_EXPORT], image,
                            module->image.size, &module->exports);

    if (error != PeOk) {
        registry->loader.unmap(registry->loader.context, module->image);
        give_back_empty(registry);
        return error;
    }

    /*
     * Registered before its imports are resolved, so a module that imports
     * this one back finds it instead of loading it a second time. Its image is
     * mapped by now, so its exports can already be looked up.
     */
    module->in_use = true;
    module->pinned = pinned;
    module->references = 1;
    module->sequence = registry->sequence++;
    if (registry->loader.made != NULL) {
        registry->loader.made(registry->loader.context, (size_t) slot, module->name);
    }

    int importer = registry->importer;
    registry->importer = slot;

    if (registry->loading_data) {
        registry->loading_data = false;
        module->data = true;
        module->attached = true;
        error = PeOk;
    } else {
        error = pe_resolve_imports(&module->headers, image, module->image.size,
                                   modules_resolve_import, registry, &module->imports);
    }

    registry->importer = importer;

    if (error != PeOk) {
        /*
         * A failed import has named itself already; what is left is a fault in
         * this module's own import table, and this module is the one to name.
         */
        record_failure(registry, module->name, "", 0);

        /* Everything this load took is given back, then the module itself. */
        module->pinned = false;
        module->references = 1;
        release(registry, slot, NULL);

        return error;
    }

    module->ready = true;
    registry->order[registry->order_len++] = (uint8_t) slot;

    *slot_out = slot;

    return PeOk;
}

static bool holds(const uint8_t *dependencies, size_t length, int slot)
{
    for (size_t i = 0; i < length; i++) {
        if (dependencies[i] == slot) {
            return true;
        }
    }

    return false;
}

/*
 * Each image takes one reference on each DLL it imports from, however many
 * names it imports, which is what lets FreeLibrary give them back.
 */
static pe_error_t depend_on(ModuleRegistry *registry, const char *canonical, int *slot_out)
{
    bool from_program = registry->importer == MODULES_PROGRAM;
    Module *importer = from_program ? NULL : modules_at(registry, (size_t) registry->importer);
    uint8_t *dependencies = from_program ? registry->program_dependencies : importer->dependencies;
    size_t *length =
        from_program ? &registry->program_dependencies_len : &importer->dependencies_len;

    int slot = find_loaded(registry, canonical);

    if (slot >= 0 && holds(dependencies, *length, slot)) {
        *slot_out = slot;
        return PeOk;
    }

    pe_error_t error = load(registry, canonical, from_program || importer->pinned, false, &slot);

    if (error != PeOk) {
        return error;
    }

    dependencies[(*length)++] = (uint8_t) slot;
    *slot_out = slot;

    return PeOk;
}

pe_error_t modules_resolve_import(void *context, const char *dll_name, const char *symbol_name,
                                  uint32_t ordinal, uint32_t *address_out)
{
    ModuleRegistry *registry = context;
    char canonical[MODULES_NAME_SIZE];
    pe_error_t error;

    if (!modules_canonical_name(dll_name, canonical)) {
        error = PeDllNotFound;
        record_failure(registry, dll_name, symbol_name, ordinal);
        return error;
    }

    if (registry->loader.system(canonical, symbol_name, ordinal, address_out, &error)) {
        if (error != PeOk) {
            record_failure(registry, canonical, symbol_name, ordinal);
        }
        return error;
    }

    int slot;
    error = depend_on(registry, canonical, &slot);

    if (error == PeOk) {
        error =
            modules_export(modules_at(registry, (size_t) slot), symbol_name, ordinal, address_out);
    }

    if (error != PeOk) {
        record_failure(registry, canonical, symbol_name, ordinal);
    }

    return error;
}

const Module *modules_find(const ModuleRegistry *registry, const char *name)
{
    char canonical[MODULES_NAME_SIZE];

    if (!modules_canonical_name(name, canonical)) {
        return NULL;
    }

    int slot = find_loaded(registry, canonical);

    return slot >= 0 ? modules_at(registry, (size_t) slot) : NULL;
}

const Module *modules_find_handle(const ModuleRegistry *registry, uint32_t base)
{
    for (size_t slot = 0; slot < modules_slots(registry); slot++) {
        const Module *module = modules_at(registry, slot);

        if (module->in_use && module->ready && module->image.base == base) {
            return module;
        }
    }

    return NULL;
}

pe_error_t modules_export(const Module *module, const char *symbol_name, uint32_t ordinal,
                          uint32_t *address_out)
{
    const void *image = image_of(module);
    uint32_t rva;
    pe_export_lookup_t found;

    if (symbol_name == NULL) {
        found = pe_exports_find_ordinal(&module->exports, image, ordinal, &rva);
    } else {
        found = pe_exports_find_name(&module->exports, image, symbol_name, &rva);
    }

    switch (found) {
    case PeExportFound:
        *address_out = module->image.base + rva;
        return PeOk;
    case PeExportForwarded:
        return PeForwardedExport;
    case PeExportMissing:
    default:
        return PeUnknownImport;
    }
}

const Module *modules_in_order(const ModuleRegistry *registry, size_t index)
{
    if (index >= registry->order_len) {
        return NULL;
    }

    return modules_at(registry, registry->order[index]);
}

/*
 * Attach one module, what it imports first. Each is marked before its entry
 * point is called, as Windows 95 marks it, so a load made inside a DllMain
 * starts what it needs that has not started yet and never the module whose
 * DllMain is running (Q90LOAD2 nest). A module goes to the end of the order
 * once its call is over, and the detaches run in the reverse of that.
 *
 * The entry point is the program's code, which may free what is being
 * attached here, so each module is held until its turn is over.
 */
static bool attach(ModuleRegistry *registry, int slot, module_entry_call_t call)
{
    Module *module = modules_at(registry, (size_t) slot);
    bool accepted = true;

    if (module->attached) {
        return true;
    }

    module->attached = true;
    module->references++;

    for (size_t i = 0; accepted && i < module->dependencies_len; i++) {
        accepted = attach(registry, module->dependencies[i], call);
    }

    if (!accepted) {
        /* It was never called, so it gets no detach either. */
        module->attached = false;
    } else {
        if (module->headers.address_of_entry_point != 0) {
            accepted = call(module, DLL_PROCESS_ATTACH);
        }
        remove_from_order(registry, slot);
        registry->order[registry->order_len++] = (uint8_t) slot;
    }

    release(registry, slot, call);

    return accepted;
}

bool modules_attach(ModuleRegistry *registry, module_entry_call_t call)
{
    for (size_t i = 0; i < registry->program_dependencies_len; i++) {
        if (!attach(registry, registry->program_dependencies[i], call)) {
            return false;
        }
    }

    return true;
}

void modules_detach(ModuleRegistry *registry, module_entry_call_t call)
{
    for (size_t i = registry->order_len; i > 0; i--) {
        Module *module = modules_at(registry, registry->order[i - 1]);

        if (!module->attached) {
            continue;
        }

        module->attached = false;

        if (module->headers.address_of_entry_point != 0) {
            call(module, DLL_PROCESS_DETACH);
        }
    }
}

pe_error_t modules_load_library(ModuleRegistry *registry, const char *name, bool fresh,
                                module_entry_call_t call, uint32_t *handle_out)
{
    char canonical[MODULES_NAME_SIZE];
    int slot;

    if (!modules_canonical_name(name, canonical)) {
        return PeDllNotFound;
    }

    pe_error_t error = load(registry, canonical, false, fresh, &slot);

    if (error != PeOk) {
        return error;
    }

    Module *module = modules_at(registry, (size_t) slot);

    module->references++;

    bool accepted = attach(registry, slot, call);
    uint32_t base = module->image.base;

    /*
     * Win32 sends the refusing DLL its detach as well before unloading it, and
     * everything this load brought in goes with it. The load's own reference
     * may be gone already, if a DllMain gave it back.
     */
    if (!accepted && module->references > 1) {
        module->references--;
    }
    release(registry, slot, call);

    if (!accepted) {
        return PeDllInitFailed;
    }
    *handle_out = base;

    return PeOk;
}

pe_error_t modules_load_data(ModuleRegistry *registry, const char *name, uint32_t *handle_out)
{
    char canonical[MODULES_NAME_SIZE];
    int slot;

    if (!modules_canonical_name(name, canonical)) {
        return PeDllNotFound;
    }

    registry->loading_data = true;

    pe_error_t error = load(registry, canonical, false, true, &slot);

    registry->loading_data = false;
    if (error != PeOk) {
        return error;
    }
    *handle_out = modules_at(registry, (size_t) slot)->image.base;

    return PeOk;
}

bool modules_retain(ModuleRegistry *registry, uint32_t handle)
{
    Module *module = (Module *) modules_find_handle(registry, handle);

    if (module == NULL) {
        return false;
    }
    module->references++;

    return true;
}

bool modules_free(ModuleRegistry *registry, uint32_t handle, module_entry_call_t call)
{
    const Module *module = modules_find_handle(registry, handle);

    if (module == NULL) {
        return false;
    }

    release(registry, (int) module->slot, call);

    return true;
}

bool modules_failure(const ModuleRegistry *registry, const char **dll_out, const char **symbol_out)
{
    if (!registry->failed) {
        return false;
    }

    *dll_out = registry->failed_dll;
    *symbol_out = registry->failed_symbol;

    return true;
}
