/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "format.h"
#include "libk.h"

/*
 * Every read below goes through one of these. The import structures point at
 * each other by RVA, so an image that has been tampered with can aim any of
 * them anywhere; refusing to read outside the image is what keeps the walk
 * from turning a bad file into a wild pointer.
 */
static bool read_u32_at_rva(const uint8_t *image, uint32_t image_size, uint32_t rva, uint32_t *out)
{
    if ((uint64_t) rva + sizeof(uint32_t) > image_size) {
        return false;
    }

    memcpy(out, image + rva, sizeof(uint32_t));

    return true;
}

static bool write_u32_at_rva(uint8_t *image, uint32_t image_size, uint32_t rva, uint32_t value)
{
    if ((uint64_t) rva + sizeof(uint32_t) > image_size) {
        return false;
    }

    memcpy(image + rva, &value, sizeof(uint32_t));

    return true;
}

/*
 * A name is only a name if it ends before the image does. The length limit is
 * the specification's, and a string that reaches either bound is rejected
 * rather than truncated, because a truncated name would silently resolve to
 * the wrong export.
 */
static bool copy_name_at_rva(const uint8_t *image, uint32_t image_size, uint32_t rva, char *out,
                             size_t out_size)
{
    if (rva >= image_size) {
        return false;
    }

    size_t available = image_size - rva;

    for (size_t i = 0; i < available && i < out_size; i++) {
        out[i] = (char) image[rva + i];

        if (out[i] == '\0') {
            return true;
        }
    }

    return false;
}

/*
 * OriginalFirstThunk is the lookup table whenever it is present. Where it is
 * absent the IAT itself still holds name descriptors in an unbound image, so
 * it can be read for names as well -- but only after each entry has been shown
 * to be a usable descriptor. pe-loader-spec.md section 15 is explicit that an
 * image whose names cannot be reconstructed safely is refused rather than
 * dereferenced on the chance that the values are RVAs. A bound one, whose
 * descriptor carries a time stamp, holds addresses there instead: as a
 * KERNEL32 address reads as an ordinal, and KERNEL32 now has Windows 95's,
 * such an entry would bind by chance to whatever its low half numbers, so it
 * is refused before anything is resolved.
 */
static pe_error_t resolve_one_dll(uint8_t *image, uint32_t image_size, uint32_t lookup_rva,
                                  uint32_t iat_rva, bool bound_iat, pe_resolver_t resolver,
                                  void *context, PeImportSummary *out)
{
    for (uint32_t index = 0;; index++) {
        uint32_t thunk_rva = lookup_rva + index * PE_THUNK_SIZE;
        uint32_t entry;

        if (!read_u32_at_rva(image, image_size, thunk_rva, &entry)) {
            return PeBadRva;
        }

        if (entry == 0) {
            return PeOk;
        }

        if (out->symbol_count >= PE_MAX_IMPORT_SYMBOLS) {
            return PeTooManyImports;
        }

        const char *symbol = out->symbol_name;
        uint32_t ordinal = 0;

        /*
         * Whether a DLL may be imported from by ordinal is the resolver's call;
         * only the low sixteen bits are the ordinal, as Windows reads them.
         */
        if ((entry & IMAGE_ORDINAL_FLAG32) != 0) {
            ordinal = entry & 0xFFFFU;
            symbol = NULL;
            out->symbol_name[0] = '#';
            libk_u32_to_dec(ordinal, &out->symbol_name[1]);
            if (bound_iat) {
                return PeOrdinalImportUnsupported;
            }
        } else {
            uint64_t name_rva = (uint64_t) entry + PE_IMPORT_BY_NAME_NAME_OFFSET;

            if (name_rva > image_size) {
                return PeBadRva;
            }

            if (!copy_name_at_rva(image, image_size, (uint32_t) name_rva, out->symbol_name,
                                  sizeof(out->symbol_name))) {
                return PeUnterminatedImportName;
            }
        }

        uint32_t address;
        pe_error_t error = resolver(context, out->dll_name, symbol, ordinal, &address);
        if (error != PeOk) {
            return error;
        }

        if (!write_u32_at_rva(image, image_size, iat_rva + index * PE_THUNK_SIZE, address)) {
            return PeBadRva;
        }

        out->symbol_count++;
    }
}

/* Where an RVA's byte is in the file: in the headers, or in a section's raw bytes. */
static bool file_offset_of(const PeHeaders *headers, uint32_t rva, uint32_t *offset_out)
{
    if (rva < headers->size_of_headers) {
        *offset_out = rva;
        return true;
    }

    for (size_t i = 0; i < headers->sections_len; i++) {
        const PeSection *section = &headers->sections[i];

        if (rva >= section->virtual_address &&
            rva - section->virtual_address < section->size_of_raw_data) {
            *offset_out = section->pointer_to_raw_data + (rva - section->virtual_address);
            return true;
        }
    }

    return false;
}

pe_error_t pe_import_names(const PeHeaders *headers, const uint8_t *file, uint32_t file_size,
                           pe_import_name_t each, void *context)
{
    IMAGE_DATA_DIRECTORY directory = headers->data_directory[IMAGE_DIRECTORY_ENTRY_IMPORT];

    if (directory.VirtualAddress == 0 || directory.Size == 0) {
        return PeOk;
    }

    for (uint32_t dll_index = 0;; dll_index++) {
        if (dll_index >= PE_MAX_IMPORT_DLLS) {
            return PeTooManyImportDlls;
        }

        uint64_t descriptor_rva =
            (uint64_t) directory.VirtualAddress + (uint64_t) dll_index * PE_IMPORT_DESCRIPTOR_SIZE;
        uint32_t base;
        uint32_t original_first_thunk;
        uint32_t name_rva;
        uint32_t first_thunk;
        uint32_t name_at;
        char name[PE_MAX_IMPORT_NAME_LENGTH + 1];

        if (descriptor_rva > 0xFFFFFFFFU ||
            !file_offset_of(headers, (uint32_t) descriptor_rva, &base) ||
            !read_u32_at_rva(file, file_size, base + PE_IMPORT_ORIGINAL_FIRST_THUNK_OFFSET,
                             &original_first_thunk) ||
            !read_u32_at_rva(file, file_size, base + PE_IMPORT_NAME_OFFSET, &name_rva) ||
            !read_u32_at_rva(file, file_size, base + PE_IMPORT_FIRST_THUNK_OFFSET, &first_thunk)) {
            return PeBadRva;
        }

        if (original_first_thunk == 0 && name_rva == 0 && first_thunk == 0) {
            return PeOk;
        }

        if (!file_offset_of(headers, name_rva, &name_at)) {
            return PeBadRva;
        }
        if (!copy_name_at_rva(file, file_size, name_at, name, sizeof(name))) {
            return PeUnterminatedDllName;
        }
        if (!each(context, name)) {
            return PeOk;
        }
    }
}

pe_error_t pe_resolve_imports(const PeHeaders *headers, void *image, uint32_t image_size,
                              pe_resolver_t resolver, void *context, PeImportSummary *out)
{
    memset(out, 0, sizeof(*out));

    if (headers->size_of_image != image_size) {
        return PeBadImageSize;
    }

    IMAGE_DATA_DIRECTORY directory = headers->data_directory[IMAGE_DIRECTORY_ENTRY_IMPORT];

    if (directory.VirtualAddress == 0 || directory.Size == 0) {
        return PeOk;
    }

    uint8_t *bytes = (uint8_t *) image;

    for (uint32_t dll_index = 0;; dll_index++) {
        if (dll_index >= PE_MAX_IMPORT_DLLS) {
            return PeTooManyImportDlls;
        }

        /*
         * The descriptor array is bounded by the image rather than by the
         * directory's own Size, which linkers set inconsistently, and ends at
         * the all-zero descriptor the format requires.
         */
        uint64_t descriptor_rva =
            (uint64_t) directory.VirtualAddress + (uint64_t) dll_index * PE_IMPORT_DESCRIPTOR_SIZE;

        if (descriptor_rva + PE_IMPORT_DESCRIPTOR_SIZE > image_size) {
            return PeBadRva;
        }

        uint32_t base = (uint32_t) descriptor_rva;
        uint32_t original_first_thunk;
        uint32_t time_date_stamp;
        uint32_t name_rva;
        uint32_t first_thunk;

        if (!read_u32_at_rva(bytes, image_size, base + PE_IMPORT_ORIGINAL_FIRST_THUNK_OFFSET,
                             &original_first_thunk) ||
            !read_u32_at_rva(bytes, image_size, base + PE_IMPORT_TIME_DATE_STAMP_OFFSET,
                             &time_date_stamp) ||
            !read_u32_at_rva(bytes, image_size, base + PE_IMPORT_NAME_OFFSET, &name_rva) ||
            !read_u32_at_rva(bytes, image_size, base + PE_IMPORT_FIRST_THUNK_OFFSET,
                             &first_thunk)) {
            return PeBadRva;
        }

        if (original_first_thunk == 0 && name_rva == 0 && first_thunk == 0) {
            return PeOk;
        }

        if (!copy_name_at_rva(bytes, image_size, name_rva, out->dll_name, sizeof(out->dll_name))) {
            return PeUnterminatedDllName;
        }

        if (first_thunk == 0) {
            return PeBadRva;
        }

        uint32_t lookup_rva = (original_first_thunk != 0) ? original_first_thunk : first_thunk;
        bool bound_iat = original_first_thunk == 0 && time_date_stamp != 0;

        pe_error_t error = resolve_one_dll(bytes, image_size, lookup_rva, first_thunk, bound_iat,
                                           resolver, context, out);

        if (error != PeOk) {
            return error;
        }

        out->dll_count++;
    }
}
