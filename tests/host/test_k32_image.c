/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "format.h"
#include "k32_image.h"
#include "k32_registry.h"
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
    host_expect_u32("headers and one section of thunks", size, 0x2000);
    host_expect("accepted as a DLL, read as its own file",
                pe_validate(image, size, PeImageLibrary, &headers) == PeOk);
    host_expect_u32("at KERNEL32's address", headers.image_base, 0xBFF70000U);
    host_expect("with no entry point to run", headers.address_of_entry_point == 0);
    host_expect("and no relocations: it never moves",
                headers.data_directory[IMAGE_DIRECTORY_ENTRY_BASERELOC].Size == 0);

    host_expect("too small a buffer is refused", build(0x1000, &size) == K32ImageTooSmall);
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
    test_every_export();
    test_user_code();
}
