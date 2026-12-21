/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "vm_host.h"

#include <stdbool.h>
#include <stdint.h>

#include "abi.h"
#include "boot_objects.h"
#include "physmap.h"
#include "process.h"
#include "process_spawn.h"
#include "regions.h"
#include "user_access.h"
#include "user_startup.h"
#include "vm.h"

/*
 * Written while the pages are still writable, then made read-only: the host
 * reads its program, and nothing of it may be changed behind the copy the
 * kernel checked.
 */
bool vm_host_give_program(AddressSpace *space, PhysRange bytes, pe_file_kind_t kind,
                          VmHostProgram *out)
{
    uint32_t size = (bytes.size + VM_PAGE_SIZE - 1U) & ~(VM_PAGE_SIZE - 1U);
    uint32_t base;
    uint32_t old;

    if (size == 0 ||
        address_space_reserve(space, 0, size, RegionReservation, PAGE_READONLY, &base) !=
            RegionsOk ||
        address_space_commit(space, base, size, PAGE_READWRITE, VmPageWritable | VmPageUser) !=
            RegionsOk ||
        !user_copy_to(&space->vm, base, phys_to_virt(bytes.base), bytes.size) ||
        address_space_protect(space, base, size, PAGE_READONLY, VmPageUser, &old) != RegionsOk) {
        return false;
    }

    out->kind = kind;
    out->address = base;
    out->size = bytes.size;

    return true;
}

const char *vm_host_name(pe_file_kind_t kind)
{
    switch (kind) {
    case PeFileDos:
    case PeFileCom:
    case PeFileBatch:
    case PeFilePif:
        return VM_HOST_DOS_NAME;
#ifdef CONFIG_GUI
    case PeFileNe:
        return VM_HOST_WIN16_NAME;
#endif
    default:
        return NULL;
    }
}

static uint32_t abi_kind(pe_file_kind_t kind)
{
    switch (kind) {
    case PeFileDos:
        return VM_HOST_PROGRAM_DOS;
    case PeFileCom:
        return VM_HOST_PROGRAM_COM;
    case PeFileNe:
        return VM_HOST_PROGRAM_NE;
    case PeFileBatch:
        return VM_HOST_PROGRAM_BATCH;
    case PeFilePif:
        return VM_HOST_PROGRAM_PIF;
    default:
        return 0;
    }
}

uint32_t vm_host_serve_program(const VmHostProgram *program, uint32_t block_address)
{
    uint32_t block[3] = {abi_kind(program->kind), program->address, program->size};

    if (block[0] == 0 ||
        !process_copy_out((void *) (uintptr_t) block_address, block, sizeof(block))) {
        return 0;
    }

    return 1;
}

/*
 * The catalog is never written (boot_objects_intact), so the size a host is
 * told first is the size it is copied later, and the copy needs no section
 * against the host's other threads: they can only change the buffer.
 */
uint32_t vm_host_serve_module(const VmHostProgram *program, uint32_t block_address)
{
    uint32_t block[3];
    char name[BOOT_MODULE_NAME_SIZE];
    uint32_t length = 0;
    const BootObject *module;

    if (abi_kind(program->kind) == 0 ||
        !process_copy_in(block, (const void *) (uintptr_t) block_address, sizeof(block)) ||
        !process_user_string_length((const char *) (uintptr_t) block[0], sizeof(name) - 1U,
                                    &length) ||
        length >= sizeof(name) ||
        !process_copy_in(name, (const void *) (uintptr_t) block[0], length)) {
        return 0;
    }
    name[length] = '\0';
    module = process_spawn_find_program(name);
    if (module == NULL) {
        return 0;
    }
    if (block[1] != 0 && block[2] >= module->bytes.size &&
        !process_copy_out((void *) (uintptr_t) block[1], boot_object_data(module),
                          module->bytes.size)) {
        return 0;
    }

    return module->bytes.size;
}
