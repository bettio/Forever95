/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "k32_image.h"

#include <stddef.h>

#include "format.h"
#include "frames.h"
#include "k32_registry.h"
#include "libk.h"
#include "physmap.h"

/* Where the headers go, packed after the DOS header as a linker would. */
#define PE_HEADER_OFFSET PE_DOS_HEADER_SIZE
#define FILE_HEADER_OFFSET (PE_HEADER_OFFSET + PE_SIGNATURE_SIZE)
#define OPTIONAL_HEADER_OFFSET (FILE_HEADER_OFFSET + PE_FILE_HEADER_SIZE)
#define SECTION_HEADER_OFFSET (OPTIONAL_HEADER_OFFSET + PE_OPTIONAL_HEADER32_SIZE)

#define IMAGE_FILE_EXECUTABLE_IMAGE 0x0002U
#define IMAGE_FILE_32BIT_MACHINE 0x0100U
#define IMAGE_SCN_CNT_CODE 0x00000020U

/* The name Windows 95's own export directory gives. */
#define EXPORT_DLL_NAME "KERNEL32.dll"

/* Ordinals are not part of the contract here (ADR-045); they simply start at 1. */
#define ORDINAL_BASE 1U

/* Bounds the sort's scratch array, which lives on the stack. */
#define MAX_EXPORTS 128U

#define OPCODE_MOV_EAX_IMM32 0xB8U
#define OPCODE_INT_IMM8 0xCDU
#define OPCODE_RET_IMM16 0xC2U
#define OPCODE_RET 0xC3U
#define OPCODE_INT3 0xCCU

static void put_u16(uint8_t *image, uint32_t offset, uint16_t value)
{
    memcpy(image + offset, &value, sizeof(value));
}

static void put_u32(uint8_t *image, uint32_t offset, uint32_t value)
{
    memcpy(image + offset, &value, sizeof(value));
}

static uint32_t align_up(uint32_t value, uint32_t alignment)
{
    return (value + alignment - 1) & ~(alignment - 1);
}

static void write_thunk(uint8_t *slot, uint32_t id)
{
    uint32_t arg_bytes = k32_registry_arg_bytes(id);

    memset(slot, OPCODE_INT3, K32_IMAGE_THUNK_SIZE);
    slot[0] = OPCODE_MOV_EAX_IMM32;
    memcpy(&slot[1], &id, sizeof(id));
    slot[5] = OPCODE_INT_IMM8;
    slot[6] = K32_IMAGE_SYSCALL_VECTOR;

    /* The thunk owns the __stdcall cleanup; the gate leaves the stack alone. */
    if (arg_bytes == 0) {
        slot[7] = OPCODE_RET;
    } else {
        uint16_t immediate = (uint16_t) arg_bytes;

        slot[7] = OPCODE_RET_IMM16;
        memcpy(&slot[8], &immediate, sizeof(immediate));
    }
}

/*
 * The name table has to be sorted for a binary search to find anything, and
 * the registry is in syscall ID order. An insertion sort of a few dozen IDs.
 */
static void sort_ids_by_name(uint16_t *ids, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        ids[i] = (uint16_t) i;
    }

    for (uint32_t i = 1; i < count; i++) {
        uint16_t id = ids[i];
        uint32_t j = i;

        while (j > 0 && strcmp(k32_registry_name(ids[j - 1]), k32_registry_name(id)) > 0) {
            ids[j] = ids[j - 1];
            j--;
        }
        ids[j] = id;
    }
}

typedef struct
{
    uint32_t user_code;
    uint32_t directory;
    uint32_t functions;
    uint32_t names;
    uint32_t ordinals;
    uint32_t dll_name;
    uint32_t strings;
    uint32_t end;
} ExportLayout;

static ExportLayout layout_exports(uint32_t count, uint32_t user_code_size)
{
    ExportLayout layout;
    uint32_t strings = 0;

    for (uint32_t id = 0; id < count; id++) {
        strings += (uint32_t) strlen(k32_registry_name(id)) + 1;
    }

    layout.user_code = K32_IMAGE_THUNK_RVA + count * K32_IMAGE_THUNK_SIZE;
    layout.directory = align_up(layout.user_code + user_code_size, sizeof(uint32_t));
    layout.functions = layout.directory + PE_EXPORT_DIRECTORY_SIZE;
    layout.names = layout.functions + count * PE_EXPORT_FUNCTION_SIZE;
    layout.ordinals = layout.names + count * PE_EXPORT_NAME_SIZE;
    layout.dll_name = layout.ordinals + count * PE_EXPORT_NAME_ORDINAL_SIZE;
    layout.strings = layout.dll_name + (uint32_t) sizeof(EXPORT_DLL_NAME);
    layout.end = layout.strings + strings;

    return layout;
}

static void write_exports(uint8_t *image, const ExportLayout *layout, uint32_t count)
{
    uint16_t ids[MAX_EXPORTS];
    uint32_t directory = layout->directory;

    put_u32(image, directory + offsetof(IMAGE_EXPORT_DIRECTORY, Name), layout->dll_name);
    put_u32(image, directory + PE_EXPORT_BASE_OFFSET, ORDINAL_BASE);
    put_u32(image, directory + PE_EXPORT_NUMBER_OF_FUNCTIONS_OFFSET, count);
    put_u32(image, directory + PE_EXPORT_NUMBER_OF_NAMES_OFFSET, count);
    put_u32(image, directory + PE_EXPORT_ADDRESS_OF_FUNCTIONS_OFFSET, layout->functions);
    put_u32(image, directory + PE_EXPORT_ADDRESS_OF_NAMES_OFFSET, layout->names);
    put_u32(image, directory + PE_EXPORT_ADDRESS_OF_NAME_ORDINALS_OFFSET, layout->ordinals);
    memcpy(image + layout->dll_name, EXPORT_DLL_NAME, sizeof(EXPORT_DLL_NAME));

    for (uint32_t id = 0; id < count; id++) {
        put_u32(image, layout->functions + id * PE_EXPORT_FUNCTION_SIZE,
                K32_IMAGE_THUNK_RVA + id * K32_IMAGE_THUNK_SIZE);
    }

    sort_ids_by_name(ids, count);

    uint32_t string = layout->strings;
    for (uint32_t i = 0; i < count; i++) {
        const char *name = k32_registry_name(ids[i]);
        uint32_t length = (uint32_t) strlen(name) + 1;

        put_u32(image, layout->names + i * PE_EXPORT_NAME_SIZE, string);
        put_u16(image, layout->ordinals + i * PE_EXPORT_NAME_ORDINAL_SIZE, ids[i]);
        memcpy(image + string, name, length);
        string += length;
    }
}

static void write_headers(uint8_t *image, uint32_t section_size, const ExportLayout *layout)
{
    uint32_t size_of_image = K32_IMAGE_ALIGNMENT + section_size;
    uint32_t optional = OPTIONAL_HEADER_OFFSET;
    uint32_t section = SECTION_HEADER_OFFSET;

    put_u16(image, 0, IMAGE_DOS_SIGNATURE);
    put_u32(image, PE_DOS_LFANEW_OFFSET, PE_HEADER_OFFSET);
    put_u32(image, PE_HEADER_OFFSET, IMAGE_NT_SIGNATURE);

    put_u16(image, FILE_HEADER_OFFSET + PE_FILE_MACHINE_OFFSET, IMAGE_FILE_MACHINE_I386);
    put_u16(image, FILE_HEADER_OFFSET + PE_FILE_NUMBER_OF_SECTIONS_OFFSET, 1);
    put_u16(image, FILE_HEADER_OFFSET + PE_FILE_SIZE_OF_OPTIONAL_HEADER_OFFSET,
            PE_OPTIONAL_HEADER32_SIZE);
    put_u16(image, FILE_HEADER_OFFSET + PE_FILE_CHARACTERISTICS_OFFSET,
            IMAGE_FILE_EXECUTABLE_IMAGE | IMAGE_FILE_32BIT_MACHINE | IMAGE_FILE_DLL);

    /* Windows 95's own KERNEL32 says 4.0 for both and runs no entry point. */
    put_u16(image, optional + PE_OPT_MAGIC_OFFSET, IMAGE_NT_OPTIONAL_HDR32_MAGIC);
    put_u32(image, optional + offsetof(IMAGE_OPTIONAL_HEADER32, SizeOfCode), section_size);
    put_u32(image, optional + offsetof(IMAGE_OPTIONAL_HEADER32, BaseOfCode), K32_IMAGE_THUNK_RVA);
    put_u32(image, optional + PE_OPT_IMAGE_BASE_OFFSET, K32_IMAGE_BASE);
    put_u32(image, optional + PE_OPT_SECTION_ALIGNMENT_OFFSET, K32_IMAGE_ALIGNMENT);
    put_u32(image, optional + PE_OPT_FILE_ALIGNMENT_OFFSET, K32_IMAGE_ALIGNMENT);
    put_u16(image, optional + offsetof(IMAGE_OPTIONAL_HEADER32, MajorOperatingSystemVersion), 4);
    put_u16(image, optional + offsetof(IMAGE_OPTIONAL_HEADER32, MajorSubsystemVersion), 4);
    put_u32(image, optional + PE_OPT_SIZE_OF_IMAGE_OFFSET, size_of_image);
    put_u32(image, optional + PE_OPT_SIZE_OF_HEADERS_OFFSET, K32_IMAGE_ALIGNMENT);
    put_u16(image, optional + PE_OPT_SUBSYSTEM_OFFSET, IMAGE_SUBSYSTEM_WINDOWS_GUI);
    put_u32(image, optional + PE_OPT_NUMBER_OF_RVA_AND_SIZES_OFFSET,
            IMAGE_NUMBEROF_DIRECTORY_ENTRIES);
    put_u32(image, optional + PE_OPT_DATA_DIRECTORY_OFFSET, layout->directory);
    put_u32(image, optional + PE_OPT_DATA_DIRECTORY_OFFSET + 4, layout->end - layout->directory);

    memcpy(image + section + PE_SECTION_NAME_OFFSET, ".text", sizeof(".text"));
    put_u32(image, section + PE_SECTION_VIRTUAL_SIZE_OFFSET, layout->end - K32_IMAGE_THUNK_RVA);
    put_u32(image, section + PE_SECTION_VIRTUAL_ADDRESS_OFFSET, K32_IMAGE_THUNK_RVA);
    put_u32(image, section + PE_SECTION_SIZE_OF_RAW_DATA_OFFSET, section_size);
    put_u32(image, section + PE_SECTION_POINTER_TO_RAW_DATA_OFFSET, K32_IMAGE_THUNK_RVA);
    put_u32(image, section + PE_SECTION_CHARACTERISTICS_OFFSET,
            IMAGE_SCN_CNT_CODE | IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_READ);
}

k32_image_error_t k32_image_build(uint8_t *image, uint32_t capacity, const uint8_t *user_code,
                                  uint32_t user_code_size, uint32_t *size_out)
{
    uint32_t count = k32_registry_count();
    ExportLayout layout = layout_exports(count, user_code_size);
    uint32_t section_size = align_up(layout.end - K32_IMAGE_THUNK_RVA, K32_IMAGE_ALIGNMENT);
    uint32_t size_of_image = K32_IMAGE_ALIGNMENT + section_size;

    if (count > MAX_EXPORTS || size_of_image > capacity) {
        return K32ImageTooSmall;
    }

    memset(image, 0, size_of_image);
    write_headers(image, section_size, &layout);

    for (uint32_t id = 0; id < count; id++) {
        write_thunk(image + K32_IMAGE_THUNK_RVA + id * K32_IMAGE_THUNK_SIZE, id);
    }

    memcpy(image + layout.user_code, user_code, user_code_size);

    write_exports(image, &layout, count);
    *size_out = size_of_image;

    return K32ImageOk;
}

uint32_t k32_image_thunk_address(uint32_t id)
{
    return K32_IMAGE_BASE + K32_IMAGE_THUNK_RVA + id * K32_IMAGE_THUNK_SIZE;
}

uint32_t k32_image_user_code_address(uint32_t offset)
{
    return k32_image_thunk_address(k32_registry_count()) + offset;
}

/* Built once at boot; too large for the kernel stack. */
static uint8_t staging[K32_IMAGE_MAX_SIZE];

k32_image_error_t k32_image_install(VmSpace *kernel, const uint8_t *user_code,
                                    uint32_t user_code_size)
{
    uint32_t size;
    k32_image_error_t error =
        k32_image_build(staging, sizeof(staging), user_code, user_code_size, &size);

    if (error != K32ImageOk) {
        return error;
    }

    /* Never unmapped: every process directory holds a copy of this table. */
    for (uint32_t offset = 0; offset < size; offset += VM_PAGE_SIZE) {
        uint32_t frame;

        if (frame_alloc(kernel->allocator, &frame) != PhysOk) {
            return K32ImageNoMemory;
        }

        memcpy(phys_to_virt(frame), staging + offset, VM_PAGE_SIZE);

        if (vm_map_page(kernel, K32_IMAGE_BASE + offset, frame, VmPageUser) != VmOk) {
            frame_free(kernel->allocator, frame);
            return K32ImageNoMemory;
        }
    }

    return K32ImageOk;
}
