/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "format.h"

#define IMAGE_SIZE 0x4000
#define HEADERS_SIZE 0x400
#define FILE_SIZE 0x1000
#define PE_OFFSET 0x80
#define SECTIONS 3

/*
 * A PE32 assembled field by field, so a test can make exactly one thing wrong
 * and know that nothing else is. Building it here rather than linking a real
 * binary is what lets the rejection cases exist at all: no linker will emit a
 * section that runs off the end of its own file.
 */
typedef struct
{
    uint8_t bytes[FILE_SIZE];
    uint32_t size;
} PeBuilder;

static void put_u16(PeBuilder *builder, uint32_t offset, uint16_t value)
{
    memcpy(builder->bytes + offset, &value, sizeof(value));
}

static void put_u32(PeBuilder *builder, uint32_t offset, uint32_t value)
{
    memcpy(builder->bytes + offset, &value, sizeof(value));
}

static uint32_t optional_header_offset(void)
{
    return PE_OFFSET + PE_SIGNATURE_SIZE + PE_FILE_HEADER_SIZE;
}

static uint32_t section_offset(uint32_t index)
{
    return optional_header_offset() + PE_OPTIONAL_HEADER32_SIZE + (index * PE_SECTION_HEADER_SIZE);
}

static void put_section(PeBuilder *builder, uint32_t index, const char *name, uint32_t virtual_size,
                        uint32_t virtual_address, uint32_t raw_size, uint32_t raw_pointer,
                        uint32_t characteristics)
{
    uint32_t at = section_offset(index);

    memset(builder->bytes + at, 0, PE_SECTION_HEADER_SIZE);
    memcpy(builder->bytes + at, name, strlen(name));
    put_u32(builder, at + PE_SECTION_VIRTUAL_SIZE_OFFSET, virtual_size);
    put_u32(builder, at + PE_SECTION_VIRTUAL_ADDRESS_OFFSET, virtual_address);
    put_u32(builder, at + PE_SECTION_SIZE_OF_RAW_DATA_OFFSET, raw_size);
    put_u32(builder, at + PE_SECTION_POINTER_TO_RAW_DATA_OFFSET, raw_pointer);
    put_u32(builder, at + PE_SECTION_CHARACTERISTICS_OFFSET, characteristics);
}

/*
 * .text carries raw bytes rounded up past its virtual size, which is the
 * shape ADR-009 is about; .bss has no raw bytes at all.
 */
static void build_valid(PeBuilder *builder)
{
    memset(builder, 0, sizeof(*builder));
    builder->size = FILE_SIZE;

    put_u16(builder, 0, IMAGE_DOS_SIGNATURE);
    put_u32(builder, PE_DOS_LFANEW_OFFSET, PE_OFFSET);
    put_u32(builder, PE_OFFSET, IMAGE_NT_SIGNATURE);

    uint32_t coff = PE_OFFSET + PE_SIGNATURE_SIZE;
    put_u16(builder, coff + PE_FILE_MACHINE_OFFSET, IMAGE_FILE_MACHINE_I386);
    put_u16(builder, coff + PE_FILE_NUMBER_OF_SECTIONS_OFFSET, SECTIONS);
    put_u16(builder, coff + PE_FILE_SIZE_OF_OPTIONAL_HEADER_OFFSET, PE_OPTIONAL_HEADER32_SIZE);

    uint32_t opt = optional_header_offset();
    put_u16(builder, opt + PE_OPT_MAGIC_OFFSET, IMAGE_NT_OPTIONAL_HDR32_MAGIC);
    put_u32(builder, opt + PE_OPT_ADDRESS_OF_ENTRY_POINT_OFFSET, 0x1000);
    put_u32(builder, opt + PE_OPT_IMAGE_BASE_OFFSET, 0x400000);
    put_u32(builder, opt + PE_OPT_SECTION_ALIGNMENT_OFFSET, 0x1000);
    put_u32(builder, opt + PE_OPT_FILE_ALIGNMENT_OFFSET, 0x200);
    put_u32(builder, opt + PE_OPT_SIZE_OF_IMAGE_OFFSET, IMAGE_SIZE);
    put_u32(builder, opt + PE_OPT_SIZE_OF_HEADERS_OFFSET, HEADERS_SIZE);
    put_u16(builder, opt + PE_OPT_MAJOR_SUBSYSTEM_VERSION_OFFSET, 3);
    put_u16(builder, opt + PE_OPT_MINOR_SUBSYSTEM_VERSION_OFFSET, 10);
    put_u16(builder, opt + PE_OPT_SUBSYSTEM_OFFSET, IMAGE_SUBSYSTEM_WINDOWS_CUI);
    put_u32(builder, opt + PE_OPT_NUMBER_OF_RVA_AND_SIZES_OFFSET, IMAGE_NUMBEROF_DIRECTORY_ENTRIES);

    put_section(builder, 0, ".text", 0x10, 0x1000, 0x200, 0x400,
                IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_READ);
    put_section(builder, 1, ".data", 0x20, 0x2000, 0x200, 0x600,
                IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE);
    put_section(builder, 2, ".bss", 0x1000, 0x3000, 0, 0, IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE);

    memset(builder->bytes + 0x400, 0xCC, 0x200);
    memset(builder->bytes + 0x600, 0xDD, 0x200);
}

static void expect_error(const char *what, PeBuilder *builder, pe_error_t expected)
{
    PeHeaders headers;
    pe_error_t error = pe_validate(builder->bytes, builder->size, PeImageExecutable, &headers);

    if (error != expected) {
        host_expect_string(what, pe_error_text(error), pe_error_text(expected));
    }
}

/*
 * The TLS directory is the one data directory whose mere presence is fatal:
 * the loader has nowhere to put a thread local block and no way to run the
 * callbacks, so it refuses rather than starting a program that would fail
 * later for reasons that look unrelated.
 */
static void test_tls_directory_rejected(void)
{
    PeBuilder builder;
    uint32_t opt = optional_header_offset();
    uint32_t tls = opt + PE_OPT_DATA_DIRECTORY_OFFSET +
                   (IMAGE_DIRECTORY_ENTRY_TLS * (uint32_t) sizeof(IMAGE_DATA_DIRECTORY));

    build_valid(&builder);
    put_u32(&builder, tls, 0x2000);
    put_u32(&builder, tls + 4, 0x18);
    expect_error("tls directory", &builder, PeTlsUnsupported);

    /* An empty directory entry is not a TLS directory, whatever its RVA. */
    build_valid(&builder);
    put_u32(&builder, tls, 0x2000);
    put_u32(&builder, tls + 4, 0);
    expect_error("empty tls directory", &builder, PeOk);
}

static void test_valid_image(void)
{
    PeBuilder builder;
    PeHeaders headers;

    build_valid(&builder);

    host_expect("valid image accepted",
                pe_validate(builder.bytes, builder.size, PeImageExecutable, &headers) == PeOk);
    host_expect_u32("machine", headers.machine, IMAGE_FILE_MACHINE_I386);
    host_expect_u32("magic", headers.magic, IMAGE_NT_OPTIONAL_HDR32_MAGIC);
    host_expect_u32("subsystem", headers.subsystem, IMAGE_SUBSYSTEM_WINDOWS_CUI);
    host_expect_u32("the Windows it was linked for", headers.major_subsystem_version, 3);
    host_expect_u32("and its minor number", headers.minor_subsystem_version, 10);
    host_expect_u32("image base", headers.image_base, 0x400000);
    host_expect_u32("size of image", headers.size_of_image, IMAGE_SIZE);
    host_expect_u32("entry point", headers.address_of_entry_point, 0x1000);
    host_expect("section count", headers.sections_len == SECTIONS);
    host_expect("text found", pe_find_section(&headers, ".text") != NULL);
    host_expect("bss found", pe_find_section(&headers, ".bss") != NULL);
    host_expect("missing section", pe_find_section(&headers, ".nope") == NULL);

    /* ADR-009: the copy is bounded by the virtual size when that is smaller. */
    host_expect_u32("text copy size", pe_section_copy_size(pe_find_section(&headers, ".text")),
                    0x10);
    host_expect_u32("bss copy size", pe_section_copy_size(pe_find_section(&headers, ".bss")), 0);
}

static void test_header_rejections(void)
{
    PeBuilder builder;

    build_valid(&builder);
    builder.bytes[0] = 'X';
    expect_error("bad mz", &builder, PeBadMz);

    build_valid(&builder);
    builder.size = 2;
    expect_error("truncated before e_lfanew", &builder, PeTruncated);

    build_valid(&builder);
    builder.size = PE_DOS_HEADER_SIZE - 2;
    expect_error("truncated e_lfanew", &builder, PeTruncated);

    build_valid(&builder);
    put_u32(&builder, PE_OFFSET, 0x00004551);
    expect_error("bad pe signature", &builder, PeBadPeSignature);

    build_valid(&builder);
    put_u32(&builder, PE_DOS_LFANEW_OFFSET, 4);
    expect_error("e_lfanew inside the dos header", &builder, PeBadPeSignature);

    build_valid(&builder);
    put_u16(&builder, PE_OFFSET + PE_SIGNATURE_SIZE + PE_FILE_MACHINE_OFFSET, 0x8664);
    expect_error("wrong machine", &builder, PeWrongMachine);

    build_valid(&builder);
    put_u16(&builder, optional_header_offset() + PE_OPT_MAGIC_OFFSET,
            IMAGE_NT_OPTIONAL_HDR64_MAGIC);
    expect_error("pe32 plus", &builder, PeNotPe32);

    /* A PE32+ image is short of a PE32 optional header, and must still be
     * reported as the wrong format rather than as a truncated one. */
    build_valid(&builder);
    put_u16(&builder, optional_header_offset() + PE_OPT_MAGIC_OFFSET,
            IMAGE_NT_OPTIONAL_HDR64_MAGIC);
    builder.size = optional_header_offset() + 2;
    expect_error("truncated pe32 plus", &builder, PeNotPe32);

    build_valid(&builder);
    builder.size = optional_header_offset() + 64;
    expect_error("truncated optional header", &builder, PeTruncated);

    build_valid(&builder);
    put_u16(&builder, PE_OFFSET + PE_SIGNATURE_SIZE + PE_FILE_NUMBER_OF_SECTIONS_OFFSET, 64);
    expect_error("too many sections", &builder, PeTooManySections);

    build_valid(&builder);
    put_u16(&builder, PE_OFFSET + PE_SIGNATURE_SIZE + PE_FILE_NUMBER_OF_SECTIONS_OFFSET, 0);
    expect_error("no sections", &builder, PeBadSection);

    build_valid(&builder);
    put_u16(&builder, optional_header_offset() + PE_OPT_SUBSYSTEM_OFFSET, 2);
    expect_error("not a console image", &builder, PeNotCui);
}

static void test_layout_rejections(void)
{
    PeBuilder builder;

    build_valid(&builder);
    put_u32(&builder, optional_header_offset() + PE_OPT_FILE_ALIGNMENT_OFFSET, 384);
    expect_error("file alignment not a power of two", &builder, PeBadAlignment);

    build_valid(&builder);
    put_u32(&builder, optional_header_offset() + PE_OPT_SECTION_ALIGNMENT_OFFSET, 0x100);
    expect_error("section alignment below file alignment", &builder, PeBadAlignment);

    build_valid(&builder);
    put_u32(&builder, optional_header_offset() + PE_OPT_IMAGE_BASE_OFFSET, 0x400100);
    expect_error("image base not on a 64 KiB boundary", &builder, PeBadAlignment);

    build_valid(&builder);
    put_u32(&builder, optional_header_offset() + PE_OPT_SIZE_OF_IMAGE_OFFSET, 0);
    expect_error("empty image", &builder, PeBadImageSize);

    build_valid(&builder);
    put_u32(&builder, optional_header_offset() + PE_OPT_SIZE_OF_IMAGE_OFFSET, 0x4100);
    expect_error("image size not aligned", &builder, PeBadImageSize);

    build_valid(&builder);
    put_u32(&builder, optional_header_offset() + PE_OPT_SIZE_OF_IMAGE_OFFSET,
            PE_MAX_IMAGE_SIZE + 0x1000);
    expect_error("image too large", &builder, PeBadImageSize);

    build_valid(&builder);
    put_u32(&builder, optional_header_offset() + PE_OPT_SIZE_OF_HEADERS_OFFSET, 0x40);
    expect_error("headers overlap the section table", &builder, PeBadImageSize);

    /* An image that would run off the end of the address space at its
     * preferred base cannot be mapped whatever memory looks like. */
    build_valid(&builder);
    put_u32(&builder, optional_header_offset() + PE_OPT_IMAGE_BASE_OFFSET, 0xFFFF0000);
    put_u32(&builder, optional_header_offset() + PE_OPT_SIZE_OF_IMAGE_OFFSET, 0x20000);
    expect_error("image base too high", &builder, PeBadImageSize);
}

static void test_section_rejections(void)
{
    PeBuilder builder;

    build_valid(&builder);
    put_u32(&builder, section_offset(1) + PE_SECTION_POINTER_TO_RAW_DATA_OFFSET, FILE_SIZE - 16);
    expect_error("raw data outside the file", &builder, PeSectionOutsideFile);

    build_valid(&builder);
    put_u32(&builder, section_offset(1) + PE_SECTION_VIRTUAL_ADDRESS_OFFSET, IMAGE_SIZE - 16);
    expect_error("section outside the image", &builder, PeSectionOutsideImage);

    build_valid(&builder);
    put_u32(&builder, section_offset(1) + PE_SECTION_VIRTUAL_ADDRESS_OFFSET, 0xFFFFFFF0);
    expect_error("virtual address overflows", &builder, PeRvaOverflow);

    build_valid(&builder);
    put_u32(&builder, section_offset(1) + PE_SECTION_POINTER_TO_RAW_DATA_OFFSET, 0xFFFFFF00);
    expect_error("raw pointer overflows", &builder, PeRvaOverflow);

    /* A stale raw pointer on a section with no raw bytes is normal linker
     * output and must not be validated. */
    build_valid(&builder);
    put_u32(&builder, section_offset(2) + PE_SECTION_POINTER_TO_RAW_DATA_OFFSET, 0xDEADBEEF);
    expect_error("stale bss raw pointer ignored", &builder, PeOk);
}

static void test_entry_point_rejections(void)
{
    PeBuilder builder;

    build_valid(&builder);
    put_u32(&builder, optional_header_offset() + PE_OPT_ADDRESS_OF_ENTRY_POINT_OFFSET, 0);
    expect_error("no entry point", &builder, PeBadEntryPoint);

    build_valid(&builder);
    put_u32(&builder, optional_header_offset() + PE_OPT_ADDRESS_OF_ENTRY_POINT_OFFSET, 0x100);
    expect_error("entry point inside the headers", &builder, PeBadEntryPoint);

    build_valid(&builder);
    put_u32(&builder, optional_header_offset() + PE_OPT_ADDRESS_OF_ENTRY_POINT_OFFSET, IMAGE_SIZE);
    expect_error("entry point past the image", &builder, PeBadEntryPoint);
}

static void test_data_directory_bounds(void)
{
    PeBuilder builder;
    uint32_t directory = optional_header_offset() + PE_OPT_DATA_DIRECTORY_OFFSET +
                         (IMAGE_DIRECTORY_ENTRY_IMPORT * 8);

    build_valid(&builder);
    put_u32(&builder, directory, IMAGE_SIZE - 8);
    put_u32(&builder, directory + 4, 0x100);
    expect_error("directory outside the image", &builder, PeBadRva);

    /* An empty directory is not a bounds error however absurd its address. */
    build_valid(&builder);
    put_u32(&builder, directory, 0xFFFFFFF0);
    put_u32(&builder, directory + 4, 0);
    expect_error("empty directory ignored", &builder, PeOk);
}

static bool all_zero(const uint8_t *bytes, uint32_t size)
{
    for (uint32_t i = 0; i < size; i++) {
        if (bytes[i] != 0) {
            return false;
        }
    }

    return true;
}

/* What pe_import_names hands its callback, up to a limit it stops at. */
typedef struct
{
    char names[2][16];
    uint32_t count;
    uint32_t stop_after;
} ImportList;

static bool collect_import(void *context, const char *dll_name)
{
    ImportList *list = context;

    if (list->count < 2) {
        strncpy(list->names[list->count], dll_name, sizeof(list->names[0]) - 1);
    }
    list->count++;

    return list->count < list->stop_after;
}

/*
 * The load set's walk of a file not yet mapped (files3): the import
 * directory and the names it points to, in .data's raw bytes at 0x600.
 */
static void put_imports(PeBuilder *builder, uint32_t second_name_rva)
{
    uint32_t directory = optional_header_offset() + PE_OPT_DATA_DIRECTORY_OFFSET +
                         (IMAGE_DIRECTORY_ENTRY_IMPORT * 8);

    put_section(builder, 1, ".data", 0x200, 0x2000, 0x200, 0x600,
                IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE);
    memset(builder->bytes + 0x600, 0, 0x200);
    put_u32(builder, directory, 0x2000);
    put_u32(builder, directory + 4, 3 * PE_IMPORT_DESCRIPTOR_SIZE);
    put_u32(builder, 0x600 + PE_IMPORT_ORIGINAL_FIRST_THUNK_OFFSET, 0x2100);
    put_u32(builder, 0x600 + PE_IMPORT_NAME_OFFSET, 0x2080);
    put_u32(builder, 0x600 + PE_IMPORT_FIRST_THUNK_OFFSET, 0x2100);
    put_u32(builder, 0x614 + PE_IMPORT_ORIGINAL_FIRST_THUNK_OFFSET, 0x2110);
    put_u32(builder, 0x614 + PE_IMPORT_NAME_OFFSET, second_name_rva);
    put_u32(builder, 0x614 + PE_IMPORT_FIRST_THUNK_OFFSET, 0x2110);
    memcpy(builder->bytes + 0x680, "ONE.DLL", sizeof("ONE.DLL"));
    memcpy(builder->bytes + 0x690, "two.dll", sizeof("two.dll"));
}

static void test_import_names(void)
{
    PeBuilder builder;
    PeHeaders headers;
    ImportList list;

    build_valid(&builder);
    memset(&list, 0, sizeof(list));
    list.stop_after = 99;
    pe_validate(builder.bytes, builder.size, PeImageExecutable, &headers);
    host_expect("no import directory names nothing",
                pe_import_names(&headers, builder.bytes, builder.size, collect_import, &list) ==
                        PeOk &&
                    list.count == 0);

    put_imports(&builder, 0x2090);
    host_expect("the file with imports is valid",
                pe_validate(builder.bytes, builder.size, PeImageExecutable, &headers) == PeOk);
    host_expect("both names, in order, from the file's own bytes",
                pe_import_names(&headers, builder.bytes, builder.size, collect_import, &list) ==
                        PeOk &&
                    list.count == 2 && strcmp(list.names[0], "ONE.DLL") == 0 &&
                    strcmp(list.names[1], "two.dll") == 0);

    memset(&list, 0, sizeof(list));
    list.stop_after = 1;
    host_expect("the callback stops the walk",
                pe_import_names(&headers, builder.bytes, builder.size, collect_import, &list) ==
                        PeOk &&
                    list.count == 1);

    put_imports(&builder, 0x3000);
    pe_validate(builder.bytes, builder.size, PeImageExecutable, &headers);
    memset(&list, 0, sizeof(list));
    list.stop_after = 99;
    host_expect("a name no raw bytes hold is a bad RVA",
                pe_import_names(&headers, builder.bytes, builder.size, collect_import, &list) ==
                    PeBadRva);
}

static void test_mapping(void)
{
    PeBuilder builder;
    PeHeaders headers;
    static uint8_t image[IMAGE_SIZE];

    build_valid(&builder);
    host_expect("headers parse",
                pe_validate(builder.bytes, builder.size, PeImageExecutable, &headers) == PeOk);

    memset(image, 0xAA, sizeof(image));
    host_expect("image maps",
                pe_map_image(&headers, builder.bytes, builder.size, image, IMAGE_SIZE) == PeOk);

    host_expect("headers copied", memcmp(image, builder.bytes, HEADERS_SIZE) == 0);

    /*
     * ADR-009 in isolation: .text has 0x200 raw bytes of 0xCC but a virtual
     * size of 0x10. Copying the raw size would write 0x1F0 bytes of 0xCC past
     * the end of the section, which nothing else in the image would notice
     * because the next section starts a page later.
     */
    host_expect("text copied up to its virtual size",
                image[0x1000] == 0xCC && image[0x100F] == 0xCC);
    host_expect("text tail zeroed", all_zero(image + 0x1010, 0x1000 - 0x10));

    host_expect("data copied", image[0x2000] == 0xDD && image[0x201F] == 0xDD);
    host_expect("data tail zeroed", all_zero(image + 0x2020, 0x1000 - 0x20));

    /* .bss has no raw bytes at all and must still be present and zero. */
    host_expect("bss zeroed", all_zero(image + 0x3000, 0x1000));

    /* Nothing outside a section may be left holding the old contents. */
    host_expect("gap after the headers zeroed",
                all_zero(image + HEADERS_SIZE, 0x1000 - HEADERS_SIZE));
}

/*
 * .bss as older linkers write it: a raw size and no place in the file. The
 * size, even one past the file's end, names nothing there: it is only what the
 * section takes in memory where there is no virtual size.
 */
static void test_bss_without_a_place(void)
{
    const uint32_t flags = IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE;
    PeBuilder builder;
    PeHeaders headers;
    static uint8_t image[IMAGE_SIZE];

    build_valid(&builder);
    put_section(&builder, 2, ".bss", 0, 0x3000, 0x200, 0, flags);
    host_expect("sized bss parses",
                pe_validate(builder.bytes, builder.size, PeImageExecutable, &headers) == PeOk);

    const PeSection *bss = pe_find_section(&headers, ".bss");

    host_expect_u32("sized bss takes its raw size", pe_section_memory_size(bss), 0x200);
    host_expect_u32("sized bss copies nothing", pe_section_copy_size(bss), 0);

    memset(image, 0xAA, sizeof(image));
    host_expect("sized bss maps",
                pe_map_image(&headers, builder.bytes, builder.size, image, IMAGE_SIZE) == PeOk);
    host_expect("sized bss zeroed", all_zero(image + 0x3000, 0x1000));

    put_section(&builder, 2, ".bss", 0x180, 0x3000, 0x200, 0, flags);
    host_expect("bss with both sizes parses",
                pe_validate(builder.bytes, builder.size, PeImageExecutable, &headers) == PeOk);
    host_expect_u32("its virtual size wins", pe_section_memory_size(bss), 0x180);
    host_expect_u32("and nothing is copied", pe_section_copy_size(bss), 0);

    builder.size = 0x800;
    put_section(&builder, 2, ".bss", 0, 0x3000, 0x1000, 0, flags);
    expect_error("bss larger than the file", &builder, PeOk);
    put_section(&builder, 2, ".bss", 0, 0x3000, IMAGE_SIZE - 0x3000 + 1U, 0, flags);
    expect_error("sized bss past the image", &builder, PeSectionOutsideImage);
}

static void test_mapping_rejections(void)
{
    PeBuilder builder;
    PeHeaders headers;
    static uint8_t image[IMAGE_SIZE];

    build_valid(&builder);
    pe_validate(builder.bytes, builder.size, PeImageExecutable, &headers);

    host_expect("wrong destination size", pe_map_image(&headers, builder.bytes, builder.size, image,
                                                       IMAGE_SIZE - 0x1000) == PeBadImageSize);

    /* ADR-010 as a checked precondition rather than a convention. */
    host_expect("source inside the destination",
                pe_map_image(&headers, image + 0x100, builder.size, image, IMAGE_SIZE) ==
                    PeSourceOverlapsImage);

    /*
     * The mapper writes through these numbers, so it checks them itself
     * rather than trusting that a validated header reached it.
     */
    PeHeaders forged = headers;
    forged.sections[1].pointer_to_raw_data = FILE_SIZE - 8;
    forged.sections[1].size_of_raw_data = 0x100;
    forged.sections[1].virtual_size = 0x100;
    host_expect("raw data past the end of the file",
                pe_map_image(&forged, builder.bytes, builder.size, image, IMAGE_SIZE) ==
                    PeSectionOutsideFile);

    forged = headers;
    forged.sections[1].virtual_address = IMAGE_SIZE - 8;
    host_expect("section past the end of the image",
                pe_map_image(&forged, builder.bytes, builder.size, image, IMAGE_SIZE) ==
                    PeSectionOutsideImage);
}

static void expect_kind(const char *what, PeBuilder *builder, pe_image_kind_t kind,
                        pe_error_t expected)
{
    PeHeaders headers;
    pe_error_t error = pe_validate(builder->bytes, builder->size, kind, &headers);

    host_expect_string(what, pe_error_text(error), pe_error_text(expected));
}

static void put_characteristics(PeBuilder *builder, uint16_t characteristics)
{
    put_u16(builder, PE_OFFSET + PE_SIGNATURE_SIZE + PE_FILE_CHARACTERISTICS_OFFSET,
            characteristics);
}

static void put_subsystem(PeBuilder *builder, uint16_t subsystem)
{
    put_u16(builder, optional_header_offset() + PE_OPT_SUBSYSTEM_OFFSET, subsystem);
}

/* ADR-043: each kind is held to its own rules, and neither passes for the other. */
static void test_image_kinds(void)
{
    PeBuilder builder;

    build_valid(&builder);
    expect_kind("a program is a program", &builder, PeImageExecutable, PeOk);
    expect_kind("a program is not a library", &builder, PeImageLibrary, PeNotDll);

    build_valid(&builder);
    put_characteristics(&builder, IMAGE_FILE_DLL);
    expect_kind("a DLL is not a program", &builder, PeImageExecutable, PeNotExecutable);
    expect_kind("a console DLL is a library", &builder, PeImageLibrary, PeOk);

    put_subsystem(&builder, IMAGE_SUBSYSTEM_WINDOWS_GUI);
    expect_kind("a GUI DLL is a library", &builder, PeImageLibrary, PeOk);

    put_subsystem(&builder, 1);
    expect_kind("a native DLL is not", &builder, PeImageLibrary, PeNotCui);

    build_valid(&builder);
    put_subsystem(&builder, IMAGE_SUBSYSTEM_WINDOWS_GUI);
    expect_kind("a GUI program is not a console program", &builder, PeImageExecutable, PeNotCui);
    expect_kind("a GUI program is a Windows program", &builder, PeImageWindowsExecutable, PeOk);
    put_subsystem(&builder, 1);
    expect_kind("a native program is not", &builder, PeImageWindowsExecutable, PeNotCui);

    build_valid(&builder);
    expect_kind("a console program is a Windows program", &builder, PeImageWindowsExecutable, PeOk);
    put_characteristics(&builder, IMAGE_FILE_DLL);
    expect_kind("a DLL is not a Windows program", &builder, PeImageWindowsExecutable,
                PeNotExecutable);

    uint32_t entry = optional_header_offset() + PE_OPT_ADDRESS_OF_ENTRY_POINT_OFFSET;

    build_valid(&builder);
    put_characteristics(&builder, IMAGE_FILE_DLL);
    put_u32(&builder, entry, 0);
    expect_kind("a DLL without DllMain", &builder, PeImageLibrary, PeOk);

    put_u32(&builder, entry, IMAGE_SIZE);
    expect_kind("a DLL entry past the image", &builder, PeImageLibrary, PeBadEntryPoint);

    build_valid(&builder);
    put_u32(&builder, entry, 0);
    expect_kind("a program without an entry point", &builder, PeImageExecutable, PeBadEntryPoint);
}

void test_pe(void)
{
    test_tls_directory_rejected();
    test_image_kinds();
    test_valid_image();
    test_header_rejections();
    test_layout_rejections();
    test_section_rejections();
    test_entry_point_rejections();
    test_data_directory_bounds();
    test_import_names();
    test_mapping();
    test_bss_without_a_place();
    test_mapping_rejections();
}
