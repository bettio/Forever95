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
#define IMAGE_SUBSYSTEM_WINDOWS_GUI 2
#define IMAGE_SUBSYSTEM_WINDOWS_CUI 3
#define IMAGE_NUMBEROF_DIRECTORY_ENTRIES 16
#define IMAGE_DIRECTORY_ENTRY_EXPORT 0
#define IMAGE_DIRECTORY_ENTRY_IMPORT 1
#define IMAGE_DIRECTORY_ENTRY_BASERELOC 5
#define IMAGE_DIRECTORY_ENTRY_TLS 9
#define IMAGE_DIRECTORY_ENTRY_IAT 12
#define IMAGE_SIZEOF_SHORT_NAME 8
#define IMAGE_SCN_MEM_EXECUTE 0x20000000U
#define IMAGE_SCN_MEM_READ 0x40000000U
#define IMAGE_SCN_MEM_WRITE 0x80000000U
#define IMAGE_ORDINAL_FLAG32 0x80000000U
#define IMAGE_FILE_RELOCS_STRIPPED 0x0001
#define IMAGE_FILE_DLL 0x2000
#define IMAGE_REL_BASED_ABSOLUTE 0
#define IMAGE_REL_BASED_HIGHLOW 3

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
#define PE_FILE_CHARACTERISTICS_OFFSET 18

#define PE_OPT_MAGIC_OFFSET 0
#define PE_OPT_ADDRESS_OF_ENTRY_POINT_OFFSET 16
#define PE_OPT_IMAGE_BASE_OFFSET 28
#define PE_OPT_SECTION_ALIGNMENT_OFFSET 32
#define PE_OPT_FILE_ALIGNMENT_OFFSET 36
#define PE_OPT_SIZE_OF_IMAGE_OFFSET 56
#define PE_OPT_SIZE_OF_HEADERS_OFFSET 60
#define PE_OPT_MAJOR_SUBSYSTEM_VERSION_OFFSET 48
#define PE_OPT_MINOR_SUBSYSTEM_VERSION_OFFSET 50
#define PE_OPT_SUBSYSTEM_OFFSET 68
#define PE_OPT_SIZE_OF_STACK_RESERVE_OFFSET 72
#define PE_OPT_SIZE_OF_HEAP_RESERVE_OFFSET 80
#define PE_OPT_SIZE_OF_HEAP_COMMIT_OFFSET 84
#define PE_OPT_NUMBER_OF_RVA_AND_SIZES_OFFSET 92
#define PE_OPT_DATA_DIRECTORY_OFFSET 96

#define PE_SECTION_NAME_OFFSET 0
#define PE_SECTION_VIRTUAL_SIZE_OFFSET 8
#define PE_SECTION_VIRTUAL_ADDRESS_OFFSET 12
#define PE_SECTION_SIZE_OF_RAW_DATA_OFFSET 16
#define PE_SECTION_POINTER_TO_RAW_DATA_OFFSET 20
#define PE_SECTION_CHARACTERISTICS_OFFSET 36

#define PE_IMPORT_DESCRIPTOR_SIZE 20
#define PE_IMPORT_ORIGINAL_FIRST_THUNK_OFFSET 0
#define PE_IMPORT_TIME_DATE_STAMP_OFFSET 4
#define PE_IMPORT_NAME_OFFSET 12
#define PE_IMPORT_FIRST_THUNK_OFFSET 16

#define PE_THUNK_SIZE 4

#define PE_EXPORT_DIRECTORY_SIZE 40
#define PE_EXPORT_BASE_OFFSET 16
#define PE_EXPORT_NUMBER_OF_FUNCTIONS_OFFSET 20
#define PE_EXPORT_NUMBER_OF_NAMES_OFFSET 24
#define PE_EXPORT_ADDRESS_OF_FUNCTIONS_OFFSET 28
#define PE_EXPORT_ADDRESS_OF_NAMES_OFFSET 32
#define PE_EXPORT_ADDRESS_OF_NAME_ORDINALS_OFFSET 36
#define PE_EXPORT_FUNCTION_SIZE 4
#define PE_EXPORT_NAME_SIZE 4
#define PE_EXPORT_NAME_ORDINAL_SIZE 2

/* An ordinal is 16 bits wide, so no export table can usefully be longer. */
#define PE_MAX_EXPORTS 65536U

#define PE_BASE_RELOCATION_SIZE 8
#define PE_BASE_RELOCATION_VIRTUAL_ADDRESS_OFFSET 0
#define PE_BASE_RELOCATION_SIZE_OF_BLOCK_OFFSET 4
#define PE_BASE_RELOCATION_ENTRY_SIZE 2
#define PE_IMPORT_BY_NAME_NAME_OFFSET 2

/* Limits from pe-loader-spec.md; anything larger is refused, not truncated. */
#define PE_MAX_SECTIONS 32
#define PE_MAX_IMAGE_SIZE (64U * 1024U * 1024U)
#define PE_MAX_FILE_SIZE (64U * 1024U * 1024U)
#define PE_MAX_IMPORT_DLLS 16
#define PE_MAX_IMPORT_SYMBOLS 1024
#define PE_MAX_IMPORT_NAME_LENGTH 255

/** The DLL the synthetic provider answers for, spelled canonically. */
#define PE_SUPPORTED_DLL_NAME "KERNEL32.DLL"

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
    uint32_t OriginalFirstThunk;
    uint32_t TimeDateStamp;
    uint32_t ForwarderChain;
    uint32_t Name;
    uint32_t FirstThunk;
} IMAGE_IMPORT_DESCRIPTOR;

/*
 * One 32-bit slot that means different things depending on where it is read
 * from and whether the ordinal flag is set; the union names the readings the
 * loader has to tell apart.
 */
typedef union
{
    uint32_t ForwarderString;
    uint32_t Function;
    uint32_t Ordinal;
    uint32_t AddressOfData;
} IMAGE_THUNK_DATA32;

typedef struct
{
    uint16_t Hint;
    uint8_t Name[1];
} IMAGE_IMPORT_BY_NAME;

typedef struct
{
    uint32_t Characteristics;
    uint32_t TimeDateStamp;
    uint16_t MajorVersion;
    uint16_t MinorVersion;
    uint32_t Name;
    uint32_t Base;
    uint32_t NumberOfFunctions;
    uint32_t NumberOfNames;
    uint32_t AddressOfFunctions;
    uint32_t AddressOfNames;
    uint32_t AddressOfNameOrdinals;
} IMAGE_EXPORT_DIRECTORY;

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
_Static_assert(sizeof(IMAGE_IMPORT_DESCRIPTOR) == PE_IMPORT_DESCRIPTOR_SIZE,
               "IMAGE_IMPORT_DESCRIPTOR is 20 bytes on disk");
_Static_assert(sizeof(IMAGE_THUNK_DATA32) == PE_THUNK_SIZE, "a PE32 thunk is 4 bytes on disk");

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
_Static_assert(offsetof(IMAGE_OPTIONAL_HEADER32, MajorSubsystemVersion) ==
                   PE_OPT_MAJOR_SUBSYSTEM_VERSION_OFFSET,
               "MajorSubsystemVersion offset");
_Static_assert(offsetof(IMAGE_OPTIONAL_HEADER32, MinorSubsystemVersion) ==
                   PE_OPT_MINOR_SUBSYSTEM_VERSION_OFFSET,
               "MinorSubsystemVersion offset");
_Static_assert(offsetof(IMAGE_OPTIONAL_HEADER32, Subsystem) == PE_OPT_SUBSYSTEM_OFFSET,
               "Subsystem offset");
_Static_assert(offsetof(IMAGE_OPTIONAL_HEADER32, SizeOfStackReserve) ==
                   PE_OPT_SIZE_OF_STACK_RESERVE_OFFSET,
               "SizeOfStackReserve offset");
_Static_assert(offsetof(IMAGE_OPTIONAL_HEADER32, SizeOfHeapReserve) ==
                   PE_OPT_SIZE_OF_HEAP_RESERVE_OFFSET,
               "SizeOfHeapReserve offset");
_Static_assert(offsetof(IMAGE_OPTIONAL_HEADER32, SizeOfHeapCommit) ==
                   PE_OPT_SIZE_OF_HEAP_COMMIT_OFFSET,
               "SizeOfHeapCommit offset");
_Static_assert(offsetof(IMAGE_OPTIONAL_HEADER32, DataDirectory) == PE_OPT_DATA_DIRECTORY_OFFSET,
               "DataDirectory offset");
_Static_assert(offsetof(IMAGE_SECTION_HEADER, VirtualSize) == PE_SECTION_VIRTUAL_SIZE_OFFSET,
               "VirtualSize offset");
_Static_assert(offsetof(IMAGE_SECTION_HEADER, Characteristics) == PE_SECTION_CHARACTERISTICS_OFFSET,
               "Characteristics offset");
_Static_assert(offsetof(IMAGE_IMPORT_DESCRIPTOR, OriginalFirstThunk) ==
                   PE_IMPORT_ORIGINAL_FIRST_THUNK_OFFSET,
               "OriginalFirstThunk offset");
_Static_assert(offsetof(IMAGE_IMPORT_DESCRIPTOR, TimeDateStamp) == PE_IMPORT_TIME_DATE_STAMP_OFFSET,
               "TimeDateStamp offset");
_Static_assert(offsetof(IMAGE_IMPORT_DESCRIPTOR, Name) == PE_IMPORT_NAME_OFFSET, "Name offset");
_Static_assert(offsetof(IMAGE_IMPORT_DESCRIPTOR, FirstThunk) == PE_IMPORT_FIRST_THUNK_OFFSET,
               "FirstThunk offset");
_Static_assert(offsetof(IMAGE_IMPORT_BY_NAME, Name) == PE_IMPORT_BY_NAME_NAME_OFFSET,
               "the imported name follows the hint");
_Static_assert(sizeof(IMAGE_EXPORT_DIRECTORY) == PE_EXPORT_DIRECTORY_SIZE,
               "IMAGE_EXPORT_DIRECTORY is 40 bytes on disk");
_Static_assert(offsetof(IMAGE_EXPORT_DIRECTORY, Base) == PE_EXPORT_BASE_OFFSET, "Base offset");
_Static_assert(offsetof(IMAGE_EXPORT_DIRECTORY, NumberOfFunctions) ==
                   PE_EXPORT_NUMBER_OF_FUNCTIONS_OFFSET,
               "NumberOfFunctions offset");
_Static_assert(offsetof(IMAGE_EXPORT_DIRECTORY, NumberOfNames) == PE_EXPORT_NUMBER_OF_NAMES_OFFSET,
               "NumberOfNames offset");
_Static_assert(offsetof(IMAGE_EXPORT_DIRECTORY, AddressOfFunctions) ==
                   PE_EXPORT_ADDRESS_OF_FUNCTIONS_OFFSET,
               "AddressOfFunctions offset");
_Static_assert(offsetof(IMAGE_EXPORT_DIRECTORY, AddressOfNames) ==
                   PE_EXPORT_ADDRESS_OF_NAMES_OFFSET,
               "AddressOfNames offset");
_Static_assert(offsetof(IMAGE_EXPORT_DIRECTORY, AddressOfNameOrdinals) ==
                   PE_EXPORT_ADDRESS_OF_NAME_ORDINALS_OFFSET,
               "AddressOfNameOrdinals offset");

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
    PePreferredBaseUnavailable,
    PeSourceOverlapsImage,
    PeOutOfMemory,
    PeDllNotFound,
    PeUnknownImport,
    PeOrdinalImportUnsupported,
    PeUnterminatedDllName,
    PeUnterminatedImportName,
    PeTooManyImportDlls,
    PeTooManyImports,
    PeTlsUnsupported,
    PeBadRelocBlock,
    PeRelocOutsideImage,
    PeUnsupportedRelocType,
    PeBadExportDirectory,
    PeForwardedExport,
    PeDllInitFailed,
    PeNotDll,
    PeNotExecutable,
    PeSixteenBit
} pe_error_t;

/*
 * What the caller is loading. They are held to different rules: a program
 * has to be a console application with an entry point, while a library has to
 * say it is one, may be linked for the GUI subsystem as every Visual C++ 2.0
 * DLL is, and may have no entry point at all (ADR-043). A Windows program is a
 * program that may also be a GUI application, which only a kernel with the GUI
 * accepts.
 */
typedef enum
{
    PeImageExecutable,
    PeImageLibrary,
    PeImageWindowsExecutable
} pe_image_kind_t;

/**
 * @brief Supplies the address an import resolves to
 *
 * The loader does not own the export table; the Win32 layer does, and passes
 * one of these in (pe-loader-spec.md section 13). Which DLLs exist, and
 * whether a DLL can be imported from by ordinal, is the resolver's decision
 * too, so the walk refuses neither on its own (ADR-043); it refuses only a
 * bound IAT read for ordinals, whose entries are addresses.
 *
 * @param context Whatever the caller passed to pe_resolve_imports
 * @param dll_name NUL-terminated DLL name exactly as the image spells it
 * @param symbol_name NUL-terminated undecorated symbol name, or NULL for an
 * import by ordinal
 * @param ordinal The ordinal when symbol_name is NULL
 * @param[out] address_out Receives the address to write into the IAT
 * @return PeOk, or why the import cannot be satisfied: PeDllNotFound,
 * PeUnknownImport, PeOrdinalImportUnsupported or another loader error
 */
typedef pe_error_t (*pe_resolver_t)(void *context, const char *dll_name, const char *symbol_name,
                                    uint32_t ordinal, uint32_t *address_out);

/*
 * What resolution leaves behind. The two names are the ones most recently
 * read out of the image, so on a rejection they are the ones it refers to --
 * which is what PE_ERROR: UNKNOWN_IMPORT KERNEL32.DLL!CreateFileA carries. An
 * import by ordinal is recorded as "#" and the ordinal in decimal.
 * Too large for the kernel stack, so callers keep one in .bss.
 */
typedef struct
{
    uint32_t dll_count;
    uint32_t symbol_count;
    char dll_name[PE_MAX_IMPORT_NAME_LENGTH + 1];
    char symbol_name[PE_MAX_IMPORT_NAME_LENGTH + 1];
} PeImportSummary;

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
    /* What a thread's stack and the process heap reserve, and the heap commits at first; only an
     * EXE's count. */
    uint32_t size_of_stack_reserve;
    uint32_t size_of_heap_reserve;
    uint32_t size_of_heap_commit;
    uint32_t number_of_rva_and_sizes;
    IMAGE_DATA_DIRECTORY data_directory[IMAGE_NUMBEROF_DIRECTORY_ENTRIES];
    PeSection sections[PE_MAX_SECTIONS];
    size_t sections_len;
    uint16_t machine;
    uint16_t number_of_sections;
    uint16_t optional_header_size;
    uint16_t characteristics;
    uint16_t magic;
    uint16_t subsystem;
    /* The Windows the program was linked for, which GetProcessVersion answers. */
    uint16_t major_subsystem_version;
    uint16_t minor_subsystem_version;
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
 * @param kind Whether a program or a DLL is expected
 * @param[out] out Receives the parsed headers, untouched on failure
 * @return PeOk, or the reason the image was refused
 */
pe_error_t pe_validate(const uint8_t *file, uint32_t file_size, pe_image_kind_t kind,
                       PeHeaders *out);

/**
 * @brief The specification's serial payload for an error
 *
 * @return An uppercase token such as "BAD_MZ", never NULL
 */
const char *pe_error_text(pe_error_t error);

/**
 * @brief Bytes a section takes in memory
 *
 * Its virtual size, or its raw size where the linker left the virtual one 0,
 * as Watcom's and older Microsoft ones do.
 */
uint32_t pe_section_memory_size(const PeSection *section);

/**
 * @brief Bytes of a section that are copied from the file
 *
 * ADR-009: SizeOfRawData is rounded up to FileAlignment by real linkers, so a
 * literal copy of it overruns into the next section. The size in memory wins
 * when it is smaller. A section with no place in the file (PointerToRawData
 * 0) has nothing to copy, whatever raw size it gives: older linkers give .bss
 * its size there, and Windows 95 reads none of it (PROVISIONAL).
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

/**
 * @brief Walk the import directory and patch the IAT in place
 *
 * Operates on the mapped image rather than the file, because that is the only
 * place the import structures are contiguous at the RVAs that refer to them.
 * Nothing is dereferenced that has not first been shown to lie inside the
 * image, and a name that is not terminated inside the image is a rejection
 * rather than a read past the end.
 *
 * @param headers Parsed headers describing the image
 * @param image Start of the mapped image
 * @param image_size Bytes available there, which must be SizeOfImage
 * @param resolver Supplies the address for each import
 * @param context Passed to the resolver unchanged
 * @param[out] out Receives the counts, and the name that failed if one did
 * @return PeOk, or the reason the imports could not be resolved, the
 * resolver's own error included
 */
pe_error_t pe_resolve_imports(const PeHeaders *headers, void *image, uint32_t image_size,
                              pe_resolver_t resolver, void *context, PeImportSummary *out);

/**
 * @brief Whether the image can be loaded anywhere but its preferred base
 *
 * It needs both a relocation table and the absence of the flag that says the
 * table was stripped. An image with neither is only ever correct at ImageBase,
 * and so is one that has a table but disowns it (ADR-036).
 */
/**
 * @brief Called with each DLL a file's import directory names, in its order
 *
 * @return false to stop the walk there
 */
typedef bool (*pe_import_name_t)(void *context, const char *dll_name);

/**
 * @brief The DLLs a file imports from, read from the file's own bytes
 *
 * For a file not yet mapped: each RVA is found in the section whose raw
 * bytes hold it, or in the headers below the first section. The walk ends at
 * the all-zero descriptor, as pe_resolve_imports's does.
 *
 * @param headers What pe_validate read of the same file
 * @return PeOk, PeBadRva for a descriptor or name no raw bytes hold,
 *         PeUnterminatedDllName or PeTooManyImportDlls
 */
pe_error_t pe_import_names(const PeHeaders *headers, const uint8_t *file, uint32_t file_size,
                           pe_import_name_t each, void *context);

bool pe_is_relocatable(const PeHeaders *headers);

/**
 * @brief Rebase a mapped image to the address it was actually loaded at
 *
 * The whole relocation table is checked before a single byte is changed, so a
 * table that is refused leaves the image exactly as the mapper built it. The
 * mapped header is left alone, so its ImageBase still names the preferred base,
 * as it does on Windows 95 (ADR-036). Nothing is done when the image is where
 * it asked to be.
 *
 * @param headers Parsed headers describing the image, with the preferred base
 * @param image Start of the mapped image
 * @param image_size Bytes available there, which must be SizeOfImage
 * @param load_base Address the image was mapped at
 * @pre load_base differs from the preferred base only if pe_is_relocatable
 * @return PeOk, or the reason the relocation table was refused
 */
pe_error_t pe_relocate_image(const PeHeaders *headers, void *image, uint32_t image_size,
                             uint32_t load_base);

/*
 * An export table that has been checked from end to end, so a lookup can
 * follow its RVAs without checking each one again. Offsets, not pointers,
 * because it describes a mapped image that the caller owns.
 */
typedef struct
{
    uint32_t directory_rva;
    uint32_t directory_size;
    uint32_t ordinal_base;
    uint32_t functions_len;
    uint32_t names_len;
    uint32_t functions_rva;
    uint32_t names_rva;
    uint32_t name_ordinals_rva;
} PeExports;

typedef enum
{
    PeExportFound,
    PeExportMissing,
    PeExportForwarded
} pe_export_lookup_t;

/**
 * @brief Check a mapped image's export directory before anything looks in it
 *
 * Every table the directory names has to lie inside the image, every name
 * ordinal has to index the function table, every name has to end inside the
 * image, and every function RVA has to be inside it or 0. An image without an
 * export directory has an empty table, which is not an error (ADR-043).
 *
 * @param directory The image's export data directory entry
 * @param image Start of the mapped image
 * @param image_size SizeOfImage
 * @param[out] out The checked table, valid only on PeOk
 * @return PeOk, or PeBadExportDirectory
 */
pe_error_t pe_exports_read(IMAGE_DATA_DIRECTORY directory, const void *image, uint32_t image_size,
                           PeExports *out);

/**
 * @brief Find an export by name
 *
 * The name table is sorted, which the format requires, so the search is binary
 * and compares bytes, case included. An unsorted table is not detected; it
 * simply fails to find names, as it would on Windows.
 *
 * @param exports A table pe_exports_read accepted for this image
 * @param image Start of the mapped image
 * @param name NUL-terminated name to look for
 * @param[out] rva_out The export's RVA when it is found
 * @return PeExportFound, PeExportMissing, or PeExportForwarded when the RVA
 * names a forwarder string rather than code or data
 */
pe_export_lookup_t pe_exports_find_name(const PeExports *exports, const void *image,
                                        const char *name, uint32_t *rva_out);

/**
 * @brief Find an export by ordinal
 *
 * @param exports A table pe_exports_read accepted for this image
 * @param image Start of the mapped image
 * @param ordinal The ordinal as a caller spells it, before the table's Base is
 * taken off
 * @param[out] rva_out The export's RVA when it is found
 * @return PeExportFound, PeExportMissing for an ordinal outside the table or a
 * gap in it, or PeExportForwarded
 */
pe_export_lookup_t pe_exports_find_ordinal(const PeExports *exports, const void *image,
                                           uint32_t ordinal, uint32_t *rva_out);

#ifdef __cplusplus
}
#endif

#endif /* _FORMAT_H_ */
