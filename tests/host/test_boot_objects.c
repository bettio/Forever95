/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "boot_objects.h"

/*
 * Building a catalog copies from physical addresses, which a host process does
 * not have, so these tests fill one in by hand and exercise everything that
 * works on what is already in it.
 */
static void add_object(BootObjectCatalog *catalog, const char *name, uint32_t flags)
{
    BootObject *object = &catalog->objects[catalog->objects_len++];

    snprintf(object->name, sizeof(object->name), "%s", name);
    object->flags = flags;
}

static void test_find(void)
{
    static BootObjectCatalog catalog;

    memset(&catalog, 0, sizeof(catalog));
    host_expect("empty catalog finds nothing", boot_objects_find(&catalog, "APP.EXE") == NULL);
    host_expect("empty catalog has no program", boot_objects_application(&catalog) == NULL);

    add_object(&catalog, "/build/tests/fixtures/app.exe APP.EXE", BOOT_OBJECT_APPLICATION);
    add_object(&catalog, "STDIN.TXT", BOOT_OBJECT_INPUT);
    add_object(&catalog, "/w95tests/REF/OSR2/BIN/D13LIBA.DLL D13LIBA.DLL", 0);

    host_expect("found by the name after the path",
                boot_objects_find(&catalog, "D13LIBA.DLL") == &catalog.objects[2]);
    host_expect("found ignoring case",
                boot_objects_find(&catalog, "stdin.txt") == &catalog.objects[1]);
    host_expect("found again, the same object", boot_objects_find(&catalog, "STDIN.TXT") ==
                                                    boot_objects_find(&catalog, "stdin.txt"));
    host_expect("the host path's file names it too",
                boot_objects_find(&catalog, "app.exe") == &catalog.objects[0]);
    host_expect("a missing name finds nothing", boot_objects_find(&catalog, "D13LIBB.DLL") == NULL);
    host_expect("the program is the flagged object",
                boot_objects_application(&catalog) == &catalog.objects[0]);

    char name[BOOT_MODULE_NAME_SIZE];
    host_expect("an object has a file name",
                boot_object_file_name(&catalog.objects[2], name, sizeof(name)));
    host_expect_string("the last word names it", name, "D13LIBA.DLL");
}

/* Published FNV-1a 32-bit vectors, so the function is the one it claims to be. */
static void test_checksum(void)
{
    host_expect("empty input is the offset basis", boot_objects_checksum(NULL, 0) == 0x811C9DC5U);
    host_expect("\"a\"", boot_objects_checksum((const uint8_t *) "a", 1) == 0xE40C292CU);
    host_expect("\"foobar\"", boot_objects_checksum((const uint8_t *) "foobar", 6) == 0xBF9CF968U);

    uint8_t bytes[] = {'f', 'o', 'o', 'b', 'a', 'r'};
    bytes[5] ^= 1;
    host_expect("the last byte counts", boot_objects_checksum(bytes, 6) != 0xBF9CF968U);
}

void test_boot_objects(void)
{
    test_find();
    test_checksum();
}
