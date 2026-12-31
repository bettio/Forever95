/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The task's 16-bit libraries: found as OpenFile finds a file, read through
 * the system, loaded with the same imports as the program (so a library's
 * own libraries come too), entered at LibEntry with KERNEL's registers on a
 * stack of the task's, and ended with WEP at their last FreeLibrary or at
 * the task's end, the last loaded first.
 */

#include "w16_handlers.h"

#include <stddef.h>

#include "dos_calls.h"

#define ERROR_FILE_NOT_FOUND 2U
#define ERROR_NOT_ENOUGH_MEMORY 8U
#define ERROR_BAD_FORMAT 11U
#define ERROR_LIBRARY_REFUSED 20U
#define LOADING_DEPTH 8U
#define WEP_FREE_DLL 0U
#define WEP_SYSTEM_EXIT 1U

static bool same_name(const char *a, uint32_t a_length, const char *b, uint32_t b_length)
{
    if (a_length != b_length) {
        return false;
    }
    for (uint32_t at = 0; at < a_length; at++) {
        char x = a[at] >= 'a' && a[at] <= 'z' ? (char) (a[at] - 'a' + 'A') : a[at];
        char y = b[at] >= 'a' && b[at] <= 'z' ? (char) (b[at] - 'a' + 'A') : b[at];

        if (x != y) {
            return false;
        }
    }

    return true;
}

static uint32_t length_of(const char *text)
{
    uint32_t length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

int32_t w16_library_named(const W16Host *host, const char *name, uint32_t length)
{
    for (uint32_t at = 0; at < host->library_count; at++) {
        const W16Library *library = host->libraries[at];

        if (library->used && same_name(library->name, library->name_length, name, length)) {
            return (int32_t) at;
        }
    }

    return -1;
}

/* Where a path's last part starts, its file's name. */
static uint32_t file_part(const char *path, uint32_t length)
{
    uint32_t base = 0;

    for (uint32_t at = 0; at < length; at++) {
        if (path[at] == '\\' || path[at] == ':') {
            base = at + 1U;
        }
    }

    return base;
}

/* The library whose file has the name @p name, its extension too. */
static int32_t library_filed(const W16Host *host, const char *name, uint32_t length)
{
    for (uint32_t at = 0; at < host->library_count; at++) {
        const W16Library *library = host->libraries[at];
        uint32_t whole = library->used ? length_of(library->path) : 0;
        uint32_t base = file_part(library->path, whole);

        if (library->used && same_name(&library->path[base], whole - base, name, length)) {
            return (int32_t) at;
        }
    }

    return -1;
}

int32_t w16_library_called(const W16Host *host, const char *name, uint32_t length)
{
    int32_t found = w16_library_named(host, name, length);

    return found >= 0 ? found : library_filed(host, name, length);
}

int32_t w16_library_of(const W16Host *host, uint16_t handle)
{
    for (uint32_t at = 0; handle != 0 && at < host->library_count; at++) {
        const W16Library *library = host->libraries[at];

        if (library->used &&
            (library->loaded.module == handle ||
             (library->loaded.dgroup != 0 && (uint16_t) (library->loaded.dgroup - 1U) == handle))) {
            return (int32_t) at;
        }
    }

    return -1;
}

/* Whether @p handle, a handle or a selector, is one of a library's segments. */
static bool is_segment_of(const W16Library *library, uint16_t handle)
{
    for (uint32_t at = 0; at < library->ne.segment_count; at++) {
        if (library->loaded.handles[at] != 0 &&
            (library->loaded.handles[at] | 1U) == (handle | 1U)) {
            return true;
        }
    }

    return false;
}

bool w16_module32(W16Host *host, uint16_t handle, uint32_t *module_out)
{
    w16_module_t system;

    for (uint32_t at = 0; handle != 0 && at < host->library_count; at++) {
        const W16Library *library = host->libraries[at];

        if (library->used && (library->loaded.module == handle || is_segment_of(library, handle))) {
            *module_out = w16_library_instance(library);
            return true;
        }
    }
    if (w16_system_of(host, handle, &system)) {
        *module_out = w16_system_handle(host, system, false);
        return true;
    }
    if (handle == 0 || w16_global_block(host->global, handle) == NULL) {
        return false;
    }
    *module_out = host->module32;

    return true;
}

uint16_t w16_library_instance(const W16Library *library)
{
    return library->loaded.dgroup != 0 ? (uint16_t) (library->loaded.dgroup - 1U)
                                       : library->loaded.module;
}

/*
 * The file's name for a module: its own name with .DLL. A file's name is as
 * the program gives it: Windows 95 looks for one without an extension as it
 * is, and finds no .DLL (run.w16_libnames).
 */
static void file_name(const char *name, uint32_t length, bool imported, char *out, uint32_t size)
{
    bool dotted = !imported;
    uint32_t at = 0;

    for (; at < length && at + 5U < size; at++) {
        out[at] = name[at];
        dotted = dotted || name[at] == '.';
    }
    if (!dotted) {
        out[at++] = '.';
        out[at++] = 'D';
        out[at++] = 'L';
        out[at++] = 'L';
    }
    out[at] = '\0';
}

static void release(W16Host *host, W16Library *library)
{
    if (library->loaded.module != 0 || library->loaded.handles[0] != 0) {
        host->os->library_gone(host->os_context, w16_library_instance(library));
        w16_unload(host->global, &library->ne, &library->loaded);
    }
    if (library->file != NULL) {
        host->os->free_file(host->os_context, library->file);
    }
    library->used = false;
    library->file = NULL;
}

/*
 * A library that is loaded already, by what a program loads: its file's name,
 * wherever that is, or its module's before an extension. Two files of one
 * module's name are two libraries (run.w16_libnames).
 */
static int32_t library_again(const W16Host *host, const char *given)
{
    uint32_t length = length_of(given);
    uint32_t base = file_part(given, length);
    int32_t found = library_filed(host, &given[base], length - base);
    uint32_t stem = 0;

    while (given[base + stem] != '\0' && given[base + stem] != '.') {
        stem++;
    }

    return found >= 0 ? found : w16_library_named(host, &given[base], stem);
}

/* A place for one more library, all zero: one whose library is gone, or a new one. */
static bool place_for(W16Host *host, uint32_t *index_out)
{
    uint32_t at = 0;
    W16Library **grown;

    while (at < host->library_count && host->libraries[at]->used) {
        at++;
    }
    *index_out = at;
    if (at < host->library_count) {
        W16Library **needs = host->libraries[at]->needs;

        for (uint32_t byte = 0; byte < sizeof(**host->libraries); byte++) {
            ((uint8_t *) host->libraries[at])[byte] = 0;
        }
        host->libraries[at]->needs = needs;
        return true;
    }
    grown = host->os->memory(host->os_context, host->libraries, (at + 1U) * sizeof(*grown));
    if (grown == NULL) {
        return false;
    }
    host->libraries = grown;
    grown[at] = host->os->memory(host->os_context, NULL, sizeof(**grown));
    if (grown[at] == NULL) {
        return false;
    }
    host->library_count++;

    return true;
}

int32_t w16_library_imported(const W16Host *host, const char *name, uint32_t length)
{
    char given[W16_LIBRARY_PATH_SIZE];
    int32_t found = w16_library_named(host, name, length);

    if (found < 0) {
        file_name(name, length, true, given, sizeof(given));
        found = library_filed(host, given, length_of(given));
    }

    return found;
}

bool w16_is_program(const W16Host *host, const char *name, uint32_t length)
{
    const char *own;
    uint32_t own_length;

    return w16_ne_module_name(host->ne, &own, &own_length) &&
           same_name(name, length, own, own_length);
}

/* The first library that was not found, for the user to be told of (w16host.c). */
static void note_missing(W16Host *host, const char *module, uint32_t length)
{
    static const char ending[] = ".DLL";
    char *name = host->missing_library;
    uint32_t at = 0;

    if (name[0] != '\0' || length + sizeof(ending) > sizeof(host->missing_library)) {
        return;
    }
    for (; at < length; at++) {
        name[at] = module[at];
    }
    for (uint32_t from = 0; from < sizeof(ending); from++) {
        name[at + from] = ending[from];
    }
}

/* The libraries that module @p ne imports from, loaded where they are not yet, into a list of its
 * own; the system's modules are the host's. */
static bool load_needed(W16Host *host, const W16Ne *ne, W16Library ***needs, uint32_t *count,
                        uint16_t *error_out)
{
    W16Library **list =
        host->os->memory(host->os_context, *needs, (ne->module_count + 1U) * sizeof(*list));

    *count = 0;
    *error_out = ERROR_NOT_ENOUGH_MEMORY;
    if (list == NULL) {
        return false;
    }
    *needs = list;
    for (uint16_t number = 1; number <= ne->module_count; number++) {
        const char *name;
        uint32_t length;
        uint32_t index;
        w16_module_t system;
        int32_t found;

        *error_out = ERROR_BAD_FORMAT;
        if (!w16_ne_import_module(ne, number, &name, &length)) {
            return false;
        }
        if (w16_module_named(name, length, &system) || w16_is_program(host, name, length)) {
            continue;
        }
        found = w16_library_imported(host, name, length);
        index = (uint32_t) found;
        if (found < 0 && !w16_library_load(host, name, length, true, &index, error_out)) {
            if (*error_out == ERROR_FILE_NOT_FOUND) {
                note_missing(host, name, length);
            }
            return false;
        }
        list[(*count)++] = host->libraries[index];
    }

    return true;
}

bool w16_program_needs(W16Host *host)
{
    uint16_t error;

    return load_needed(host, host->ne, &host->needs, &host->need_count, &error);
}

bool w16_library_load(W16Host *host, const char *name, uint32_t length, bool imported,
                      uint32_t *index_out, uint16_t *error_out)
{
    char given[W16_LIBRARY_PATH_SIZE];
    W16Library *library;
    int32_t found;

    file_name(name, length, imported, given, sizeof(given));
    found = library_again(host, given);
    if (found >= 0) {
        *index_out = (uint32_t) found;
        return true;
    }
    *error_out = ERROR_NOT_ENOUGH_MEMORY;
    if (host->loading_depth >= LOADING_DEPTH || !place_for(host, index_out)) {
        return false;
    }
    library = host->libraries[*index_out];
    library->used = true;
    w16_search(host, given, library->path, sizeof(library->path));
    *error_out = ERROR_FILE_NOT_FOUND;
    if (!host->os->read_file(host->os_context, library->path, &library->file,
                             &library->file_size)) {
        library->file = NULL;
        library->used = false;
        return false;
    }
    *error_out = ERROR_BAD_FORMAT;
    if (w16_ne_read(library->file, library->file_size, &library->ne) != W16NeOk ||
        (library->ne.flags & W16_NE_LIBRARY) == 0 ||
        !w16_ne_module_name(&library->ne, &library->name, &library->name_length)) {
        release(host, library);
        return false;
    }
    library->order = host->library_order++;
    host->loading_depth++;

    bool loaded =
        w16_load_segments(host->global, &library->ne, &library->loaded) == W16LoadOk &&
        load_needed(host, &library->ne, &library->needs, &library->need_count, error_out) &&
        w16_load_bind(host->global, &library->ne, host->imports, &library->loaded) == W16LoadOk;

    host->loading_depth--;
    if (!loaded) {
        release(host, library);
    }

    return loaded;
}

/* What a walk along libraries does at each; true to stop there. */
typedef bool (*Visit)(W16Library *library);

static W16Library *walk(W16Host *host, W16Library *const *needs, uint32_t count, Visit visit)
{
    for (uint32_t at = 0; at < count; at++) {
        W16Library *library = needs[at];
        W16Library *found;

        if (library->walk == host->library_walk) {
            continue;
        }
        library->walk = host->library_walk;
        found = walk(host, library->needs, library->need_count, visit);
        if (found == NULL && visit(library)) {
            found = library;
        }
        if (found != NULL) {
            return found;
        }
    }

    return NULL;
}

/*
 * Along the libraries that @p library needs, and those that they need, each
 * once and before the one that needs it, then it itself; for NULL the
 * program's. The one where @p visit stopped, else NULL.
 */
static W16Library *along(W16Host *host, W16Library *library, Visit visit)
{
    W16Library *found;

    host->library_walk++;
    if (library == NULL) {
        return walk(host, host->needs, host->need_count, visit);
    }
    library->walk = host->library_walk;
    found = walk(host, library->needs, library->need_count, visit);

    return found == NULL && visit(library) ? library : found;
}

static bool count_in(W16Library *library)
{
    library->usage++;

    return false;
}

static bool count_out(W16Library *library)
{
    library->usage--;

    return false;
}

static bool is_new(W16Library *library)
{
    return !library->started;
}

/* LibEntry on the stack that @p stack names; false when it refused. */
static bool start_library(W16Host *host, W16Library *library, const GuestRegs *stack)
{
    GuestRegs call = *stack;
    const W16Ne *ne = &library->ne;

    library->started = true;
    if (!w16_float_start(host, stack)) {
        return false;
    }
    if (ne->cs == 0 || ne->cs > ne->segment_count) {
        return true;
    }
    call.edi = w16_library_instance(library);
    call.ds = library->loaded.dgroup;
    call.ecx = ne->heap;
    call.es = 0;
    call.esi = 0;
    call.eax = 0;

    return w16_call_far(host, &call, library->loaded.selectors[ne->cs - 1U], ne->ip, NULL, 0) ==
               CpuRunReturned &&
           (call.eax & DOS_OFFSET_MASK) != 0;
}

bool w16_library_begin(W16Host *host, W16Library *library, const GuestRegs *stack)
{
    W16Library *next;

    (void) along(host, library, count_in);
    while ((next = along(host, library, is_new)) != NULL) {
        if (!start_library(host, next, stack)) {
            return false;
        }
    }

    return true;
}

/* WEP(nExitType), when the library has one. */
static void end_library(W16Host *host, W16Library *library, const GuestRegs *stack,
                        uint16_t exit_type)
{
    uint16_t ordinal = w16_ne_ordinal_named(&library->ne, "WEP", 3);
    W16Target target;

    if (library->started && ordinal != 0 &&
        w16_load_entry(&library->ne, &library->loaded, ordinal, &target) && !target.constant) {
        GuestRegs call = *stack;

        (void) w16_call_far(host, &call, target.selector, target.offset, &exit_type, 1);
    }
}

/*
 * The end of the libraries that nobody uses any longer, or of @p all: each
 * one's WEP, the newest first but @p root last, then their memory and their
 * files given back, since a WEP may still call another of them.
 */
static void end_libraries(W16Host *host, const W16Library *root, bool all, const GuestRegs *stack)
{
    const uint32_t ending = ++host->library_ending;

    for (;;) {
        W16Library *last = NULL;

        for (uint32_t at = 0; at < host->library_count; at++) {
            W16Library *library = host->libraries[at];

            if (library->used && library->ended == 0 && (all || library->usage == 0) &&
                (last == NULL || last == root ||
                 (library != root && library->order > last->order))) {
                last = library;
            }
        }
        if (last == NULL) {
            break;
        }
        last->ended = ending;
        end_library(host, last, stack, all ? WEP_SYSTEM_EXIT : WEP_FREE_DLL);
    }
    for (uint32_t at = 0; at < host->library_count; at++) {
        if (host->libraries[at]->used && host->libraries[at]->ended == ending) {
            release(host, host->libraries[at]);
        }
    }
}

/*
 * FreeLibrary: the library and all that it needs count as used once less
 * (run.w16_order).
 */
void w16_library_free(W16Host *host, uint32_t index, const GuestRegs *stack)
{
    W16Library *library = host->libraries[index];

    if (library->used && library->usage != 0) {
        (void) along(host, library, count_out);
        end_libraries(host, library, false, stack);
    }
}

void w16_libraries_end(W16Host *host, const GuestRegs *stack)
{
    end_libraries(host, NULL, true, stack);
}

/* A load that failed: what it had loaded for the library goes again, never started. */
static void drop_unused(W16Host *host)
{
    for (uint32_t at = 0; at < host->library_count; at++) {
        W16Library *library = host->libraries[at];

        if (library->used && library->usage == 0 && !library->started) {
            release(host, library);
        }
    }
}

/*
 * LoadLibrary(lpLibFileName): the library's instance, from 32 up, or the
 * error below 32. What it needs is loaded with it and starts before it, and
 * each call counts for all of them (run.w16_order).
 */
cpu_next_t k16_LoadLibrary(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint32_t length = 0;
    const char *name =
        cpu_string_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, &length);
    uint32_t index = 0;
    uint16_t error = ERROR_FILE_NOT_FOUND;
    w16_module_t system;

    if (name != NULL && w16_system_named(name, length, true, &system)) {
        w16_set_ax(regs, w16_system_handle(host, system, system != W16ModuleWin87em));
        return CpuGoOn;
    }
    if (name == NULL || !w16_library_load(host, name, length, false, &index, &error)) {
        drop_unused(host);
        w16_set_ax(regs, error);
        return CpuGoOn;
    }
    if (!w16_library_begin(host, host->libraries[index], regs)) {
        w16_library_free(host, index, regs);
        w16_set_ax(regs, ERROR_LIBRARY_REFUSED);
        return CpuGoOn;
    }
    w16_set_ax(regs, w16_library_instance(host->libraries[index]));

    return CpuGoOn;
}

/* FreeLibrary(hLibModule). */
cpu_next_t k16_FreeLibrary(W16Host *host, GuestRegs *regs)
{
    int32_t index = w16_library_of(host, w16_arg16(host, regs, 0));

    if (index >= 0) {
        w16_library_free(host, (uint32_t) index, regs);
    }

    return CpuGoOn;
}

/*
 * FreeModule(hModule): FreeLibrary with an answer, not 0 while the library is
 * still in use (run.w16_freemod). A system's module stays.
 */
cpu_next_t k16_FreeModule(W16Host *host, GuestRegs *regs)
{
    int32_t index = w16_library_of(host, w16_arg16(host, regs, 0));

    if (index >= 0) {
        w16_library_free(host, (uint32_t) index, regs);
    }
    w16_set_ax(regs, index >= 0 && host->libraries[index]->used ? 1U : 0U);

    return CpuGoOn;
}

/* The number in a name like "#23"; 0 when it is none. */
static uint16_t numbered(const char *name, uint32_t length)
{
    uint32_t number = 0;

    if (length < 2 || name[0] != '#') {
        return 0;
    }
    for (uint32_t at = 1; at < length; at++) {
        if (name[at] < '0' || name[at] > '9' || number > DOS_OFFSET_MASK / 10U) {
            return 0;
        }
        number = number * 10U + (uint32_t) (name[at] - '0');
    }

    return number <= DOS_OFFSET_MASK ? (uint16_t) number : 0U;
}

/*
 * GetProcAddress(hModule, lpProcName): an entry of a system module, of a
 * library or of the task's own module, by name, by a number written "#23" or,
 * with a selector of 0, by ordinal; NULL for none.
 */
cpu_next_t k16_GetProcAddress(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint16_t handle = w16_arg16(host, regs, 4);
    int32_t index = w16_library_of(host, handle);
    const W16Ne *ne = index >= 0 ? &host->libraries[index]->ne : host->ne;
    const W16Loaded *loaded = index >= 0 ? &host->libraries[index]->loaded : host->loaded;
    uint16_t ordinal = (uint16_t) (far & DOS_OFFSET_MASK);
    const char *name = NULL;
    uint32_t length = 0;
    w16_module_t system;
    bool is_system = w16_system_of(host, handle, &system);
    W16Target target = {0};
    bool found;

    if (!is_system && index < 0 && handle != host->module && handle != host->task.hinstance) {
        w16_set_dx_ax(regs, 0);
        return CpuGoOn;
    }
    if ((far >> 16) != 0) {
        name = cpu_string_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, &length);
        ordinal = name != NULL ? numbered(name, length) : 0U;
    }
    if (is_system) {
        const W16Export *entry = name != NULL && ordinal == 0
                                     ? w16_export_named(system, name, length)
                                     : w16_export_at(system, ordinal);

        found = entry != NULL && (entry->flags & W16_EXPORT_CONSTANT) == 0 &&
                w16_system_target(host, system, entry->ordinal, &target.selector, &target.offset);
    } else {
        ordinal = name != NULL && ordinal == 0 ? w16_ne_ordinal_named(ne, name, length) : ordinal;
        found = ordinal != 0 && w16_load_entry(ne, loaded, ordinal, &target) && !target.constant;
    }
    if (!found) {
        w16_set_dx_ax(regs, 0);
        return CpuGoOn;
    }
    w16_set_dx_ax(regs, ((uint32_t) target.selector << 16) | target.offset);

    return CpuGoOn;
}
