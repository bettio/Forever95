/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "system_dlls.h"

#include "advapi32_registry.h"
#include "frames.h"
#include "k32_image.h"
#include "libk.h"
#include "physmap.h"
#include "syscall.h"
#include "user_startup.h"

#ifdef CONFIG_GUI
#include "comdlg32_registry.h"
#include "gdi32_registry.h"
#include "shell32_registry.h"
#include "user32_registry.h"
#endif

extern const uint8_t user_startup_code[];
extern const uint8_t user_startup_code_end[];

#ifdef CONFIG_GUI
extern const uint8_t user32_code[];
extern const uint8_t user32_code_end[];
#endif

typedef enum
{
    SystemDllKernel32,
#ifdef CONFIG_GUI
    SystemDllUser32,
    SystemDllGdi32,
    SystemDllShell32,
    SystemDllComdlg32,
#endif
    SystemDllAdvapi32,
    SystemDllCount
} system_dll_index_t;

static SysDllImage dlls[SystemDllCount];
static uint32_t sizes[SystemDllCount];
static bool described;

/* Built once at boot, one DLL at a time; too large for the kernel stack. */
static uint8_t staging[SYSDLL_IMAGE_MAX_SIZE];

static void describe(void)
{
    if (described) {
        return;
    }

    dlls[SystemDllKernel32] = k32_image_describe(
        user_startup_code, (uint32_t) (user_startup_code_end - user_startup_code));

#ifdef CONFIG_GUI
    dlls[SystemDllUser32] = (SysDllImage) {
        .export_name = "USER32.dll",
        .base = USER32_IMAGE_BASE,
        .first_id = SYSCALL_NAMESPACE_SIZE,
        .count = user32_registry_count(),
        .name = user32_registry_name,
        .arg_bytes = user32_registry_arg_bytes,
        .user_entry = user32_registry_user_entry,
        .user_code = user32_code,
        .user_code_size = (uint32_t) (user32_code_end - user32_code),
    };
    dlls[SystemDllGdi32] = (SysDllImage) {
        .export_name = "GDI32.dll",
        .base = GDI32_IMAGE_BASE,
        .first_id = 2 * SYSCALL_NAMESPACE_SIZE,
        .count = gdi32_registry_count(),
        .name = gdi32_registry_name,
        .arg_bytes = gdi32_registry_arg_bytes,
    };
    dlls[SystemDllShell32] = (SysDllImage) {
        .export_name = "SHELL32.dll",
        .base = SHELL32_IMAGE_BASE,
        .first_id = 3 * SYSCALL_NAMESPACE_SIZE,
        .count = shell32_registry_count(),
        .name = shell32_registry_name,
        .arg_bytes = shell32_registry_arg_bytes,
    };
    dlls[SystemDllComdlg32] = (SysDllImage) {
        .export_name = "COMDLG32.dll",
        .base = COMDLG32_IMAGE_BASE,
        .first_id = 4 * SYSCALL_NAMESPACE_SIZE,
        .count = comdlg32_registry_count(),
        .name = comdlg32_registry_name,
        .arg_bytes = comdlg32_registry_arg_bytes,
    };
#endif
    dlls[SystemDllAdvapi32] = (SysDllImage) {
        .export_name = "ADVAPI32.dll",
        .base = ADVAPI32_IMAGE_BASE,
        .first_id = 5 * SYSCALL_NAMESPACE_SIZE,
        .count = advapi32_registry_count(),
        .name = advapi32_registry_name,
        .arg_bytes = advapi32_registry_arg_bytes,
    };

    described = true;
}

uint32_t system_dll_count(void)
{
    return SystemDllCount;
}

const SysDllImage *system_dll(uint32_t index)
{
    describe();

    return index < SystemDllCount ? &dlls[index] : NULL;
}

const SysDllImage *system_dll_named(const char *canonical)
{
    describe();

    for (uint32_t index = 0; index < SystemDllCount; index++) {
        if (libk_strcasecmp(canonical, dlls[index].export_name) == 0) {
            return &dlls[index];
        }
    }

    return NULL;
}

const SysDllImage *system_dll_at(uint32_t handle)
{
    describe();

    for (uint32_t index = 0; index < SystemDllCount; index++) {
        if (dlls[index].base == handle) {
            return &dlls[index];
        }
    }

    return NULL;
}

/*
 * What a name resolves to is its place in the image, never the kernel function
 * behind it: a program reaches a system DLL only through the syscall gate or
 * the DLL's own user-mode code, whether through its import table or
 * GetProcAddress (ADR-057).
 */
bool system_dll_export(const SysDllImage *dll, const char *symbol_name, uint32_t *address_out)
{
    uint32_t index;

    if (!sysdll_image_find(dll, symbol_name, &index)) {
        return false;
    }

    *address_out = sysdll_image_export_address(dll, index);

    return true;
}

bool system_dll_export_ordinal(const SysDllImage *dll, uint32_t ordinal, uint32_t *address_out)
{
    uint32_t index;

    if (!sysdll_image_find_ordinal(dll, ordinal, &index)) {
        return false;
    }

    *address_out = sysdll_image_export_address(dll, index);

    return true;
}

uint32_t system_dll_size(uint32_t index)
{
    return index < SystemDllCount ? sizes[index] : 0;
}

static bool install(VmSpace *kernel, const SysDllImage *dll, uint32_t *size_out)
{
    if (sysdll_image_build(dll, staging, sizeof(staging), size_out) != SysDllImageOk) {
        return false;
    }

    /* Never unmapped: every process directory holds a copy of this table. */
    for (uint32_t offset = 0; offset < *size_out; offset += VM_PAGE_SIZE) {
        uint32_t frame;

        if (frame_alloc(kernel->allocator, &frame) != PhysOk) {
            return false;
        }

        memcpy(phys_to_virt(frame), staging + offset, VM_PAGE_SIZE);

        if (vm_map_page(kernel, dll->base + offset, frame, VmPageUser) != VmOk) {
            frame_free(kernel->allocator, frame);
            return false;
        }
    }

    return true;
}

bool system_dlls_install(VmSpace *kernel)
{
    describe();

    for (uint32_t index = 0; index < SystemDllCount; index++) {
        if (!install(kernel, &dlls[index], &sizes[index])) {
            return false;
        }
    }

    return true;
}
