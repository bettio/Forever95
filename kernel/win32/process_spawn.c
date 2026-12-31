/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "process_spawn.h"

#include "serial.h"

#include "app_load.h"
#include "boot_info.h"
#include "console.h"
#include "execution_context.h"
#include "handle_table.h"
#include "libk.h"
#include "modules.h"
#include "panic.h"
#include "phys.h"
#include "physmap.h"
#include "process_env.h"
#include "system_dlls.h"
#include "thread.h"
#include "vm_host.h"

#ifdef CONFIG_GUI
#include "user32.h"
#endif

/*
 * Where the DLL files are: the boot's catalog, the same for every process.
 * Each process's registry calls back with the process as its context, since
 * a DLL is mapped into the process that loads it.
 */
static const BootObjectCatalog *library_catalog;

/* The files a drive gave for the load the current thread makes (ADR-200), or NULL. */
static const ProcessDriveFiles *drive_files(void)
{
    Thread *thread = thread_current();

    return thread != NULL ? thread->wait.drive_files : NULL;
}

/*
 * Every boot object other than the program and its input is a DLL file,
 * called by its module's file name (ADR-042, ADR-048).
 */
static bool find_library(void *context, const char *canonical, PhysRange *file_out)
{
    const BootObjectCatalog *catalog = library_catalog;

    (void) context;

    /* A DLL a drive holds wins over the catalog's (ADR-200). */
    const ProcessDriveFiles *drive = drive_files();

    if (drive != NULL && drive->library(drive->context, canonical, file_out)) {
        return true;
    }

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

    char builtin[BOOT_MODULE_NAME_SIZE];
    char library[MODULES_NAME_SIZE];

    if (catalog->has_builtin &&
        boot_object_file_name(&catalog->builtin, builtin, sizeof(builtin)) &&
        modules_canonical_name(builtin, library) && strcmp(library, canonical) == 0) {
        *file_out = catalog->builtin.bytes;
        return true;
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

/* The slot's file goes with it: FreeLibrary's last release closes a DLL's file (Q73NAME use). */
static void unmap_library(void *context, PhysRange image)
{
    ModuleRegistry *registry = process_modules_of(context);

    for (size_t slot = 0; slot < modules_slots(registry); slot++) {
        if (modules_at(registry, slot)->in_use &&
            modules_at(registry, slot)->image.base == image.base) {
            process_drop_module_file(context, slot);
            process_set_module_path(context, slot, NULL, NULL);
        }
    }
    app_unmap_library(process_address_space_of(context), image);
}

/* What a DLL has in the window system goes before its code does. */
static void library_leaving(void *context, uint32_t base)
{
    (void) context;
#ifdef CONFIG_GUI
    user32_release_module(base);
#else
    (void) base;
#endif
}

/* A chunk of a process's module records, in frames of its own: none in the kernel's image. */
static uint32_t chunk_bytes(void)
{
    return (MODULES_CHUNK * (uint32_t) sizeof(Module) + PHYS_FRAME_SIZE - 1U) &
           ~(PHYS_FRAME_SIZE - 1U);
}

static Module *module_chunk(void *context)
{
    PhysRange range;

    if (phys_allocate_aligned_range(process_address_space_of(context)->allocator, chunk_bytes(),
                                    PHYS_FRAME_SIZE, &range) != PhysOk) {
        return NULL;
    }
    memset(phys_to_virt(range.base), 0, range.size);

    return phys_to_virt(range.base);
}

static void module_room(void *context, Module *chunk)
{
    PhysRange range = {virt_to_phys_kernel_direct(chunk), chunk_bytes()};

    (void) phys_release_range(process_address_space_of(context)->allocator, range);
}

/*
 * The kernel log, which init's console shows, names each program and DLL
 * placed from a drive's file (ADR-200), as MODULE_NAME names the boot's.
 */
static void loaded(const char *path)
{
    serial_write("LOADED: ");
    serial_write_line(path);
}

/*
 * A new module takes the path and the hold of the file a drive gave for it, if
 * one did. The drive's bytes are given back after the load, a start's or a
 * LoadLibraryA's, so the module keeps no range of them: its mapped copy is all
 * it runs from (ADR-200).
 */
static void module_made(void *context, size_t slot, const char *canonical)
{
    const ProcessDriveFiles *drive = drive_files();
    const char *path = drive != NULL ? drive->path_of(drive->context, canonical) : NULL;
    Module *module = modules_at(process_modules_of(context), slot);

    process_set_module_path(context, slot, path,
                            path != NULL ? drive->short_of(drive->context, canonical) : NULL);
    if (path != NULL) {
        loaded(path);
        process_keep_module_file(context, slot, drive->take_hold(drive->context, canonical));
        module->file.base = 0;
        module->file.size = 0;
    } else {
        process_drop_module_file(context, slot);
    }
}

/*
 * A system DLL's import by ordinal binds by Windows 95's own numbers, which
 * every system DLL here carries (ADR-164); an ordinal Windows 95 has and
 * nothing here answers is unknown, as a name is.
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

/* Where the boot's modules are, as their processes show their paths. */
#define CATALOG_DIRECTORY "C:\\"

/*
 * The host for a program of the boot's modules that a VM host runs, and what
 * it is; NULL for any other, or with no host there (ADR-269). The boot's own
 * program is named APP.EXE whatever its file was called, so one with no MZ
 * counts as a .COM, but only where a DOS host could run it (PROVISIONAL).
 */
static const BootObject *host_of(const BootObjectCatalog *catalog, const BootObject *program,
                                 pe_file_kind_t *kind_out)
{
    char name[BOOT_MODULE_NAME_SIZE];

    if (catalog == NULL || !image_name(program, name, sizeof(name))) {
        return NULL;
    }

    pe_file_kind_t kind = pe_classify(boot_object_data(program), program->bytes.size, name);

    if (kind == PeFileOther && (program->flags & BOOT_OBJECT_APPLICATION) != 0) {
        kind = PeFileCom;
    }

    const char *host_name = vm_host_name(kind);
    const BootObject *host = host_name != NULL ? boot_objects_find(catalog, host_name) : NULL;

    if (host != NULL) {
        *kind_out = kind;
    }

    return host;
}

bool process_spawn_foreign_kind(const BootObject *program, pe_file_kind_t *kind_out)
{
    char name[BOOT_MODULE_NAME_SIZE];

    if (!image_name(program, name, sizeof(name))) {
        return false;
    }
    *kind_out = pe_classify(boot_object_data(program), program->bytes.size, name);

    return vm_host_name(*kind_out) != NULL;
}

bool process_spawn_program_path(const BootObject *program, char *out, size_t out_size)
{
    char name[BOOT_MODULE_NAME_SIZE];
    size_t length;

    if (!image_name(program, name, sizeof(name))) {
        return false;
    }
    length = strlen(name);
    if (sizeof(CATALOG_DIRECTORY) + length > out_size) {
        return false;
    }
    memcpy(out, CATALOG_DIRECTORY, sizeof(CATALOG_DIRECTORY) - 1U);
    memcpy(out + sizeof(CATALOG_DIRECTORY) - 1U, name, length + 1U);

    return true;
}

/* A program from a drive goes by its file's name, with no module arguments. */
static bool drive_name(const char *path, char *name, size_t name_size)
{
    const char *file = path;

    for (const char *c = path; *c != '\0'; c++) {
        if (*c == '\\') {
            file = c + 1;
        }
    }

    size_t length = strlen(file);

    if (length == 0 || length >= name_size) {
        return false;
    }
    memcpy(name, file, length + 1);

    return true;
}

static process_spawn_error_t spawn_empty(const BootObjectCatalog *catalog, PhysAllocator *allocator,
                                         const BootObject *program, const char *drive_path,
                                         const char *command_line, Win32Process **process_out)
{
    char name[BOOT_MODULE_NAME_SIZE];
    char arguments[BOOT_MODULE_NAME_SIZE];

    if (program == NULL) {
        arguments[0] = '\0';
        if (drive_path == NULL || !drive_name(drive_path, name, sizeof(name))) {
            return ProcessSpawnBadName;
        }
    } else if (!image_name(program, name, sizeof(name)) ||
               !boot_object_arguments(program, arguments, sizeof(arguments))) {
        return ProcessSpawnBadName;
    }

    switch (process_create(allocator, name, arguments, command_line, process_out)) {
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

    const ModuleLoader loader = {find_library,   map_library,     unmap_library,
                                 resolve_system, module_chunk,    module_room,
                                 module_made,    library_leaving, *process_out};

    modules_init(process_modules_of(*process_out), &loader);

    return ProcessSpawnOk;
}

process_spawn_error_t process_spawn_empty(const BootObjectCatalog *catalog,
                                          PhysAllocator *allocator, const BootObject *program,
                                          Win32Process **process_out)
{
    return spawn_empty(catalog, allocator, program, NULL, NULL, process_out);
}

static pe_error_t load_bytes(Win32Process *process, PhysRange bytes)
{
    pe_error_t error =
        app_load_image(process_address_space_of(process), bytes, modules_resolve_import,
                       process_modules_of(process), process_loaded_image_of(process),
                       process_import_summary_of(process));

    if (error == PeOk) {
        process_set_image(process, process_loaded_image_of(process)->image);
    }

    return error;
}

pe_error_t process_load_executable(Win32Process *process, const BootObject *program)
{
    return load_bytes(process, program->bytes);
}

/*
 * A drive's bytes are given back once the child is made: its image keeps no
 * range of them, the copy in its space being all it runs from, and its
 * modules forgot theirs as they were made (ADR-200).
 */
static void forget_drive_source(Win32Process *child)
{
    process_loaded_image_of(child)->file.base = 0;
    process_loaded_image_of(child)->file.size = 0;
}

/*
 * A console program gets a console as it starts: its parent's when the
 * parent has one, which the two then share (Q54PROC's children wrote where
 * TSTRUN's did), or else one of its own, titled after it (ADR-170). A child
 * asked for with CREATE_NEW_CONSOLE gets one of its own too, and one asked
 * for with DETACHED_PROCESS none (PROVISIONAL: both are NT's rules).
 */
static bool give_console(Win32Process *process, const Win32Process *parent, uint32_t console_flags)
{
    if (process_loaded_image_of(process)->headers.subsystem != IMAGE_SUBSYSTEM_WINDOWS_CUI ||
        (console_flags & DETACHED_PROCESS) != 0) {
        return true;
    }

    Console *console = parent != NULL && (console_flags & CREATE_NEW_CONSOLE) == 0
                           ? process_console_of(parent)
                           : NULL;

    if (console == NULL) {
        char title[CONSOLE_TITLE_SIZE];

        console_title_of_program(process_env_module_path(process_env_of(process)), title);
        console = console_create(process_id(process), title);
    }
    if (console == NULL) {
        return false;
    }
    process_join_console(process, console);

    return true;
}

/*
 * A process the controller builds from the boot. Its thread is made the
 * current one, as the controller's own program's is; a process built to run
 * beside that one gets a thread that just waits for the scheduler.
 */
static process_spawn_error_t spawn_boot(const BootObjectCatalog *catalog, PhysAllocator *allocator,
                                        const BootObject *program, const BootObject *input,
                                        bool beside, Win32Process **process_out,
                                        pe_error_t *load_error_out)
{
    Win32Process *process;
    pe_file_kind_t kind = PeFileOther;
    /*
     * A DOS or 16-bit program is named and started as itself, its arguments
     * with it, and runs its host's image, which finds the program in its arena.
     */
    const BootObject *host = host_of(catalog, program, &kind);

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
    *load_error_out = process_load_executable(process, host != NULL ? host : program);
    if (*load_error_out != PeOk) {
        *process_out = process;
        return ProcessSpawnLoadFailed;
    }
    if (host != NULL && !vm_host_give_program(process_address_space_of(process), program->bytes,
                                              kind, process_vm_host_program(process))) {
        process_reap(process);
        return ProcessSpawnNoMemory;
    }

    thread_error_t (*create_thread)(Win32Process *) =
        beside ? process_create_child_thread : process_create_primary_thread;

    /*
     * Windows 95 places the heap after the image and its static DLLs and
     * before the stack (Q17HEAP): D13RELO's moved DLL keeps its address.
     */
    if (!give_console(process, NULL, 0) || !process_heap_create(process) ||
        create_thread(process) != ThreadOk) {
        process_reap(process);
        return ProcessSpawnNoMemory;
    }

    *process_out = process;

    return ProcessSpawnOk;
}

process_spawn_error_t process_spawn(const BootObjectCatalog *catalog, PhysAllocator *allocator,
                                    const BootObject *program, const BootObject *input,
                                    Win32Process **process_out, pe_error_t *load_error_out)
{
    return spawn_boot(catalog, allocator, program, input, false, process_out, load_error_out);
}

/* A new handle of one of the console's kinds in the slot @p selector names, if it fits. */
static void give_console_handle(ProcessHandles *handles, uint32_t selector, Console *console,
                                bool input)
{
    uint32_t handle = input ? handle_table_add(handles, Win32HandleConsoleInput, console)
                            : handle_table_add(handles, Win32HandleConsoleOutput, console->active);

    if (handle == WIN32_HANDLE_NONE) {
        return;
    }
    if (input) {
        console_hold(console);
    } else {
        console_buffer_hold(console->active);
    }
    handle_table_give_std_handle(handles, selector, handle);
}

/*
 * The controller starts the view after the program, so that the program is
 * the one the run is about: it keeps its pid, its thread stays the current
 * one, and its space is loaded again. A view that cannot start leaves the
 * console without a window, and nothing else changes.
 */
static void start_view_boot(const BootObjectCatalog *catalog, PhysAllocator *allocator,
                            Win32Process *process, Console *console)
{
    const BootObject *program = boot_objects_find(catalog, CONSOLE_VIEW_PROGRAM_NAME);
    Win32Process *view;
    pe_error_t load_error = PeOk;

    if (program == NULL) {
        return;
    }

    process_spawn_error_t error =
        spawn_boot(catalog, allocator, program, NULL, true, &view, &load_error);

    if (error == ProcessSpawnLoadFailed) {
        process_reap(view);
    }
    if (error == ProcessSpawnOk) {
        process_view_console(view, console);
        process_set_program_made(view);
        process_queue(view);
    }
    execution_context_load_space(process);
}

void process_spawn_view(Console *console, const STARTUPINFOA *shown_as)
{
    const BootObject *program = process_spawn_find_program(CONSOLE_VIEW_PROGRAM_NAME);
    static STARTUPINFOA startup;
    char command_line[] = CONSOLE_VIEW_PROGRAM_NAME;
    Win32Process *view;
    pe_error_t load_error = PeOk;

    if (program == NULL) {
        return;
    }
    memset(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (shown_as != NULL && (shown_as->dwFlags & STARTF_USESHOWWINDOW) != 0) {
        startup.dwFlags = STARTF_USESHOWWINDOW;
        startup.wShowWindow = shown_as->wShowWindow;
    }

    /* It takes nothing of the program's: no handles, environment or error mode. */
    ProcessChildRequest request;

    memset(&request, 0, sizeof(request));
    request.program = program;
    request.command_line = command_line;
    request.startup = &startup;

    if (process_spawn_child(&request, &view, &load_error) == ProcessSpawnOk) {
        process_view_console(view, console);
    }
}

process_spawn_error_t process_spawn_shown(const BootObjectCatalog *catalog,
                                          PhysAllocator *allocator, const BootObject *program,
                                          const BootObject *input, bool mirrored,
                                          Win32Process **process_out, pe_error_t *load_error_out)
{
    process_spawn_error_t error =
        process_spawn(catalog, allocator, program, input, process_out, load_error_out);

    if (error != ProcessSpawnOk) {
        return error;
    }

    Console *console = process_console_of(*process_out);

    if (console == NULL) {
        return ProcessSpawnOk;
    }

    ProcessHandles *handles = process_handles_of(*process_out);

    console_show(console, mirrored);
    if (input == NULL) {
        give_console_handle(handles, STD_INPUT_HANDLE, console, true);
    }
    give_console_handle(handles, STD_OUTPUT_HANDLE, console, false);
    give_console_handle(handles, STD_ERROR_HANDLE, console, false);
    start_view_boot(catalog, allocator, *process_out, console);

    return ProcessSpawnOk;
}

const BootObject *process_spawn_find_program(const char *name)
{
    if (library_catalog == NULL) {
        return NULL;
    }

    return libk_strcasecmp(name, BOOT_APPLICATION_MODULE_NAME) == 0
               ? boot_objects_application(library_catalog)
               : boot_objects_find(library_catalog, name);
}

/*
 * The standard handles a parent hands over, where they name something the
 * child holds; any other stays the child's own (PROVISIONAL: a value naming
 * nothing in the child was not measured). A parent's own standard handles
 * are the same values in every table, so they always do.
 */
static void give_std_handles(ProcessHandles *handles, const STARTUPINFOA *startup)
{
    static const uint32_t selectors[] = {STD_INPUT_HANDLE, STD_OUTPUT_HANDLE, STD_ERROR_HANDLE};
    const DWORD values[] = {startup->hStdInput, startup->hStdOutput, startup->hStdError};

    if ((startup->dwFlags & STARTF_USESTDHANDLES) == 0) {
        return;
    }
    for (size_t i = 0; i < sizeof(selectors) / sizeof(selectors[0]); i++) {
        if (handle_table_find(handles, values[i]) != NULL) {
            handle_table_set_std_handle(handles, selectors[i], values[i]);
        }
    }
}

#ifdef CONFIG_GUI
/*
 * A console made for a child is shown as AllocConsole's is, where a window
 * can be made for it: its standard handles become the console's unless its
 * starter gave them, and what it writes is mirrored when they did. Its
 * window is started once the child is whole (ADR-272); a boot without
 * CONSOLE.EXE leaves every child's console hidden, its handles its own.
 */
static void show_own_console(Win32Process *child, const STARTUPINFOA *startup)
{
    Console *console = process_console_of(child);

    if (console == NULL || console->owner_pid != process_id(child) ||
        process_spawn_find_program(CONSOLE_VIEW_PROGRAM_NAME) == NULL) {
        return;
    }

    bool took = (startup->dwFlags & STARTF_USESTDHANDLES) == 0;

    if (took) {
        ProcessHandles *handles = process_handles_of(child);

        give_console_handle(handles, STD_INPUT_HANDLE, console, true);
        give_console_handle(handles, STD_OUTPUT_HANDLE, console, false);
        give_console_handle(handles, STD_ERROR_HANDLE, console, false);
    }
    console_show(console, took);
}

void process_spawn_child_view(Win32Process *child, const STARTUPINFOA *startup)
{
    Console *console = process_console_of(child);

    if (console != NULL && console->shown && console->view_pid == 0 &&
        console->owner_pid == process_id(child)) {
        process_spawn_view(console, startup);
    }
}
#endif

/*
 * The child's space is loaded from its creation on, so the caller's last
 * error, which goes through the thread block at the same address in every
 * space, must not be written in here; the caller's space is loaded again on
 * the one way out.
 */
static process_spawn_error_t build_child(const ProcessChildRequest *request,
                                         const Win32Process *parent, PhysAllocator *allocator,
                                         Win32Process **child_out, pe_error_t *load_error_out)
{
    Win32Process *child;
    const ProcessDriveFiles *drive = request->drive;
    process_spawn_error_t error =
        spawn_empty(library_catalog, allocator, request->program,
                    drive != NULL ? drive->path : NULL, request->command_line, &child);

    if (error != ProcessSpawnOk) {
        return error;
    }

    process_env_give_start(process_env_of(child), request->startup, request->title,
                           request->environment, request->environment_size);
    if (request->inherit_from != NULL) {
        handle_table_inherit(process_handles_of(child), request->inherit_from);
    }
    give_std_handles(process_handles_of(child), request->startup);

    Thread *thread = thread_current();
    const void *outer = thread->wait.drive_files;

    thread->wait.drive_files = drive;
    *load_error_out = load_bytes(child, drive != NULL ? drive->program : request->program->bytes);
    thread->wait.drive_files = outer;
    if (*load_error_out != PeOk) {
        process_reap(child);
        return ProcessSpawnLoadFailed;
    }
    if (drive != NULL) {
        loaded(drive->path);
        forget_drive_source(child);
        process_env_set_image_path(process_env_of(child), drive->path);
    }
    /*
     * A host shows its program's path, as Windows 95 shows a 16-bit task's,
     * and its console is titled after it (PROVISIONAL: Windows 95 shows a DOS
     * program as WINOA386.MOD).
     */
    if (request->foreign != NULL) {
        if (request->foreign->on_drive) {
            loaded(request->foreign->path);
        }
        process_env_set_image_path(process_env_of(child), request->foreign->path);
        if (!vm_host_give_program(process_address_space_of(child), request->foreign->bytes,
                                  request->foreign->kind, process_vm_host_program(child))) {
            process_reap(child);
            return ProcessSpawnNoMemory;
        }
        if (request->foreign->kind == PeFileNe) {
            process_set_made_for(child, pe_ne_made_for(phys_to_virt(request->foreign->bytes.base),
                                                       request->foreign->bytes.size));
        }
    }

    if (!give_console(child, parent, request->console_flags) || !process_heap_create(child) ||
        process_create_child_thread(child) != ThreadOk) {
        process_reap(child);
        return ProcessSpawnNoMemory;
    }
#ifdef CONFIG_GUI
    show_own_console(child, request->startup);
#endif

    process_set_program_made(child);
    process_set_parent(child, parent);
    process_set_error_mode_of(child, request->error_mode);
    process_start_in_directories(child,
                                 request->directory != NULL ? request->directory
                                                            : process_current_directory_of(parent),
                                 process_current_directory_of(parent));
    process_inherit_ctrl_c(child, parent);
    if (request->suspended) {
        process_queue_held(child);
    } else {
        process_queue(child);
    }
    *child_out = child;

    return ProcessSpawnOk;
}

process_spawn_error_t process_spawn_child(const ProcessChildRequest *request,
                                          Win32Process **child_out, pe_error_t *load_error_out)
{
    Win32Process *caller = process_current();

    if (caller == NULL || library_catalog == NULL) {
        return ProcessSpawnNotFound;
    }

    process_spawn_error_t error =
        build_child(request, caller, process_address_space()->allocator, child_out, load_error_out);

    execution_context_load_space(caller);
    if (execution_context_loaded() != caller) {
        panic("a spawn left its caller's space unloaded");
    }

    return error;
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
