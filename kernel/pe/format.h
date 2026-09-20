/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: the IMAGE_ constants and structures below mirror on-disk
 * Windows layouts, so they keep the Windows spelling of the format they
 * describe (ADR-016). Everything the kernel owns follows the house style.
 */

#ifndef _FORMAT_H_
#define _FORMAT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#define IMAGE_DOS_SIGNATURE 0x5A4D
#define IMAGE_NT_SIGNATURE 0x00004550
#define IMAGE_FILE_MACHINE_I386 0x014C
#define IMAGE_NT_OPTIONAL_HDR32_MAGIC 0x010B
#define IMAGE_NT_OPTIONAL_HDR64_MAGIC 0x020B
#define IMAGE_SUBSYSTEM_WINDOWS_CUI 3
#define IMAGE_NUMBEROF_DIRECTORY_ENTRIES 16
#define IMAGE_DIRECTORY_ENTRY_IMPORT 1
#define IMAGE_DIRECTORY_ENTRY_BASERELOC 5
#define IMAGE_DIRECTORY_ENTRY_TLS 9
#define IMAGE_SIZEOF_SHORT_NAME 8
#define IMAGE_SCN_MEM_EXECUTE 0x20000000U
#define IMAGE_SCN_MEM_READ 0x40000000U
#define IMAGE_SCN_MEM_WRITE 0x80000000U

/* Offsets read out of the file, tied to the layouts below by static assert. */
#define PE_DOS_LFANEW_OFFSET 0x3C
#define PE_DOS_HEADER_SIZE 0x40
#define PE_SIGNATURE_SIZE 4
#define PE_FILE_HEADER_SIZE 20
#define PE_OPTIONAL_HEADER32_SIZE 224
#define PE_SECTION_HEADER_SIZE 40

#define PE_FILE_MACHINE_OFFSET 0
#define PE_FILE_NUMBER_OF_SECTIONS_OFFSET 2
#define PE_FILE_SIZE_OF_OPTIONAL_HEADER_OFFSET 16

#define PE_OPT_MAGIC_OFFSET 0
#define PE_OPT_ADDRESS_OF_ENTRY_POINT_OFFSET 16
#define PE_OPT_IMAGE_BASE_OFFSET 28
#define PE_OPT_SECTION_ALIGNMENT_OFFSET 32
#define PE_OPT_FILE_ALIGNMENT_OFFSET 36
#define PE_OPT_SIZE_OF_IMAGE_OFFSET 56
#define PE_OPT_SIZE_OF_HEADERS_OFFSET 60
#define PE_OPT_SUBSYSTEM_OFFSET 68
#define PE_OPT_NUMBER_OF_RVA_AND_SIZES_OFFSET 92
#define PE_OPT_DATA_DIRECTORY_OFFSET 96

#define PE_SECTION_NAME_OFFSET 0
#define PE_SECTION_VIRTUAL_SIZE_OFFSET 8
#define PE_SECTION_VIRTUAL_ADDRESS_OFFSET 12
#define PE_SECTION_SIZE_OF_RAW_DATA_OFFSET 16
#define PE_SECTION_POINTER_TO_RAW_DATA_OFFSET 20
#define PE_SECTION_CHARACTERISTICS_OFFSET 36

/* Limits from pe-loader-spec.md; anything larger is refused, not truncated. */
#define PE_MAX_SECTIONS 32
#define PE_MAX_IMAGE_SIZE (64U * 1024U * 1024U)
#define PE_MAX_FILE_SIZE (64U * 1024U * 1024U)

typedef struct
{
    uint32_t VirtualAddress;
    uint32_t Size;
} IMAGE_DATA_DIRECTORY;

typedef struct
{
    uint16_t Machine;
    uint16_t NumberOfSections;
    uint32_t TimeDateStamp;
    uint32_t PointerToSymbolTable;
    uint32_t NumberOfSymbols;
    uint16_t SizeOfOptionalHeader;
    uint16_t Characteristics;
} IMAGE_FILE_HEADER;

typedef struct
{
    uint16_t Magic;
    uint8_t MajorLinkerVersion;
    uint8_t MinorLinkerVersion;
    uint32_t SizeOfCode;
    uint32_t SizeOfInitializedData;
    uint32_t SizeOfUninitializedData;
    uint32_t AddressOfEntryPoint;
    uint32_t BaseOfCode;
    uint32_t BaseOfData;
    uint32_t ImageBase;
    uint32_t SectionAlignment;
    uint32_t FileAlignment;
    uint16_t MajorOperatingSystemVersion;
    uint16_t MinorOperatingSystemVersion;
    uint16_t MajorImageVersion;
    uint16_t MinorImageVersion;
    uint16_t MajorSubsystemVersion;
    uint16_t MinorSubsystemVersion;
    uint32_t Win32VersionValue;
    uint32_t SizeOfImage;
    uint32_t SizeOfHeaders;
    uint32_t CheckSum;
    uint16_t Subsystem;
    uint16_t DllCharacteristics;
    uint32_t SizeOfStackReserve;
    uint32_t SizeOfStackCommit;
    uint32_t SizeOfHeapReserve;
    uint32_t SizeOfHeapCommit;
    uint32_t LoaderFlags;
    uint32_t NumberOfRvaAndSizes;
    IMAGE_DATA_DIRECTORY DataDirectory[IMAGE_NUMBEROF_DIRECTORY_ENTRIES];
} IMAGE_OPTIONAL_HEADER32;

typedef struct
{
    uint8_t Name[IMAGE_SIZEOF_SHORT_NAME];
    uint32_t VirtualSize;
    uint32_t VirtualAddress;
    uint32_t SizeOfRawData;
    uint32_t PointerToRawData;
    uint32_t PointerToRelocations;
    uint32_t PointerToLinenumbers;
    uint16_t NumberOfRelocations;
    uint16_t NumberOfLinenumbers;
    uint32_t Characteristics;
} IMAGE_SECTION_HEADER;

/*
 * The parser never overlays these on file bytes (AVMCCS-M004); it reads
 * fields by offset. They are declared so the offsets it reads can be checked
 * against a layout rather than trusted.
 */
_Static_assert(sizeof(IMAGE_DATA_DIRECTORY) == 8, "IMAGE_DATA_DIRECTORY is 8 bytes on disk");
_Static_assert(sizeof(IMAGE_FILE_HEADER) == PE_FILE_HEADER_SIZE,
               "IMAGE_FILE_HEADER is 20 bytes on disk");
_Static_assert(sizeof(IMAGE_OPTIONAL_HEADER32) == PE_OPTIONAL_HEADER32_SIZE,
               "IMAGE_OPTIONAL_HEADER32 is 224 bytes on disk");
_Static_assert(sizeof(IMAGE_SECTION_HEADER) == PE_SECTION_HEADER_SIZE,
               "IMAGE_SECTION_HEADER is 40 bytes on disk");

_Static_assert(offsetof(IMAGE_FILE_HEADER, Machine) == PE_FILE_MACHINE_OFFSET, "Machine offset");
_Static_assert(offsetof(IMAGE_FILE_HEADER, NumberOfSections) == PE_FILE_NUMBER_OF_SECTIONS_OFFSET,
               "NumberOfSections offset");
_Static_assert(offsetof(IMAGE_FILE_HEADER, SizeOfOptionalHeader) ==
                   PE_FILE_SIZE_OF_OPTIONAL_HEADER_OFFSET,
               "SizeOfOptionalHeader offset");
_Static_assert(offsetof(IMAGE_OPTIONAL_HEADER32, Magic) == PE_OPT_MAGIC_OFFSET, "Magic offset");
_Static_assert(offsetof(IMAGE_OPTIONAL_HEADER32, AddressOfEntryPoint) ==
                   PE_OPT_ADDRESS_OF_ENTRY_POINT_OFFSET,
               "AddressOfEntryPoint offset");
_Static_assert(offsetof(IMAGE_OPTIONAL_HEADER32, ImageBase) == PE_OPT_IMAGE_BASE_OFFSET,
               "ImageBase offset");
_Static_assert(offsetof(IMAGE_OPTIONAL_HEADER32, SizeOfImage) == PE_OPT_SIZE_OF_IMAGE_OFFSET,
               "SizeOfImage offset");
_Static_assert(offsetof(IMAGE_OPTIONAL_HEADER32, SizeOfHeaders) == PE_OPT_SIZE_OF_HEADERS_OFFSET,
               "SizeOfHeaders offset");
_Static_assert(offsetof(IMAGE_OPTIONAL_HEADER32, Subsystem) == PE_OPT_SUBSYSTEM_OFFSET,
               "Subsystem offset");
_Static_assert(offsetof(IMAGE_OPTIONAL_HEADER32, DataDirectory) == PE_OPT_DATA_DIRECTORY_OFFSET,
               "DataDirectory offset");
_Static_assert(offsetof(IMAGE_SECTION_HEADER, VirtualSize) == PE_SECTION_VIRTUAL_SIZE_OFFSET,
               "VirtualSize offset");
_Static_assert(offsetof(IMAGE_SECTION_HEADER, Characteristics) == PE_SECTION_CHARACTERISTICS_OFFSET,
               "Characteristics offset");

typedef enum
{
    PeOk,
    PeTruncated,
    PeBadMz,
    PeBadPeSignature,
    PeWrongMachine,
    PeNotPe32,
    PeNotCui,
    PeTooManySections,
    PeBadSection,
    PeBadAlignment,
    PeBadImageSize,
    PeBadRva,
    PeRvaOverflow,
    PeSectionOutsideFile,
    PeSectionOutsideImage,
    PeBadEntryPoint,
    PeImageNotRam,
    PePreferredBaseUnavailable,
    PeSourceOverlapsImage,
    PeOutOfMemory
} pe_error_t;

typedef struct
{
    char name[IMAGE_SIZEOF_SHORT_NAME + 1];
    uint32_t virtual_size;
    uint32_t virtual_address;
    uint32_t size_of_raw_data;
    uint32_t pointer_to_raw_data;
    uint32_t characteristics;
} PeSection;

typedef struct
{
    uint32_t pe_header_offset;
    uint32_t address_of_entry_point;
    uint32_t image_base;
    uint32_t section_alignment;
    uint32_t file_alignment;
    uint32_t size_of_image;
    uint32_t size_of_headers;
    uint32_t number_of_rva_and_sizes;
    IMAGE_DATA_DIRECTORY data_directory[IMAGE_NUMBEROF_DIRECTORY_ENTRIES];
    PeSection sections[PE_MAX_SECTIONS];
    size_t sections_len;
    uint16_t machine;
    uint16_t number_of_sections;
    uint16_t optional_header_size;
    uint16_t magic;
    uint16_t subsystem;
} PeHeaders;

/**
 * @brief Parse and validate the headers of a PE32 image
 *
 * Nothing is trusted because it is present in the file: every offset, size
 * and address is bounds checked against the file, and every sum is checked
 * for overflow before it is used.
 *
 * @param file Raw file bytes, not retained
 * @param file_size Bytes available at file
 * @param[out] out Receives the parsed headers, untouched on failure
 * @return PeOk, or the reason the image was refused
 */
pe_error_t pe_validate(const uint8_t *file, uint32_t file_size, PeHeaders *out);

/**
 * @brief The specification's serial payload for an error
 *
 * @return An uppercase token such as "BAD_MZ", never NULL
 */
const char *pe_error_text(pe_error_t error);

/**
 * @brief Bytes of a section that are copied from the file
 *
 * ADR-009: SizeOfRawData is rounded up to FileAlignment by real linkers, so a
 * literal copy of it overruns into the next section. The virtual size wins
 * when it is smaller and non-zero.
 */
uint32_t pe_section_copy_size(const PeSection *section);

/**
 * @brief Find a section by name, or NULL
 */
const PeSection *pe_find_section(const PeHeaders *headers, const char *name);

/**
 * @brief Build the in-memory image from the file
 *
 * The destination is zeroed for its whole length before anything is copied,
 * so every byte the file does not account for reads as zero: the tails of
 * sections whose virtual size exceeds their raw data, and uninitialised
 * sections that have no raw data at all.
 *
 * @param headers Parsed headers describing file
 * @param file Raw file bytes
 * @param file_size Bytes available at file
 * @param destination Start of the image, which the caller has reserved
 * @param destination_size Bytes available there, which must be SizeOfImage
 * @pre file and destination must not overlap
 * @return PeOk, or the reason the image could not be built
 */
pe_error_t pe_map_image(const PeHeaders *headers, const uint8_t *file, uint32_t file_size,
                        void *destination, uint32_t destination_size);

#ifdef __cplusplus
}
#endif

#endif /* _FORMAT_H_ */
