/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "format.h"
#include "libk.h"

#define IMAGE_SIZE 0x4000

#define DESCRIPTORS_RVA 0x1000
#define NAMES_RVA 0x1400
#define LOOKUP_RVA 0x1800
#define IAT_RVA 0x1C00

#define RESOLVED_EXIT_PROCESS 0xDEAD0001U
#define RESOLVED_WRITE_FILE 0xDEAD0002U

/*
 * The walker reads a mapped image, so the fixture is an image rather than a
 * file: the structures point at each other by RVA and are only contiguous
 * once mapping has happened. Building one here is what lets the malformed
 * cases exist at all, since no linker emits a name that never terminates.
 */
typedef struct
{
    uint8_t bytes[IMAGE_SIZE];
    PeHeaders headers;
    uint32_t next_name_rva;
} ImportImage;

static void put_u32(ImportImage *image, uint32_t rva, uint32_t value)
{
    memcpy(image->bytes + rva, &value, sizeof(value));
}

static uint32_t read_u32(const ImportImage *image, uint32_t rva)
{
    uint32_t value;
    memcpy(&value, image->bytes + rva, sizeof(value));

    return value;
}

static void build_empty(ImportImage *image)
{
    memset(image, 0, sizeof(*image));

    image->headers.size_of_image = IMAGE_SIZE;
    image->headers.data_directory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress = DESCRIPTORS_RVA;
    image->headers.data_directory[IMAGE_DIRECTORY_ENTRY_IMPORT].Size = PE_IMPORT_DESCRIPTOR_SIZE;
    image->next_name_rva = NAMES_RVA;
}

static uint32_t put_string(ImportImage *image, const char *text)
{
    uint32_t rva = image->next_name_rva;

    memcpy(image->bytes + rva, text, strlen(text) + 1);
    image->next_name_rva += (uint32_t) strlen(text) + 1;

    return rva;
}

/* An IMAGE_IMPORT_BY_NAME is a hint followed by the name it hints at. */
static uint32_t put_import_by_name(ImportImage *image, const char *name)
{
    uint32_t rva = image->next_name_rva;

    image->bytes[rva] = 0;
    image->bytes[rva + 1] = 0;
    memcpy(image->bytes + rva + PE_IMPORT_BY_NAME_NAME_OFFSET, name, strlen(name) + 1);
    image->next_name_rva += PE_IMPORT_BY_NAME_NAME_OFFSET + (uint32_t) strlen(name) + 1;

    return rva;
}

static void put_descriptor(ImportImage *image, uint32_t index, uint32_t lookup, uint32_t name,
                           uint32_t iat)
{
    uint32_t at = DESCRIPTORS_RVA + index * PE_IMPORT_DESCRIPTOR_SIZE;

    put_u32(image, at + PE_IMPORT_ORIGINAL_FIRST_THUNK_OFFSET, lookup);
    put_u32(image, at + PE_IMPORT_NAME_OFFSET, name);
    put_u32(image, at + PE_IMPORT_FIRST_THUNK_OFFSET, iat);
}

/*
 * One DLL importing ExitProcess and WriteFile by name, with a separate lookup
 * table -- the shape an unbound image linked today actually has.
 */
static void build_kernel32(ImportImage *image)
{
    build_empty(image);

    uint32_t dll = put_string(image, "KERNEL32.dll");
    uint32_t exit_process = put_import_by_name(image, "ExitProcess");
    uint32_t write_file = put_import_by_name(image, "WriteFile");

    put_u32(image, LOOKUP_RVA, exit_process);
    put_u32(image, LOOKUP_RVA + PE_THUNK_SIZE, write_file);
    put_u32(image, IAT_RVA, exit_process);
    put_u32(image, IAT_RVA + PE_THUNK_SIZE, write_file);

    put_descriptor(image, 0, LOOKUP_RVA, dll, IAT_RVA);
}

/* Recorded so a test can assert the walker hands the DLL name over at all. */
static char resolver_dll[64];
static void *resolver_context;

#define CONTEXT_TOKEN ((void *) 0x5EED)
#define ORDINAL_DLL_NAME "ORDINALS.DLL"
#define RESOLVED_ORDINAL 0x00C0DE07U

/*
 * Stands in for the module registry: KERNEL32 by name only, folding case as
 * the registry does, one DLL that answers ordinal 7, and nothing else. The
 * walk decides none of this since ADR-043, so these are the refusals it has
 * to pass on unchanged.
 */
static pe_error_t resolve(void *context, const char *dll_name, const char *symbol_name,
                          uint32_t ordinal, uint32_t *address_out)
{
    size_t length = strlen(dll_name);

    if (length >= sizeof(resolver_dll)) {
        length = sizeof(resolver_dll) - 1;
    }

    memcpy(resolver_dll, dll_name, length);
    resolver_dll[length] = '\0';
    resolver_context = context;

    if (libk_strcasecmp(dll_name, ORDINAL_DLL_NAME) == 0) {
        if (symbol_name == NULL && ordinal == 7) {
            *address_out = RESOLVED_ORDINAL;
            return PeOk;
        }
        return PeUnknownImport;
    }

    if (libk_strcasecmp(dll_name, "KERNEL32.DLL") != 0) {
        return PeDllNotFound;
    }

    if (symbol_name == NULL) {
        return PeOrdinalImportUnsupported;
    }

    if (strcmp(symbol_name, "ExitProcess") == 0) {
        *address_out = RESOLVED_EXIT_PROCESS;
        return PeOk;
    }

    if (strcmp(symbol_name, "WriteFile") == 0) {
        *address_out = RESOLVED_WRITE_FILE;
        return PeOk;
    }

    return PeUnknownImport;
}

static pe_error_t run(ImportImage *image, PeImportSummary *summary)
{
    return pe_resolve_imports(&image->headers, image->bytes, IMAGE_SIZE, resolve, CONTEXT_TOKEN,
                              summary);
}

static void expect_error(const char *what, ImportImage *image, pe_error_t expected)
{
    PeImportSummary summary;
    pe_error_t error = run(image, &summary);

    if (error != expected) {
        host_expect_string(what, pe_error_text(error), pe_error_text(expected));
    }
}

static void test_resolves_by_name(void)
{
    ImportImage image;
    PeImportSummary summary;

    build_kernel32(&image);
    resolver_dll[0] = '\0';

    host_expect("imports resolve", run(&image, &summary) == PeOk);
    host_expect_string("resolver sees the dll", resolver_dll, "KERNEL32.dll");
    host_expect("resolver gets the caller's context", resolver_context == CONTEXT_TOKEN);
    host_expect_u32("resolved dlls", summary.dll_count, 1);
    host_expect_u32("resolved symbols", summary.symbol_count, 2);
    host_expect_u32("first iat entry", read_u32(&image, IAT_RVA), RESOLVED_EXIT_PROCESS);
    host_expect_u32("second iat entry", read_u32(&image, IAT_RVA + PE_THUNK_SIZE),
                    RESOLVED_WRITE_FILE);

    /* The IAT terminator must stay a terminator, or the next walk runs on. */
    host_expect_u32("iat terminator", read_u32(&image, IAT_RVA + 2 * PE_THUNK_SIZE), 0);
}

/*
 * Patching must not disturb the lookup table: it is the only record of what
 * the image asked for, and M13 reads it again for the historical import set.
 */
static void test_lookup_table_is_untouched(void)
{
    ImportImage image;
    PeImportSummary summary;

    build_kernel32(&image);
    uint32_t before = read_u32(&image, LOOKUP_RVA);

    run(&image, &summary);

    host_expect_u32("lookup table preserved", read_u32(&image, LOOKUP_RVA), before);
}

static void test_no_imports_is_accepted(void)
{
    ImportImage image;
    PeImportSummary summary;

    build_empty(&image);
    image.headers.data_directory[IMAGE_DIRECTORY_ENTRY_IMPORT].Size = 0;

    host_expect("empty directory accepted", run(&image, &summary) == PeOk);
    host_expect_u32("no dlls", summary.dll_count, 0);

    build_empty(&image);
    host_expect("terminator only accepted", run(&image, &summary) == PeOk);
    host_expect_u32("still no dlls", summary.dll_count, 0);
}

static void test_case_insensitive_dll_match(void)
{
    ImportImage image;
    PeImportSummary summary;

    build_empty(&image);

    uint32_t dll = put_string(&image, "kernel32.DLL");
    uint32_t exit_process = put_import_by_name(&image, "ExitProcess");

    put_u32(&image, LOOKUP_RVA, exit_process);
    put_descriptor(&image, 0, LOOKUP_RVA, dll, IAT_RVA);

    host_expect("dll name folds case", run(&image, &summary) == PeOk);
    host_expect_u32("patched anyway", read_u32(&image, IAT_RVA), RESOLVED_EXIT_PROCESS);
}

/* The walk no longer knows which DLLs exist; the resolver's refusal is what it reports. */
static void test_unknown_dll(void)
{
    ImportImage image;
    PeImportSummary summary;

    build_empty(&image);

    uint32_t dll = put_string(&image, "GDI32.dll");
    uint32_t symbol = put_import_by_name(&image, "TextOutA");

    put_u32(&image, LOOKUP_RVA, symbol);
    put_descriptor(&image, 0, LOOKUP_RVA, dll, IAT_RVA);

    expect_error("unknown dll", &image, PeDllNotFound);

    run(&image, &summary);
    host_expect_string("names the dll", summary.dll_name, "GDI32.dll");
}

static void test_unknown_symbol(void)
{
    ImportImage image;
    PeImportSummary summary;

    build_empty(&image);

    uint32_t dll = put_string(&image, "KERNEL32.dll");
    uint32_t symbol = put_import_by_name(&image, "CreateFileA");

    put_u32(&image, LOOKUP_RVA, symbol);
    put_u32(&image, IAT_RVA, symbol);
    put_descriptor(&image, 0, LOOKUP_RVA, dll, IAT_RVA);

    expect_error("unknown symbol", &image, PeUnknownImport);

    run(&image, &summary);
    host_expect_string("names the symbol", summary.symbol_name, "CreateFileA");

    /* A rejected import must leave the slot alone rather than half patch it. */
    host_expect_u32("iat untouched", read_u32(&image, IAT_RVA), symbol);
}

static void test_ordinal_import(void)
{
    ImportImage image;
    PeImportSummary summary;

    build_empty(&image);

    uint32_t dll = put_string(&image, "KERNEL32.dll");

    put_u32(&image, LOOKUP_RVA, IMAGE_ORDINAL_FLAG32 | 1);
    put_descriptor(&image, 0, LOOKUP_RVA, dll, IAT_RVA);

    expect_error("kernel32 by ordinal", &image, PeOrdinalImportUnsupported);

    run(&image, &summary);
    host_expect_string("an ordinal is named by its number", summary.symbol_name, "#1");

    build_empty(&image);
    dll = put_string(&image, "Ordinals.dll");
    put_u32(&image, LOOKUP_RVA, IMAGE_ORDINAL_FLAG32 | 7);
    put_descriptor(&image, 0, LOOKUP_RVA, dll, IAT_RVA);

    host_expect("a DLL with ordinals", run(&image, &summary) == PeOk);
    host_expect_u32("patched from the ordinal", read_u32(&image, IAT_RVA), RESOLVED_ORDINAL);

    /* The high bits of the entry are the flag and padding, not the ordinal. */
    put_u32(&image, LOOKUP_RVA, IMAGE_ORDINAL_FLAG32 | 0x10007);
    expect_error("only the low 16 bits are the ordinal", &image, PeOk);
}

static void test_bad_directory_rva(void)
{
    ImportImage image;

    build_kernel32(&image);
    image.headers.data_directory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress = IMAGE_SIZE - 4;

    expect_error("directory outside image", &image, PeBadRva);
}

static void test_unterminated_dll_name(void)
{
    ImportImage image;

    build_empty(&image);

    uint32_t exit_process = put_import_by_name(&image, "ExitProcess");

    /* A name that runs to the last byte of the image never terminates. */
    memset(image.bytes + IMAGE_SIZE - 16, 'A', 16);

    put_u32(&image, LOOKUP_RVA, exit_process);
    put_descriptor(&image, 0, LOOKUP_RVA, IMAGE_SIZE - 16, IAT_RVA);

    expect_error("unterminated dll name", &image, PeUnterminatedDllName);
}

static void test_unterminated_import_name(void)
{
    ImportImage image;

    build_empty(&image);

    uint32_t dll = put_string(&image, "KERNEL32.dll");

    memset(image.bytes + IMAGE_SIZE - 16, 'A', 16);

    put_u32(&image, LOOKUP_RVA, IMAGE_SIZE - 16 - PE_IMPORT_BY_NAME_NAME_OFFSET);
    put_descriptor(&image, 0, LOOKUP_RVA, dll, IAT_RVA);

    expect_error("unterminated import name", &image, PeUnterminatedImportName);
}

/*
 * An unbound image whose linker emitted no separate lookup table still has
 * name descriptors in the IAT, so the names can be read from there.
 */
static void test_first_thunk_as_lookup_table(void)
{
    ImportImage image;
    PeImportSummary summary;

    build_empty(&image);

    uint32_t dll = put_string(&image, "KERNEL32.dll");
    uint32_t exit_process = put_import_by_name(&image, "ExitProcess");

    put_u32(&image, IAT_RVA, exit_process);
    put_descriptor(&image, 0, 0, dll, IAT_RVA);

    host_expect("iat used as lookup table", run(&image, &summary) == PeOk);
    host_expect_u32("patched in place", read_u32(&image, IAT_RVA), RESOLVED_EXIT_PROCESS);
}

/*
 * The same shape with pre-bound addresses instead of descriptors. Those are
 * Windows 95 KERNEL32 addresses, not RVAs, and must be refused rather than
 * followed (pe-loader-spec.md section 15). A real bound address sits above
 * 0x80000000 and so reads as the ordinal form; either way nothing dereferences
 * it, which is the property that matters.
 */
static void test_prebound_first_thunk_is_refused(void)
{
    ImportImage image;

    build_empty(&image);

    uint32_t dll = put_string(&image, "KERNEL32.dll");

    put_u32(&image, IAT_RVA, 0xBFF77777U);
    put_descriptor(&image, 0, 0, dll, IAT_RVA);
    expect_error("bound iat refused", &image, PeOrdinalImportUnsupported);

    put_u32(&image, IAT_RVA, 0x7FF77777U);
    expect_error("wild iat refused", &image, PeBadRva);

    /*
     * Bound, with its time stamp, to a DLL that does answer ordinals: what
     * reads as ordinal 7 is an address's low half, and is not looked up.
     * Unbound, the same entry is an import by ordinal.
     */
    build_empty(&image);
    dll = put_string(&image, "Ordinals.dll");
    put_u32(&image, IAT_RVA, IMAGE_ORDINAL_FLAG32 | 7);
    put_descriptor(&image, 0, 0, dll, IAT_RVA);
    put_u32(&image, DESCRIPTORS_RVA + PE_IMPORT_TIME_DATE_STAMP_OFFSET, 0x320C1CA0U);
    expect_error("a bound iat is not read for ordinals", &image, PeOrdinalImportUnsupported);

    put_u32(&image, IAT_RVA, IMAGE_ORDINAL_FLAG32 | 7);
    put_u32(&image, DESCRIPTORS_RVA + PE_IMPORT_TIME_DATE_STAMP_OFFSET, 0);
    expect_error("an unbound one is", &image, PeOk);
}

static void test_missing_iat(void)
{
    ImportImage image;

    build_empty(&image);

    uint32_t dll = put_string(&image, "KERNEL32.dll");
    uint32_t exit_process = put_import_by_name(&image, "ExitProcess");

    put_u32(&image, LOOKUP_RVA, exit_process);
    put_descriptor(&image, 0, LOOKUP_RVA, dll, 0);

    expect_error("missing iat", &image, PeBadRva);
}

static void test_too_many_dlls(void)
{
    ImportImage image;

    build_empty(&image);

    uint32_t dll = put_string(&image, "KERNEL32.dll");

    /* Every descriptor imports nothing, so only the DLL count can trip. */
    for (uint32_t i = 0; i < PE_MAX_IMPORT_DLLS + 1; i++) {
        put_descriptor(&image, i, LOOKUP_RVA, dll, IAT_RVA);
    }

    expect_error("too many dlls", &image, PeTooManyImportDlls);
}

static void test_too_many_symbols(void)
{
    ImportImage image;

    build_empty(&image);

    uint32_t dll = put_string(&image, "KERNEL32.dll");
    uint32_t exit_process = put_import_by_name(&image, "ExitProcess");

    for (uint32_t i = 0; i < PE_MAX_IMPORT_SYMBOLS + 1; i++) {
        put_u32(&image, LOOKUP_RVA + i * PE_THUNK_SIZE, exit_process);
    }

    /* The IAT has to clear the lookup table, or patching would rewrite it. */
    put_descriptor(&image, 0, LOOKUP_RVA, dll, 0x3000);

    expect_error("too many symbols", &image, PeTooManyImports);
}

static void test_image_size_must_match(void)
{
    ImportImage image;
    PeImportSummary summary;

    build_kernel32(&image);
    image.headers.size_of_image = IMAGE_SIZE / 2;

    host_expect("image size is checked", run(&image, &summary) == PeBadImageSize);
}

void test_imports(void)
{
    test_resolves_by_name();
    test_lookup_table_is_untouched();
    test_no_imports_is_accepted();
    test_case_insensitive_dll_match();
    test_unknown_dll();
    test_unknown_symbol();
    test_ordinal_import();
    test_bad_directory_rva();
    test_unterminated_dll_name();
    test_unterminated_import_name();
    test_first_thunk_as_lookup_table();
    test_prebound_first_thunk_is_refused();
    test_missing_iat();
    test_too_many_dlls();
    test_too_many_symbols();
    test_image_size_must_match();
}
