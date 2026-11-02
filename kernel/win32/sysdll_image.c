/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "sysdll_image.h"

#include <stddef.h>

#include "format.h"
#include "libk.h"

/* Where the headers go, packed after the DOS header as a linker would. */
#define PE_HEADER_OFFSET PE_DOS_HEADER_SIZE
#define FILE_HEADER_OFFSET (PE_HEADER_OFFSET + PE_SIGNATURE_SIZE)
#define OPTIONAL_HEADER_OFFSET (FILE_HEADER_OFFSET + PE_FILE_HEADER_SIZE)
#define SECTION_HEADER_OFFSET (OPTIONAL_HEADER_OFFSET + PE_OPTIONAL_HEADER32_SIZE)

#define IMAGE_FILE_EXECUTABLE_IMAGE 0x0002U
#define IMAGE_FILE_32BIT_MACHINE 0x0100U
#define IMAGE_SCN_CNT_CODE 0x00000020U

/* Ordinals are not part of the contract here (ADR-045); they simply start at 1. */
#define ORDINAL_BASE 1U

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

static void write_thunk(uint8_t *slot, uint32_t id, uint32_t arg_bytes)
{
    memset(slot, OPCODE_INT3, SYSDLL_IMAGE_THUNK_SIZE);
    slot[0] = OPCODE_MOV_EAX_IMM32;
    memcpy(&slot[1], &id, sizeof(id));
    slot[5] = OPCODE_INT_IMM8;
    slot[6] = SYSDLL_IMAGE_SYSCALL_VECTOR;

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
static void sort_ids_by_name(const SysDllImage *dll, uint16_t *ids)
{
    for (uint32_t i = 0; i < dll->count; i++) {
        ids[i] = (uint16_t) i;
    }

    for (uint32_t i = 1; i < dll->count; i++) {
        uint16_t id = ids[i];
        uint32_t j = i;

        while (j > 0 && strcmp(dll->name(ids[j - 1]), dll->name(id)) > 0) {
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

static ExportLayout layout_exports(const SysDllImage *dll)
{
    ExportLayout layout;
    uint32_t strings = 0;

    for (uint32_t index = 0; index < dll->count; index++) {
        strings += (uint32_t) strlen(dll->name(index)) + 1;
    }

    layout.user_code = SYSDLL_IMAGE_THUNK_RVA + dll->count * SYSDLL_IMAGE_THUNK_SIZE;
    layout.directory = align_up(layout.user_code + dll->user_code_size, sizeof(uint32_t));
    layout.functions = layout.directory + PE_EXPORT_DIRECTORY_SIZE;
    layout.names = layout.functions + dll->count * PE_EXPORT_FUNCTION_SIZE;
    layout.ordinals = layout.names + dll->count * PE_EXPORT_NAME_SIZE;
    layout.dll_name = layout.ordinals + dll->count * PE_EXPORT_NAME_ORDINAL_SIZE;
    layout.strings = layout.dll_name + (uint32_t) strlen(dll->export_name) + 1;
    layout.end = layout.strings + strings;

    return layout;
}

static void write_exports(const SysDllImage *dll, uint8_t *image, const ExportLayout *layout)
{
    /* Too big for the kernel's stack at this many names; images are built one at a time. */
    static uint16_t ids[SYSDLL_IMAGE_MAX_EXPORTS];
    uint32_t directory = layout->directory;
    uint32_t count = dll->count;

    put_u32(image, directory + offsetof(IMAGE_EXPORT_DIRECTORY, Name), layout->dll_name);
    put_u32(image, directory + PE_EXPORT_BASE_OFFSET, ORDINAL_BASE);
    put_u32(image, directory + PE_EXPORT_NUMBER_OF_FUNCTIONS_OFFSET, count);
    put_u32(image, directory + PE_EXPORT_NUMBER_OF_NAMES_OFFSET, count);
    put_u32(image, directory + PE_EXPORT_ADDRESS_OF_FUNCTIONS_OFFSET, layout->functions);
    put_u32(image, directory + PE_EXPORT_ADDRESS_OF_NAMES_OFFSET, layout->names);
    put_u32(image, directory + PE_EXPORT_ADDRESS_OF_NAME_ORDINALS_OFFSET, layout->ordinals);
    memcpy(image + layout->dll_name, dll->export_name, strlen(dll->export_name) + 1);

    for (uint32_t index = 0; index < count; index++) {
        put_u32(image, layout->functions + index * PE_EXPORT_FUNCTION_SIZE,
                sysdll_image_export_address(dll, index) - dll->base);
    }

    sort_ids_by_name(dll, ids);

    uint32_t string = layout->strings;
    for (uint32_t i = 0; i < count; i++) {
        const char *name = dll->name(ids[i]);
        uint32_t length = (uint32_t) strlen(name) + 1;

        put_u32(image, layout->names + i * PE_EXPORT_NAME_SIZE, string);
        put_u16(image, layout->ordinals + i * PE_EXPORT_NAME_ORDINAL_SIZE, ids[i]);
        memcpy(image + string, name, length);
        string += length;
    }
}

static void write_headers(const SysDllImage *dll, uint8_t *image, uint32_t section_size,
                          const ExportLayout *layout)
{
    uint32_t size_of_image = SYSDLL_IMAGE_ALIGNMENT + section_size;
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

    /* Windows 95's own system DLLs say 4.0 for both and run no entry point. */
    put_u16(image, optional + PE_OPT_MAGIC_OFFSET, IMAGE_NT_OPTIONAL_HDR32_MAGIC);
    put_u32(image, optional + offsetof(IMAGE_OPTIONAL_HEADER32, SizeOfCode), section_size);
    put_u32(image, optional + offsetof(IMAGE_OPTIONAL_HEADER32, BaseOfCode),
            SYSDLL_IMAGE_THUNK_RVA);
    put_u32(image, optional + PE_OPT_IMAGE_BASE_OFFSET, dll->base);
    put_u32(image, optional + PE_OPT_SECTION_ALIGNMENT_OFFSET, SYSDLL_IMAGE_ALIGNMENT);
    put_u32(image, optional + PE_OPT_FILE_ALIGNMENT_OFFSET, SYSDLL_IMAGE_ALIGNMENT);
    put_u16(image, optional + offsetof(IMAGE_OPTIONAL_HEADER32, MajorOperatingSystemVersion), 4);
    put_u16(image, optional + offsetof(IMAGE_OPTIONAL_HEADER32, MajorSubsystemVersion), 4);
    put_u32(image, optional + PE_OPT_SIZE_OF_IMAGE_OFFSET, size_of_image);
    put_u32(image, optional + PE_OPT_SIZE_OF_HEADERS_OFFSET, SYSDLL_IMAGE_ALIGNMENT);
    put_u16(image, optional + PE_OPT_SUBSYSTEM_OFFSET, IMAGE_SUBSYSTEM_WINDOWS_GUI);
    put_u32(image, optional + PE_OPT_NUMBER_OF_RVA_AND_SIZES_OFFSET,
            IMAGE_NUMBEROF_DIRECTORY_ENTRIES);
    put_u32(image, optional + PE_OPT_DATA_DIRECTORY_OFFSET, layout->directory);
    put_u32(image, optional + PE_OPT_DATA_DIRECTORY_OFFSET + 4, layout->end - layout->directory);

    memcpy(image + section + PE_SECTION_NAME_OFFSET, ".text", sizeof(".text"));
    put_u32(image, section + PE_SECTION_VIRTUAL_SIZE_OFFSET, layout->end - SYSDLL_IMAGE_THUNK_RVA);
    put_u32(image, section + PE_SECTION_VIRTUAL_ADDRESS_OFFSET, SYSDLL_IMAGE_THUNK_RVA);
    put_u32(image, section + PE_SECTION_SIZE_OF_RAW_DATA_OFFSET, section_size);
    put_u32(image, section + PE_SECTION_POINTER_TO_RAW_DATA_OFFSET, SYSDLL_IMAGE_THUNK_RVA);
    put_u32(image, section + PE_SECTION_CHARACTERISTICS_OFFSET,
            IMAGE_SCN_CNT_CODE | IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_READ);
}

sysdll_image_error_t sysdll_image_build(const SysDllImage *dll, uint8_t *image, uint32_t capacity,
                                        uint32_t *size_out)
{
    ExportLayout layout = layout_exports(dll);
    uint32_t section_size = align_up(layout.end - SYSDLL_IMAGE_THUNK_RVA, SYSDLL_IMAGE_ALIGNMENT);
    uint32_t size_of_image = SYSDLL_IMAGE_ALIGNMENT + section_size;

    if (dll->count > SYSDLL_IMAGE_MAX_EXPORTS || size_of_image > capacity) {
        return SysDllImageTooSmall;
    }

    memset(image, 0, size_of_image);
    write_headers(dll, image, section_size, &layout);

    for (uint32_t index = 0; index < dll->count; index++) {
        write_thunk(image + SYSDLL_IMAGE_THUNK_RVA + index * SYSDLL_IMAGE_THUNK_SIZE,
                    dll->first_id + index, dll->arg_bytes(index));
    }

    memcpy(image + layout.user_code, dll->user_code, dll->user_code_size);

    write_exports(dll, image, &layout);
    *size_out = size_of_image;

    return SysDllImageOk;
}

uint32_t sysdll_image_thunk_address(const SysDllImage *dll, uint32_t index)
{
    return dll->base + SYSDLL_IMAGE_THUNK_RVA + index * SYSDLL_IMAGE_THUNK_SIZE;
}

uint32_t sysdll_image_user_code_address(const SysDllImage *dll, uint32_t offset)
{
    return sysdll_image_thunk_address(dll, dll->count) + offset;
}

uint32_t sysdll_image_export_address(const SysDllImage *dll, uint32_t index)
{
    uint32_t entry = dll->user_entry != NULL ? dll->user_entry(index) : SYSDLL_IMAGE_THUNKED;

    if (entry == SYSDLL_IMAGE_THUNKED) {
        return sysdll_image_thunk_address(dll, index);
    }

    return sysdll_image_user_code_address(dll, entry);
}

bool sysdll_image_find(const SysDllImage *dll, const char *name, uint32_t *index_out)
{
    for (uint32_t index = 0; index < dll->count; index++) {
        if (strcmp(dll->name(index), name) == 0) {
            *index_out = index;
            return true;
        }
    }

    return false;
}
