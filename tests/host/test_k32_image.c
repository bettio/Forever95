/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "advapi32_registry.h"
#include "comdlg32_registry.h"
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
    /* The names and the thunks passed a page with the file calls (NP1), and another with C1's. */
    host_expect_u32("headers and a section of thunks and names", size, 0x4000);
    host_expect("accepted as a DLL, read as its own file",
                pe_validate(image, size, PeImageLibrary, &headers) == PeOk);
    host_expect_u32("at KERNEL32's address", headers.image_base, 0xBFF70000U);
    host_expect("with no entry point to run", headers.address_of_entry_point == 0);
    host_expect("and no relocations: it never moves",
                headers.data_directory[IMAGE_DIRECTORY_ENTRY_BASERELOC].Size == 0);

    host_expect("too small a buffer is refused", build(0x1000, &size) == K32ImageTooSmall);
}

/*
 * The builder became generic in TG22 without KERNEL32 changing by a byte:
 * this was then the image the KERNEL32-only builder made from the same
 * registry and the same stand-in startup code. A registry change moves it on
 * purpose, as the heap group's names, the time and lstr ones and the profile
 * calls did, and so do GetLocalTime, the locale calls, lstrcmpiA/lstrcpynA,
 * the file calls, GetCurrentProcessId and the calls COMCTL32 needs.
 */
#define K32_IMAGE_SHA256 "5b11a391927359275d0f7bda3beb2969dc6f915def120cdff5b42322dc595b1c"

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
 * USER32 and GDI32 as the kernel describes them, rebuilt here from the same
 * registries: each is a DLL at Windows 95's address whose every thunk enters
 * its own namespace.
 */
static void check_gui_dll(const char *what, const char *export_name, uint32_t base,
                          uint32_t first_id, uint32_t count, const char *(*name)(uint32_t),
                          uint32_t (*arg_bytes)(uint32_t), uint32_t (*user_entry)(uint32_t))
{
    static uint8_t code[USER32_CODE_SIZE];
    SysDllImage dll = {
        .export_name = export_name,
        .base = base,
        .first_id = first_id,
        .count = count,
        .name = name,
        .arg_bytes = arg_bytes,
        .user_entry = user_entry,
        .user_code = code,
        .user_code_size = user_entry != NULL ? sizeof(code) : 0,
    };
    uint32_t size = 0;
    PeHeaders headers;
    PeExports exports;
    char message[160];

    snprintf(message, sizeof(message), "%s builds", what);
    host_expect(message, sysdll_image_build(&dll, image, sizeof(image), &size) == SysDllImageOk);
    snprintf(message, sizeof(message), "%s is a DLL at its base", what);
    host_expect(message, pe_validate(image, size, PeImageLibrary, &headers) == PeOk &&
                             headers.image_base == base);
    pe_exports_read(headers.data_directory[0], image, size, &exports);

    for (uint32_t index = 0; index < count; index++) {
        uint32_t rva = 0;
        uint32_t entry = user_entry != NULL ? user_entry(index) : SYSDLL_IMAGE_THUNKED;
        bool found = pe_exports_find_name(&exports, image, name(index), &rva) == PeExportFound;

        if (entry != SYSDLL_IMAGE_THUNKED) {
            snprintf(message, sizeof(message), "%s!%s is USER32's own code", what, name(index));
            host_expect(message,
                        found && base + rva == sysdll_image_user_code_address(&dll, entry));
            continue;
        }

        snprintf(message, sizeof(message), "%s!%s enters with ID %X", what, name(index),
                 first_id + index);
        host_expect(message, found && base + rva == sysdll_image_thunk_address(&dll, index) &&
                                 thunk_decodes(image + rva, first_id + index, arg_bytes(index)));
    }
}

static void test_gui_dlls(void)
{
    check_gui_dll("USER32", "USER32.dll", USER32_IMAGE_BASE, 0x1000, user32_registry_count(),
                  user32_registry_name, user32_registry_arg_bytes, user32_registry_user_entry);
    check_gui_dll("GDI32", "GDI32.dll", GDI32_IMAGE_BASE, 0x2000, gdi32_registry_count(),
                  gdi32_registry_name, gdi32_registry_arg_bytes, NULL);
    check_gui_dll("SHELL32", "SHELL32.dll", SHELL32_IMAGE_BASE, 0x3000, shell32_registry_count(),
                  shell32_registry_name, shell32_registry_arg_bytes, NULL);
    check_gui_dll("COMDLG32", "COMDLG32.dll", COMDLG32_IMAGE_BASE, 0x4000,
                  comdlg32_registry_count(), comdlg32_registry_name, comdlg32_registry_arg_bytes,
                  NULL);
    check_gui_dll("ADVAPI32", "ADVAPI32.dll", ADVAPI32_IMAGE_BASE, 0x5000,
                  advapi32_registry_count(), advapi32_registry_name, advapi32_registry_arg_bytes,
                  NULL);
    host_expect("DispatchMessageA is the one export that is code",
                user32_registry_user_entry(User32IndexDispatchMessageA) ==
                        USER32_CODE_DISPATCH_MESSAGE &&
                    user32_registry_user_entry(User32IndexGetMessageA) == SYSDLL_IMAGE_THUNKED);
    host_expect("the six images do not overlap",
                USER32_IMAGE_BASE + SYSDLL_IMAGE_MAX_SIZE <= K32_IMAGE_BASE &&
                    SHELL32_IMAGE_BASE + SYSDLL_IMAGE_MAX_SIZE <= USER32_IMAGE_BASE &&
                    COMDLG32_IMAGE_BASE + SYSDLL_IMAGE_MAX_SIZE <= SHELL32_IMAGE_BASE &&
                    GDI32_IMAGE_BASE + SYSDLL_IMAGE_MAX_SIZE <= COMDLG32_IMAGE_BASE &&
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
    host_expect_u32("one name per registered function", exports.names_len, k32_registry_count());

    for (uint32_t id = 0; id < k32_registry_count(); id++) {
        const char *name = k32_registry_name(id);
        uint32_t rva = 0;
        char what[128];

        snprintf(what, sizeof(what), "%s is found by name", name);
        host_expect(what, pe_exports_find_name(&exports, image, name, &rva) == PeExportFound);

        snprintf(what, sizeof(what), "%s is the thunk the syscall ID names", name);
        host_expect(what, K32_IMAGE_BASE + rva == k32_image_thunk_address(id) &&
                              rva + K32_IMAGE_THUNK_SIZE <= size);

        snprintf(what, sizeof(what), "%s enters with its ID and pops its arguments", name);
        host_expect(what, thunk_decodes(image + rva, id, k32_registry_arg_bytes(id)));
    }

    uint32_t rva;
    host_expect("a name KERNEL32 lacks is missing",
                pe_exports_find_name(&exports, image, "TerminateThread", &rva) == PeExportMissing);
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

void test_k32_image(void)
{
    test_valid_image();
    test_bytes_pinned();
    test_every_export();
    test_user_code();
    test_gui_dlls();
}
