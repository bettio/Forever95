/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "advapi32_registry.h"
#include "format.h"
#include "gdi32_registry.h"
#include "k32_image.h"
#include "k32_registry.h"
#include "sha256.h"
#include "shell32_registry.h"
#include "sysdll_image.h"
#include "user32_code.h"
#include "user32_registry.h"
#include "user_startup.h"

static uint8_t image[K32_IMAGE_MAX_SIZE];

/* The address an RVA of the image just built names. */
static uint32_t base_rva(const SysDllImage *dll, uint32_t rva)
{
    return dll->base + rva;
}

/*
 * Decoded from the bytes, not from the builder's own constants, so a thunk
 * that encodes the wrong ID or pops the wrong count is caught here rather
 * than agreed with.
 */
static bool thunk_decodes(const uint8_t *thunk, uint32_t id, uint32_t arg_bytes)
{
    uint32_t encoded_id;
    uint16_t encoded_bytes;

    memcpy(&encoded_id, &thunk[1], sizeof(encoded_id));
    memcpy(&encoded_bytes, &thunk[8], sizeof(encoded_bytes));

    bool ret = arg_bytes == 0 ? thunk[7] == 0xC3 : thunk[7] == 0xC2 && encoded_bytes == arg_bytes;

    return thunk[0] == 0xB8 && encoded_id == id && thunk[5] == 0xCD && thunk[6] == 0x30 && ret;
}

/* Stands in for the startup code, which is assembled for the target only. */
static uint8_t user_code[USER_STARTUP_CODE_SIZE];

static k32_image_error_t build(uint32_t capacity, uint32_t *size_out)
{
    memset(user_code, 0xF4, sizeof(user_code));
    user_code[USER_STARTUP_DETACH] = 0x90;

    return k32_image_build(image, capacity, user_code, sizeof(user_code), size_out);
}

static void test_valid_image(void)
{
    uint32_t size = 0;
    PeHeaders headers;

    host_expect("built", build(sizeof(image), &size) == K32ImageOk);
    /*
     * The names and the thunks passed a page with the file calls (NP1), another with C1's, and
     * another with OpenProcess; the exception dispatch's code took one more (ADR-247).
     */
    host_expect_u32("headers and a section of thunks and names", size, 0x6000);
    host_expect("accepted as a DLL, read as its own file",
                pe_validate(image, size, PeImageLibrary, &headers) == PeOk);
    host_expect_u32("at KERNEL32's address", headers.image_base, 0xBFF70000U);
    host_expect("with no entry point to run", headers.address_of_entry_point == 0);
    host_expect("and no relocations: it never moves",
                headers.data_directory[IMAGE_DIRECTORY_ENTRY_BASERELOC].Size == 0);

    host_expect("too small a buffer is refused", build(0x1000, &size) == K32ImageTooSmall);
}

/*
 * The builder became generic in TG22 without KERNEL32 changing by a byte: this
 * was then the image the KERNEL32-only builder made from the same registry and
 * the same stand-in startup code. A registry change moves it on purpose, as
 * the heap group's names, the time and lstr ones and the profile calls did,
 * and so do GetLocalTime, the locale calls, lstrcmpiA/lstrcpynA, the file
 * calls, GetCurrentProcessId and the calls COMCTL32 needs, Windows 95's
 * ordinals, which give the function table a slot for each, and the flat
 * thunks' calls, five of them code of KERNEL32's own and one with no name,
 * WinExec and OpenProcess, the wide console calls Windows 95 only stubs, the
 * console's screen, buffer and input calls and its life, the control events'
 * thread, the FAT time conversions, GetFileTime, GetVolumeInformationA,
 * GetShortPathNameA and CopyFileA, the profile calls' sections and
 * GetWindowsDirectoryA, _hread, _hwrite and GetSystemDirectoryA, the temporary
 * files' calls, SearchPathA and OpenFile, FormatMessageA, GetComputerNameA,
 * the four priority calls, Toolhelp's process snapshot, RaiseException and
 * RtlUnwind as KERNEL32's own code, the top-level filter they read,
 * IsBadStringPtrW, GetVersionExA, the two format enumerations and
 * GetNumberFormatA, which WordPad and Windows 95's OLEDLG ask, and OpenEventA;
 * then RaiseException's record and CONTEXT as Windows 95's, with its body and
 * RtlUnwind's moved under exports placed after the code,
 * UnhandledExceptionFilter as KERNEL32's code (ADR-263), DebugBreak as an INT
 * 3 (ADR-265), and MoveFileExA and FindResourceExA, which Acrobat Reader
 * 3.01's installer imports, then lstrlenW and RtlZeroMemory, which an
 * InstallShield 5 engine and a DirectX setup DLL import, then
 * QueryPerformanceFrequency and QueryPerformanceCounter, then PulseEvent, then
 * GetLogicalDriveStringsA, then EnumSystemLocalesA, then LoadModule, then
 * SuspendThread, then DeviceIoControl, then the six a picture viewer and its
 * setup import, EnumResourceNamesA first, then FatalAppExitA, then those of a
 * music player and its setup, ExpandEnvironmentStringsA first, then the pair
 * Windows 95's MSACM32 imports, then the two a program asks of a socket's
 * handle, GetOverlappedResult first, then LocalHandle, then the three that
 * queue calls to a thread and wait for them, SleepEx first, then the three that
 * ask for heaps and working sets, which Windows 95 only fails, then those that
 * Visual Basic's runtimes import, FormatMessageW first, then
 * FreeLibraryAndExitThread, which WSOCK32.DLL's threads end with. Since then
 * EnterCriticalSection and LeaveCriticalSection are code of KERNEL32's own, and
 * their two exports lead there (ADR-1000).
 */
#define K32_IMAGE_SHA256 "738d40902fda0f75f078323b4c715d942812fdee07d8de4d4bac0be3102df859"

static void test_bytes_pinned(void)
{
    uint32_t size = 0;
    uint8_t digest[SHA256_DIGEST_SIZE];
    char hex[SHA256_HEX_SIZE];

    Sha256 hash;

    build(sizeof(image), &size);
    sha256_init(&hash);
    sha256_update(&hash, image, size);
    sha256_final(&hash, digest);
    sha256_to_hex(digest, hex);
    host_expect_string("KERNEL32's bytes are the ones before the builder was shared", hex,
                       K32_IMAGE_SHA256);
}

/*
 * The five other system DLLs as the kernel describes them, rebuilt here from
 * the same registries: each is a DLL at Windows 95's address whose every
 * thunk enters its own namespace, and whose export table is Windows 95's,
 * base, slots and aliases (ADR-164).
 */
static void check_gui_dll(const char *what, const SysDllImage *dll)
{
    uint32_t size = 0;
    PeHeaders headers;
    PeExports exports;
    char message[160];

    snprintf(message, sizeof(message), "%s builds", what);
    host_expect(message, sysdll_image_build(dll, image, sizeof(image), &size) == SysDllImageOk);
    snprintf(message, sizeof(message), "%s is a DLL at its base", what);
    host_expect(message, pe_validate(image, size, PeImageLibrary, &headers) == PeOk &&
                             headers.image_base == dll->base);
    pe_exports_read(headers.data_directory[0], image, size, &exports);
    snprintf(message, sizeof(message), "%s's table starts at #%u with %u slots", what,
             dll->ordinal_base, dll->ordinals);
    host_expect(message, exports.ordinal_base == dll->ordinal_base &&
                             exports.functions_len == dll->ordinals);

    for (uint32_t index = 0; index < dll->count; index++) {
        uint32_t rva = 0;
        uint32_t at_ordinal = 0;
        uint32_t entry = dll->user_entry != NULL ? dll->user_entry(index) : SYSDLL_IMAGE_THUNKED;
        const char *name = dll->name(index);
        bool named = dll->named == NULL || dll->named(index);
        bool found = pe_exports_find_name(&exports, image, name, &rva) == PeExportFound;

        if (!named) {
            snprintf(message, sizeof(message), "%s's #%u, %s, has no name", what,
                     dll->ordinal(index), name);
            host_expect(message,
                        !found && pe_exports_find_ordinal(&exports, image, dll->ordinal(index),
                                                          &rva) == PeExportFound);
            found = true;
        }

        snprintf(message, sizeof(message), "%s!%s is #%u as well", what, name, dll->ordinal(index));
        host_expect(message, found &&
                                 pe_exports_find_ordinal(&exports, image, dll->ordinal(index),
                                                         &at_ordinal) == PeExportFound &&
                                 at_ordinal == rva);

        if (entry != SYSDLL_IMAGE_THUNKED) {
            snprintf(message, sizeof(message), "%s!%s is USER32's own code", what, name);
            host_expect(message, base_rva(dll, rva) == sysdll_image_user_code_address(dll, entry));
            continue;
        }

        snprintf(message, sizeof(message), "%s!%s enters with ID %X", what, name,
                 dll->first_id + index);
        host_expect(message,
                    base_rva(dll, rva) == sysdll_image_thunk_address(dll, index) &&
                        thunk_decodes(image + rva, dll->first_id + index, dll->arg_bytes(index)));
    }

    for (uint32_t alias = 0; alias < dll->alias_count; alias++) {
        const SysDllAlias *second = &dll->aliases[alias];
        uint32_t rva = 0;
        uint32_t own = 0;
        uint32_t index = 0;

        pe_exports_find_name(&exports, image, dll->name(second->index), &own);
        snprintf(message, sizeof(message), "%s's #%u, %s, is %s's code", what, second->ordinal,
                 second->name, dll->name(second->index));
        host_expect(
            message,
            pe_exports_find_name(&exports, image, second->name, &rva) == PeExportFound &&
                rva == own &&
                pe_exports_find_ordinal(&exports, image, second->ordinal, &rva) == PeExportFound &&
                rva == own && sysdll_image_find(dll, second->name, &index) &&
                index == second->index && sysdll_image_find_ordinal(dll, second->ordinal, &index) &&
                index == second->index);
    }

    uint32_t rva = 0;

    snprintf(message, sizeof(message), "%s has nothing below its base or past its last slot", what);
    host_expect(
        message,
        pe_exports_find_ordinal(&exports, image, dll->ordinal_base - 1, &rva) == PeExportMissing &&
            pe_exports_find_ordinal(&exports, image, dll->ordinal_base + dll->ordinals, &rva) ==
                PeExportMissing);
}

static void test_gui_dlls(void)
{
    static uint8_t code[USER32_CODE_SIZE];
    SysDllImage user32 = {
        .export_name = "USER32.dll",
        .base = USER32_IMAGE_BASE,
        .first_id = 0x1000,
        .count = user32_registry_count(),
        .name = user32_registry_name,
        .arg_bytes = user32_registry_arg_bytes,
        .user_entry = user32_registry_user_entry,
        .user_code = code,
        .user_code_size = sizeof(code),
        .ordinal = user32_registry_ordinal,
        .ordinals = USER32_REGISTRY_ORDINALS,
        .ordinal_base = USER32_REGISTRY_ORDINAL_BASE,
    };
    SysDllImage gdi32 = {
        .export_name = "GDI32.dll",
        .base = GDI32_IMAGE_BASE,
        .first_id = 0x2000,
        .count = gdi32_registry_count(),
        .name = gdi32_registry_name,
        .arg_bytes = gdi32_registry_arg_bytes,
        .ordinal = gdi32_registry_ordinal,
        .ordinals = GDI32_REGISTRY_ORDINALS,
        .ordinal_base = GDI32_REGISTRY_ORDINAL_BASE,
    };
    SysDllImage shell32 = {
        .export_name = "SHELL32.dll",
        .base = SHELL32_IMAGE_BASE,
        .first_id = 0x3000,
        .count = shell32_registry_count(),
        .name = shell32_registry_name,
        .arg_bytes = shell32_registry_arg_bytes,
        .ordinal = shell32_registry_ordinal,
        .named = shell32_registry_named,
        .ordinals = SHELL32_REGISTRY_ORDINALS,
        .ordinal_base = SHELL32_REGISTRY_ORDINAL_BASE,
    };
    SysDllImage advapi32 = {
        .export_name = "ADVAPI32.dll",
        .base = ADVAPI32_IMAGE_BASE,
        .first_id = 0x5000,
        .count = advapi32_registry_count(),
        .name = advapi32_registry_name,
        .arg_bytes = advapi32_registry_arg_bytes,
        .ordinal = advapi32_registry_ordinal,
        .ordinals = ADVAPI32_REGISTRY_ORDINALS,
        .ordinal_base = ADVAPI32_REGISTRY_ORDINAL_BASE,
    };

    user32.aliases = user32_registry_aliases(&user32.alias_count);
    shell32.aliases = shell32_registry_aliases(&shell32.alias_count);

    check_gui_dll("USER32", &user32);
    check_gui_dll("GDI32", &gdi32);
    check_gui_dll("SHELL32", &shell32);
    check_gui_dll("ADVAPI32", &advapi32);
    host_expect(
        "Windows 95's tables: USER32 580 from #1, GDI32 335 from #100, SHELL32 1216 from #2",
        USER32_REGISTRY_ORDINALS == 580 && GDI32_REGISTRY_ORDINAL_BASE == 100 &&
            GDI32_REGISTRY_ORDINALS == 335 && SHELL32_REGISTRY_ORDINAL_BASE == 2 &&
            SHELL32_REGISTRY_ORDINALS == 1216 && ADVAPI32_REGISTRY_ORDINALS == 224);
    host_expect("SHELL32's ArrangeWindows is #184 and has no name",
                shell32_registry_ordinal(Shell32IndexArrangeWindows) == 184 &&
                    !shell32_registry_named(Shell32IndexArrangeWindows) &&
                    shell32_registry_named(Shell32IndexShellAboutA));
    host_expect("GetSystemMetrics is USER32 #289, GetStockObject GDI32 #294, ShellAboutA "
                "SHELL32 #243, RegCloseKey ADVAPI32 #151",
                user32_registry_ordinal(User32IndexGetSystemMetrics) == 289 &&
                    gdi32_registry_ordinal(Gdi32IndexGetStockObject) == 294 &&
                    shell32_registry_ordinal(Shell32IndexShellAboutA) == 243 &&
                    advapi32_registry_ordinal(Advapi32IndexRegCloseKey) == 151);
    host_expect("DispatchMessageA is the one export that is code",
                user32_registry_user_entry(User32IndexDispatchMessageA) ==
                        USER32_CODE_DISPATCH_MESSAGE &&
                    user32_registry_user_entry(User32IndexGetMessageA) == SYSDLL_IMAGE_THUNKED);
    /* COMDLG32 is a DLL of its own now, at Windows 95's base (ADR-209). */
    host_expect("the five images do not overlap",
                USER32_IMAGE_BASE + SYSDLL_IMAGE_MAX_SIZE <= K32_IMAGE_BASE &&
                    SHELL32_IMAGE_BASE + SYSDLL_IMAGE_MAX_SIZE <= USER32_IMAGE_BASE &&
                    GDI32_IMAGE_BASE + SYSDLL_IMAGE_MAX_SIZE <= SHELL32_IMAGE_BASE &&
                    ADVAPI32_IMAGE_BASE + SYSDLL_IMAGE_MAX_SIZE <= GDI32_IMAGE_BASE);
}

static void test_every_export(void)
{
    uint32_t size = 0;
    PeHeaders headers;
    PeExports exports;

    build(sizeof(image), &size);
    pe_validate(image, size, PeImageLibrary, &headers);

    host_expect("its export table reads",
                pe_exports_read(headers.data_directory[0], image, size, &exports) == PeOk);

    uint32_t named = 0;

    for (uint32_t id = 0; id < k32_registry_count(); id++) {
        named += k32_registry_named(id) ? 1U : 0U;
    }
    host_expect_u32("one name per function Windows 95 names", exports.names_len, named);
    host_expect_u32("FreeLibrary16 alone has none", k32_registry_count() - named, 1);
    host_expect_u32("a slot for each of Windows 95's ordinals", exports.functions_len, 782);
    host_expect_u32("numbered from 1", exports.ordinal_base, 1);

    for (uint32_t id = 0; id < k32_registry_count(); id++) {
        const char *name = k32_registry_name(id);
        uint32_t rva = 0;
        char what[128];

        if (!k32_registry_named(id)) {
            snprintf(what, sizeof(what), "%s is not found by name", name);
            host_expect(what, pe_exports_find_name(&exports, image, name, &rva) == PeExportMissing);
            snprintf(what, sizeof(what), "%s is its ordinal's thunk", name);
            host_expect(what, pe_exports_find_ordinal(&exports, image, k32_registry_ordinal(id),
                                                      &rva) == PeExportFound &&
                                  K32_IMAGE_BASE + rva == k32_image_thunk_address(id) &&
                                  thunk_decodes(image + rva, id, k32_registry_arg_bytes(id)));
            continue;
        }

        snprintf(what, sizeof(what), "%s is found by name", name);
        host_expect(what, pe_exports_find_name(&exports, image, name, &rva) == PeExportFound);

        uint32_t entry = k32_registry_user_entry(id);

        if (entry != SYSDLL_IMAGE_THUNKED) {
            snprintf(what, sizeof(what), "%s is KERNEL32's own code", name);
            host_expect(what, K32_IMAGE_BASE + rva == k32_image_user_code_address(entry) &&
                                  entry < USER_STARTUP_CODE_SIZE);
        } else {
            snprintf(what, sizeof(what), "%s is the thunk the syscall ID names", name);
            host_expect(what, K32_IMAGE_BASE + rva == k32_image_thunk_address(id) &&
                                  rva + K32_IMAGE_THUNK_SIZE <= size);

            snprintf(what, sizeof(what), "%s enters with its ID and pops its arguments", name);
            host_expect(what, thunk_decodes(image + rva, id, k32_registry_arg_bytes(id)));
        }

        uint32_t by_ordinal = 0;

        snprintf(what, sizeof(what), "%s is found by Windows 95's ordinal %u", name,
                 k32_registry_ordinal(id));
        host_expect(what, pe_exports_find_ordinal(&exports, image, k32_registry_ordinal(id),
                                                  &by_ordinal) == PeExportFound &&
                              by_ordinal == rva);
    }

    host_expect("the 16:16 pointer calls are the code exports, and only they",
                k32_registry_user_entry(K32IndexSMapLS) == USER_STARTUP_SMAPLS &&
                    k32_registry_user_entry(K32IndexUnMapSLFixArray) ==
                        USER_STARTUP_UNMAPSLFIXARRAY &&
                    k32_registry_user_entry(K32IndexMapSLFix) == SYSDLL_IMAGE_THUNKED &&
                    k32_registry_user_entry(K32IndexExitProcess) == SYSDLL_IMAGE_THUNKED);

    uint32_t rva;
    uint32_t by_name;
    /* VxDCall0, an ordinal-only call into the VMM; 49 and 51, more of the same; and 101. */
    host_expect("an ordinal of Windows 95's that KERNEL32 lacks is an empty slot",
                pe_exports_find_ordinal(&exports, image, 1, &rva) == PeExportMissing &&
                    pe_exports_find_ordinal(&exports, image, 49, &rva) == PeExportMissing &&
                    pe_exports_find_ordinal(&exports, image, 51, &rva) == PeExportMissing &&
                    pe_exports_find_ordinal(&exports, image, 101, &rva) == PeExportMissing);
    host_expect("past Windows 95's last ordinal there is nothing",
                pe_exports_find_ordinal(&exports, image, 783, &rva) == PeExportMissing);
    host_expect("AddAtomA is the one ordinal below 102 with a name",
                pe_exports_find_name(&exports, image, "AddAtomA", &rva) == PeExportFound &&
                    pe_exports_find_ordinal(&exports, image, 50, &by_name) == PeExportFound &&
                    by_name == rva);
    host_expect("a name KERNEL32 lacks is missing",
                pe_exports_find_name(&exports, image, "MissingName", &rva) == PeExportMissing);
    host_expect("case matters",
                pe_exports_find_name(&exports, image, "writefile", &rva) == PeExportMissing);
}

/*
 * The startup code is in the image's one section, where a program can run it,
 * and outside everything the export table covers, so no name reaches it.
 */
static void test_user_code(void)
{
    uint32_t size = 0;
    PeHeaders headers;

    build(sizeof(image), &size);
    pe_validate(image, size, PeImageLibrary, &headers);

    uint32_t start = k32_image_user_code_address(USER_STARTUP_START) - K32_IMAGE_BASE;
    uint32_t detach = k32_image_user_code_address(USER_STARTUP_DETACH) - K32_IMAGE_BASE;
    IMAGE_DATA_DIRECTORY exports = headers.data_directory[0];

    host_expect_u32("right after the last thunk", start,
                    k32_image_thunk_address(k32_registry_count()) - K32_IMAGE_BASE);
    host_expect("copied whole",
                memcmp(image + start, user_code, sizeof(user_code)) == 0 && image[detach] == 0x90);
    host_expect("inside the section",
                start >= K32_IMAGE_THUNK_RVA && start + USER_STARTUP_CODE_SIZE <= size);
    host_expect("before the export table",
                start + USER_STARTUP_CODE_SIZE <= exports.VirtualAddress);
}

/*
 * A DLL of three with Windows 95's kind of ordinals, 2, 5 and 9, where 5 has
 * no name: before any registry needed it, the builder's sparse table, its
 * names and its refusals.
 */
static const uint32_t sparse_ordinals[] = {2, 5, 9};
static const char *const sparse_names[] = {"Second", "Fifth", "Ninth"};
static uint32_t sparse_ordinal_value[3];

static const char *sparse_name(uint32_t index)
{
    return sparse_names[index];
}

static uint32_t sparse_arg_bytes(uint32_t index)
{
    return 4 * index;
}

static uint32_t sparse_ordinal(uint32_t index)
{
    return sparse_ordinal_value[index];
}

static bool sparse_named(uint32_t index)
{
    return index != 1;
}

static SysDllImage sparse_dll(void)
{
    SysDllImage dll = {
        .export_name = "SPARSE.dll",
        .base = 0xBFE00000U,
        .first_id = 0x7000,
        .count = 3,
        .name = sparse_name,
        .arg_bytes = sparse_arg_bytes,
        .ordinal = sparse_ordinal,
        .named = sparse_named,
        .ordinals = 9,
    };

    memcpy(sparse_ordinal_value, sparse_ordinals, sizeof(sparse_ordinal_value));

    return dll;
}

static void test_ordinal_table(void)
{
    SysDllImage dll = sparse_dll();
    uint32_t size = 0;
    uint32_t index = 0;
    uint32_t rva = 0;
    PeHeaders headers;
    PeExports exports;

    host_expect("a sparse table builds",
                sysdll_image_build(&dll, image, sizeof(image), &size) == SysDllImageOk);
    host_expect("and reads",
                pe_validate(image, size, PeImageLibrary, &headers) == PeOk &&
                    pe_exports_read(headers.data_directory[0], image, size, &exports) == PeOk);
    host_expect_u32("nine slots", exports.functions_len, 9);
    host_expect_u32("two names", exports.names_len, 2);

    for (uint32_t at = 0; at < 3; at++) {
        char what[96];
        uint32_t thunk = sysdll_image_thunk_address(&dll, at) - dll.base;

        snprintf(what, sizeof(what), "ordinal %u leads to export %u's thunk", sparse_ordinals[at],
                 at);
        host_expect(what, pe_exports_find_ordinal(&exports, image, sparse_ordinals[at], &rva) ==
                                  PeExportFound &&
                              rva == thunk && thunk_decodes(image + rva, 0x7000 + at, 4 * at));
    }
    host_expect("a named export is found by name, at its own slot",
                pe_exports_find_name(&exports, image, "Ninth", &rva) == PeExportFound &&
                    rva == sysdll_image_thunk_address(&dll, 2) - dll.base);
    host_expect("one with no name is not",
                pe_exports_find_name(&exports, image, "Fifth", &rva) == PeExportMissing &&
                    !sysdll_image_find(&dll, "Fifth", &index));
    host_expect("the slots between are empty",
                pe_exports_find_ordinal(&exports, image, 1, &rva) == PeExportMissing &&
                    pe_exports_find_ordinal(&exports, image, 3, &rva) == PeExportMissing &&
                    pe_exports_find_ordinal(&exports, image, 8, &rva) == PeExportMissing);
    host_expect("the builder's own lookup finds every ordinal",
                sysdll_image_has_ordinals(&dll) && sysdll_image_find_ordinal(&dll, 5, &index) &&
                    index == 1 && !sysdll_image_find_ordinal(&dll, 3, &index));

    sparse_ordinal_value[2] = 5;
    host_expect("two exports sharing an ordinal are refused",
                sysdll_image_build(&dll, image, sizeof(image), &size) == SysDllImageBadOrdinal);
    sparse_ordinal_value[2] = 10;
    host_expect("an ordinal past the table is refused",
                sysdll_image_build(&dll, image, sizeof(image), &size) == SysDllImageBadOrdinal);
    sparse_ordinal_value[2] = 0;
    host_expect("ordinal 0 is refused",
                sysdll_image_build(&dll, image, sizeof(image), &size) == SysDllImageBadOrdinal);

    SysDllImage plain = sparse_dll();

    plain.ordinal = NULL;
    host_expect("a DLL without Windows 95's ordinals cannot be looked up by one",
                !sysdll_image_has_ordinals(&plain) &&
                    !sysdll_image_find_ordinal(&plain, 1, &index) &&
                    sysdll_image_find(&plain, "Fifth", &index) && index == 1);
}

void test_k32_image(void)
{
    test_valid_image();
    test_bytes_pinned();
    test_every_export();
    test_user_code();
    test_gui_dlls();
    test_ordinal_table();
}
