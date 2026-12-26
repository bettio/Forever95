/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "format.h"

#include "classify.h"
#include "libk.h"

/*
 * Every read goes through these: the file is untrusted input, so a field is
 * only read once the bytes holding it have been shown to exist, and the value
 * is copied out rather than the structure being overlaid (AVMCCS-M004).
 */
static bool read_u16(const uint8_t *file, uint32_t file_size, uint32_t offset, uint16_t *out)
{
    if (offset > file_size || file_size - offset < sizeof(*out)) {
        return false;
    }

    memcpy(out, file + offset, sizeof(*out));

    return true;
}

static bool read_u32(const uint8_t *file, uint32_t file_size, uint32_t offset, uint32_t *out)
{
    if (offset > file_size || file_size - offset < sizeof(*out)) {
        return false;
    }

    memcpy(out, file + offset, sizeof(*out));

    return true;
}

static bool is_power_of_two(uint32_t value)
{
    return value != 0 && (value & (value - 1)) == 0;
}

static void copy_section_name(const uint8_t *file, uint32_t offset, char out[])
{
    memcpy(out, file + offset, IMAGE_SIZEOF_SHORT_NAME);
    out[IMAGE_SIZEOF_SHORT_NAME] = '\0';
}

static pe_error_t read_dos_header(const uint8_t *file, uint32_t file_size, PeHeaders *out)
{
    uint16_t mz;
    if (!read_u16(file, file_size, 0, &mz)) {
        return PeTruncated;
    }

    if (mz != IMAGE_DOS_SIGNATURE) {
        return PeBadMz;
    }

    /*
     * e_lfanew sits at the end of the DOS header, so a file too short to hold
     * that header cannot carry one however large it otherwise is.
     */
    uint32_t pe_offset;
    if (!read_u32(file, file_size, PE_DOS_LFANEW_OFFSET, &pe_offset)) {
        return PeTruncated;
    }

    if (pe_offset < PE_DOS_HEADER_SIZE) {
        return PeBadPeSignature;
    }

    /* A 16-bit Windows module is refused as one, since LoadLibraryA answers it apart (ADR-269). */
    if (pe_classify(file, file_size, NULL) == PeFileNe) {
        return PeSixteenBit;
    }

    uint32_t signature;
    if (!read_u32(file, file_size, pe_offset, &signature)) {
        return PeTruncated;
    }

    if (signature != IMAGE_NT_SIGNATURE) {
        return PeBadPeSignature;
    }

    out->pe_header_offset = pe_offset;

    return PeOk;
}

static pe_error_t read_file_header(const uint8_t *file, uint32_t file_size, pe_image_kind_t kind,
                                   PeHeaders *out)
{
    uint32_t base = out->pe_header_offset + PE_SIGNATURE_SIZE;

    if (!read_u16(file, file_size, base + PE_FILE_MACHINE_OFFSET, &out->machine)) {
        return PeTruncated;
    }

    if (out->machine != IMAGE_FILE_MACHINE_I386) {
        return PeWrongMachine;
    }

    if (!read_u16(file, file_size, base + PE_FILE_NUMBER_OF_SECTIONS_OFFSET,
                  &out->number_of_sections) ||
        !read_u16(file, file_size, base + PE_FILE_SIZE_OF_OPTIONAL_HEADER_OFFSET,
                  &out->optional_header_size) ||
        !read_u16(file, file_size, base + PE_FILE_CHARACTERISTICS_OFFSET, &out->characteristics)) {
        return PeTruncated;
    }

    bool is_dll = (out->characteristics & IMAGE_FILE_DLL) != 0;

    if (kind != PeImageLibrary && is_dll) {
        return PeNotExecutable;
    }

    if (kind == PeImageLibrary && !is_dll) {
        return PeNotDll;
    }

    if (out->number_of_sections == 0) {
        return PeBadSection;
    }

    if (out->number_of_sections > PE_MAX_SECTIONS) {
        return PeTooManySections;
    }

    return PeOk;
}

static pe_error_t read_optional_header(const uint8_t *file, uint32_t file_size,
                                       pe_image_kind_t kind, PeHeaders *out)
{
    uint32_t base = out->pe_header_offset + PE_SIGNATURE_SIZE + PE_FILE_HEADER_SIZE;

    /*
     * The magic is read before the header is known to be complete, so that a
     * PE32+ image is reported as the wrong format rather than as a truncated
     * PE32 one, which is what it would look like otherwise.
     */
    if (!read_u16(file, file_size, base + PE_OPT_MAGIC_OFFSET, &out->magic)) {
        return PeTruncated;
    }

    if (out->magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC) {
        return PeNotPe32;
    }

    if (out->optional_header_size < PE_OPTIONAL_HEADER32_SIZE) {
        return PeTruncated;
    }

    if (base > file_size || file_size - base < PE_OPTIONAL_HEADER32_SIZE) {
        return PeTruncated;
    }

    if (!read_u16(file, file_size, base + PE_OPT_SUBSYSTEM_OFFSET, &out->subsystem)) {
        return PeTruncated;
    }

    /*
     * A DLL's subsystem is only what its linker was told; Windows never acts
     * on it. The program's is what makes it a console application, or, where
     * the caller can run one, a GUI application.
     */
    bool gui_accepted = kind == PeImageLibrary || kind == PeImageWindowsExecutable;

    if (out->subsystem != IMAGE_SUBSYSTEM_WINDOWS_CUI &&
        !(gui_accepted && out->subsystem == IMAGE_SUBSYSTEM_WINDOWS_GUI)) {
        return PeNotCui;
    }

    read_u16(file, file_size, base + PE_OPT_MAJOR_SUBSYSTEM_VERSION_OFFSET,
             &out->major_subsystem_version);
    read_u16(file, file_size, base + PE_OPT_MINOR_SUBSYSTEM_VERSION_OFFSET,
             &out->minor_subsystem_version);
    read_u32(file, file_size, base + PE_OPT_ADDRESS_OF_ENTRY_POINT_OFFSET,
             &out->address_of_entry_point);
    read_u32(file, file_size, base + PE_OPT_IMAGE_BASE_OFFSET, &out->image_base);
    read_u32(file, file_size, base + PE_OPT_SECTION_ALIGNMENT_OFFSET, &out->section_alignment);
    read_u32(file, file_size, base + PE_OPT_FILE_ALIGNMENT_OFFSET, &out->file_alignment);
    read_u32(file, file_size, base + PE_OPT_SIZE_OF_IMAGE_OFFSET, &out->size_of_image);
    read_u32(file, file_size, base + PE_OPT_SIZE_OF_HEADERS_OFFSET, &out->size_of_headers);
    read_u32(file, file_size, base + PE_OPT_SIZE_OF_STACK_RESERVE_OFFSET,
             &out->size_of_stack_reserve);
    read_u32(file, file_size, base + PE_OPT_SIZE_OF_HEAP_RESERVE_OFFSET,
             &out->size_of_heap_reserve);
    read_u32(file, file_size, base + PE_OPT_SIZE_OF_HEAP_COMMIT_OFFSET, &out->size_of_heap_commit);
    read_u32(file, file_size, base + PE_OPT_NUMBER_OF_RVA_AND_SIZES_OFFSET,
             &out->number_of_rva_and_sizes);

    if (!is_power_of_two(out->file_alignment) || out->file_alignment < 512 ||
        out->file_alignment > 65536) {
        return PeBadAlignment;
    }

    if (!is_power_of_two(out->section_alignment) || out->section_alignment < out->file_alignment) {
        return PeBadAlignment;
    }

    /* Windows requires ImageBase to be a multiple of the 64 KiB allocation
     * granularity, and a relocated image keeps to it too (ADR-036). */
    if ((out->image_base & 0xFFFFU) != 0) {
        return PeBadAlignment;
    }

    if (out->size_of_image == 0 || out->size_of_image > PE_MAX_IMAGE_SIZE ||
        (out->size_of_image % out->section_alignment) != 0) {
        return PeBadImageSize;
    }

    if ((uint64_t) out->image_base + out->size_of_image > 0x100000000ULL) {
        return PeBadImageSize;
    }

    uint64_t minimum_headers = (uint64_t) out->pe_header_offset + PE_SIGNATURE_SIZE +
                               PE_FILE_HEADER_SIZE + out->optional_header_size +
                               ((uint64_t) out->number_of_sections * PE_SECTION_HEADER_SIZE);

    if (out->size_of_headers < minimum_headers || out->size_of_headers > out->size_of_image) {
        return PeBadImageSize;
    }

    return PeOk;
}

static pe_error_t read_data_directories(const uint8_t *file, uint32_t file_size, PeHeaders *out)
{
    uint32_t base = out->pe_header_offset + PE_SIGNATURE_SIZE + PE_FILE_HEADER_SIZE +
                    PE_OPT_DATA_DIRECTORY_OFFSET;

    uint32_t count = out->number_of_rva_and_sizes;
    if (count > IMAGE_NUMBEROF_DIRECTORY_ENTRIES) {
        count = IMAGE_NUMBEROF_DIRECTORY_ENTRIES;
    }

    for (uint32_t i = 0; i < count; i++) {
        uint32_t entry = base + (i * (uint32_t) sizeof(IMAGE_DATA_DIRECTORY));

        if (!read_u32(file, file_size, entry, &out->data_directory[i].VirtualAddress) ||
            !read_u32(file, file_size, entry + 4, &out->data_directory[i].Size)) {
            return PeTruncated;
        }

        if (out->data_directory[i].Size == 0) {
            continue;
        }

        uint64_t end =
            (uint64_t) out->data_directory[i].VirtualAddress + out->data_directory[i].Size;

        if (end > out->size_of_image) {
            return PeBadRva;
        }
    }

    return PeOk;
}

/*
 * Thread local storage needs the loader to allocate a TLS block, run the
 * callbacks and fill in the index before the entry point is reached. None of
 * that exists, so an image that declares a TLS directory is refused rather
 * than run with its thread local data silently absent, which would fail
 * somewhere far from the cause (pe-loader-spec.md section 20).
 */
static pe_error_t check_unsupported_directories(const PeHeaders *headers)
{
    if (headers->data_directory[IMAGE_DIRECTORY_ENTRY_TLS].Size != 0) {
        return PeTlsUnsupported;
    }

    return PeOk;
}

static pe_error_t read_sections(const uint8_t *file, uint32_t file_size, PeHeaders *out)
{
    uint32_t base =
        out->pe_header_offset + PE_SIGNATURE_SIZE + PE_FILE_HEADER_SIZE + out->optional_header_size;

    for (uint16_t i = 0; i < out->number_of_sections; i++) {
        uint32_t entry = base + (i * PE_SECTION_HEADER_SIZE);

        if (entry > file_size || file_size - entry < PE_SECTION_HEADER_SIZE) {
            return PeTruncated;
        }

        PeSection *section = &out->sections[i];

        copy_section_name(file, entry + PE_SECTION_NAME_OFFSET, section->name);
        read_u32(file, file_size, entry + PE_SECTION_VIRTUAL_SIZE_OFFSET, &section->virtual_size);
        read_u32(file, file_size, entry + PE_SECTION_VIRTUAL_ADDRESS_OFFSET,
                 &section->virtual_address);
        read_u32(file, file_size, entry + PE_SECTION_SIZE_OF_RAW_DATA_OFFSET,
                 &section->size_of_raw_data);
        read_u32(file, file_size, entry + PE_SECTION_POINTER_TO_RAW_DATA_OFFSET,
                 &section->pointer_to_raw_data);
        read_u32(file, file_size, entry + PE_SECTION_CHARACTERISTICS_OFFSET,
                 &section->characteristics);

        uint64_t virtual_end =
            (uint64_t) section->virtual_address + pe_section_memory_size(section);

        if (virtual_end > 0x100000000ULL) {
            return PeRvaOverflow;
        }

        if (virtual_end > out->size_of_image) {
            return PeSectionOutsideImage;
        }

        /*
         * PointerToRawData is only meaningful when the section has raw bytes.
         * Linkers leave a stale value there for .bss, and validating it would
         * reject images that are perfectly well formed. Others leave .bss a
         * raw size and no place, and then the size names nothing in the file.
         */
        if (section->size_of_raw_data != 0 && section->pointer_to_raw_data != 0) {
            uint64_t raw_end = (uint64_t) section->pointer_to_raw_data + section->size_of_raw_data;

            if (raw_end > 0x100000000ULL) {
                return PeRvaOverflow;
            }

            if (raw_end > file_size) {
                return PeSectionOutsideFile;
            }
        }

        out->sections_len++;
    }

    return PeOk;
}

/* A DLL without DllMain is linked with no entry point, and that is valid. */
static pe_error_t check_entry_point(const PeHeaders *headers, pe_image_kind_t kind)
{
    if (kind == PeImageLibrary && headers->address_of_entry_point == 0) {
        return PeOk;
    }

    if (headers->address_of_entry_point == 0 ||
        headers->address_of_entry_point < headers->size_of_headers ||
        headers->address_of_entry_point >= headers->size_of_image) {
        return PeBadEntryPoint;
    }

    return PeOk;
}

uint32_t pe_section_memory_size(const PeSection *section)
{
    return section->virtual_size != 0 ? section->virtual_size : section->size_of_raw_data;
}

uint32_t pe_section_copy_size(const PeSection *section)
{
    uint32_t in_memory = pe_section_memory_size(section);

    if (section->pointer_to_raw_data == 0) {
        return 0;
    }

    return in_memory < section->size_of_raw_data ? in_memory : section->size_of_raw_data;
}

const PeSection *pe_find_section(const PeHeaders *headers, const char *name)
{
    for (size_t i = 0; i < headers->sections_len; i++) {
        if (strcmp(headers->sections[i].name, name) == 0) {
            return &headers->sections[i];
        }
    }

    return NULL;
}

const char *pe_error_text(pe_error_t error)
{
    switch (error) {
    case PeOk:
        return "OK";
    case PeTruncated:
        return "TRUNCATED";
    case PeBadMz:
        return "BAD_MZ";
    case PeBadPeSignature:
        return "BAD_PE_SIGNATURE";
    case PeWrongMachine:
        return "WRONG_MACHINE";
    case PeNotPe32:
        return "NOT_PE32";
    case PeNotCui:
        return "NOT_CUI";
    case PeTooManySections:
        return "TOO_MANY_SECTIONS";
    case PeBadSection:
        return "BAD_SECTION";
    case PeBadAlignment:
        return "BAD_ALIGNMENT";
    case PeBadImageSize:
        return "BAD_IMAGE_SIZE";
    case PeBadRva:
        return "BAD_RVA";
    case PeRvaOverflow:
        return "RVA_OVERFLOW";
    case PeSectionOutsideFile:
        return "SECTION_OUTSIDE_FILE";
    case PeSectionOutsideImage:
        return "SECTION_OUTSIDE_IMAGE";
    case PeBadEntryPoint:
        return "BAD_ENTRY_POINT";
    case PePreferredBaseUnavailable:
        return "PREFERRED_BASE_UNAVAILABLE";
    case PeSourceOverlapsImage:
        return "SOURCE_OVERLAPS_IMAGE";
    case PeOutOfMemory:
        return "OUT_OF_MEMORY";
    case PeDllNotFound:
        return "DLL_NOT_FOUND";
    case PeUnknownImport:
        return "UNKNOWN_IMPORT";
    case PeOrdinalImportUnsupported:
        return "ORDINAL_IMPORT_UNSUPPORTED";
    case PeUnterminatedDllName:
        return "UNTERMINATED_DLL_NAME";
    case PeUnterminatedImportName:
        return "UNTERMINATED_IMPORT_NAME";
    case PeTooManyImportDlls:
        return "TOO_MANY_IMPORT_DLLS";
    case PeTooManyImports:
        return "TOO_MANY_IMPORTS";
    case PeTlsUnsupported:
        return "TLS_UNSUPPORTED";
    case PeBadRelocBlock:
        return "BAD_RELOC_BLOCK";
    case PeRelocOutsideImage:
        return "RELOC_OUTSIDE_IMAGE";
    case PeUnsupportedRelocType:
        return "UNSUPPORTED_RELOC_TYPE";
    case PeBadExportDirectory:
        return "BAD_EXPORT_DIRECTORY";
    case PeForwardedExport:
        return "EXPORT_FORWARDED";
    case PeDllInitFailed:
        return "DLL_INIT_FAILED";
    case PeNotDll:
        return "NOT_DLL";
    case PeNotExecutable:
        return "NOT_EXECUTABLE";
    case PeSixteenBit:
        return "SIXTEEN_BIT";
    }

    return "UNKNOWN";
}

pe_error_t pe_validate(const uint8_t *file, uint32_t file_size, pe_image_kind_t kind,
                       PeHeaders *out)
{
    if (file_size > PE_MAX_FILE_SIZE) {
        return PeBadImageSize;
    }

    PeHeaders headers;
    memset(&headers, 0, sizeof(headers));

    pe_error_t error = read_dos_header(file, file_size, &headers);
    if (error != PeOk) {
        return error;
    }

    error = read_file_header(file, file_size, kind, &headers);
    if (error != PeOk) {
        return error;
    }

    error = read_optional_header(file, file_size, kind, &headers);
    if (error != PeOk) {
        return error;
    }

    error = read_data_directories(file, file_size, &headers);
    if (error != PeOk) {
        return error;
    }

    error = check_unsupported_directories(&headers);
    if (error != PeOk) {
        return error;
    }

    error = read_sections(file, file_size, &headers);
    if (error != PeOk) {
        return error;
    }

    error = check_entry_point(&headers, kind);
    if (error != PeOk) {
        return error;
    }

    *out = headers;

    return PeOk;
}
