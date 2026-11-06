/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "module_resources.h"

#include "modules.h"
#include "process.h"
#include "user_access.h"

static bool read_image(void *context, uint32_t rva, void *out, uint32_t size)
{
    uint32_t base = (uint32_t) (uintptr_t) context;

    if ((uint64_t) base + rva + size > 0x100000000ULL) {
        return false;
    }

    return process_copy_in(out, (const void *) (uintptr_t) (base + rva), size);
}

bool module_resources(uint32_t instance, PeResourceSource *source_out)
{
    const PeHeaders *headers = NULL;

    if (instance == 0) {
        return false;
    }

    if (instance == process_image_base()) {
        headers = &process_loaded_image()->headers;
    } else {
        const Module *module = modules_find_handle(process_modules(), instance);

        if (module != NULL) {
            headers = &module->headers;
        }
    }

    if (headers == NULL) {
        return false;
    }

    const IMAGE_DATA_DIRECTORY *directory =
        &headers->data_directory[IMAGE_DIRECTORY_ENTRY_RESOURCE];

    source_out->read = read_image;
    source_out->context = (void *) (uintptr_t) instance;
    source_out->directory_rva = directory->VirtualAddress;
    source_out->directory_size = directory->Size;

    return true;
}

bool module_resource_name(const char *pointer, PeResourceName *name_out)
{
    char text[PE_RESOURCE_NAME_MAX + 2];

    if (((uint32_t) (uintptr_t) pointer & 0xFFFF0000U) == 0) {
        *name_out = pe_resource_id((uint16_t) (uintptr_t) pointer);
        return true;
    }

    switch (process_user_string(text, sizeof(text), pointer)) {
    case UserAccessOk:
        *name_out = pe_resource_named(text);
        return true;

    case UserAccessTooLong:
        /* No resource has a name that long, so this one names nothing. */
        *name_out = pe_resource_named("");
        return true;

    default:
        return false;
    }
}
