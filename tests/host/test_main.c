/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include <stdio.h>
#include <string.h>

#include "boot_info.h"
#include "libk.h"

static int failures = 0;

static void expect_string(const char *what, const char *actual, const char *expected)
{
    if (strcmp(actual, expected) != 0) {
        printf("FAIL %s: got \"%s\", expected \"%s\"\n", what, actual, expected);
        failures++;
    }
}

static void expect_sign(const char *what, int actual, int expected_sign)
{
    int actual_sign = (actual > 0) - (actual < 0);

    if (actual_sign != expected_sign) {
        printf("FAIL %s: got %d, expected sign %d\n", what, actual, expected_sign);
        failures++;
    }
}

static void test_u32_to_hex8(void)
{
    char buf[LIBK_HEX8_SIZE];

    libk_u32_to_hex8(0, buf);
    expect_string("hex8(0)", buf, "00000000");

    libk_u32_to_hex8(0x401234, buf);
    expect_string("hex8(0x401234)", buf, "00401234");

    libk_u32_to_hex8(0xDEADBEEF, buf);
    expect_string("hex8(0xDEADBEEF)", buf, "DEADBEEF");

    libk_u32_to_hex8(0xFFFFFFFF, buf);
    expect_string("hex8(0xFFFFFFFF)", buf, "FFFFFFFF");
}

static void test_u32_to_dec(void)
{
    char buf[LIBK_DEC32_SIZE];

    libk_u32_to_dec(0, buf);
    expect_string("dec(0)", buf, "0");

    libk_u32_to_dec(42, buf);
    expect_string("dec(42)", buf, "42");

    libk_u32_to_dec(4294967295U, buf);
    expect_string("dec(UINT32_MAX)", buf, "4294967295");
}

static void test_strcasecmp(void)
{
    expect_sign("strcasecmp equal", libk_strcasecmp("KERNEL32.DLL", "kernel32.dll"), 0);
    expect_sign("strcasecmp mixed", libk_strcasecmp("Kernel32.Dll", "KERNEL32.DLL"), 0);
    expect_sign("strcasecmp less", libk_strcasecmp("APP.EXE", "app.exf"), -1);
    expect_sign("strcasecmp greater", libk_strcasecmp("app.exf", "APP.EXE"), 1);
    expect_sign("strcasecmp prefix", libk_strcasecmp("app", "app.exe"), -1);
}

static void test_string_primitives(void)
{
    if (strlen("APP.EXE") != 7) {
        printf("FAIL strlen\n");
        failures++;
    }

    expect_sign("strcmp equal", strcmp("abc", "abc"), 0);
    expect_sign("strcmp less", strcmp("abc", "abd"), -1);
    expect_sign("strncmp bounded", strncmp("abcZ", "abcY", 3), 0);
}

static void set_module(BootModule *module, const char *name, uint32_t start, uint32_t end)
{
    module->start = start;
    module->end = end;
    snprintf(module->name, BOOT_MODULE_NAME_SIZE, "%s", name);
}

static void test_boot_module_size(void)
{
    BootModule module;

    set_module(&module, "APP.EXE", 0x200000, 0x200400);
    if (boot_module_size(&module) != 0x400) {
        printf("FAIL boot_module_size normal\n");
        failures++;
    }

    set_module(&module, "APP.EXE", 0x200000, 0x200000);
    if (boot_module_size(&module) != 0) {
        printf("FAIL boot_module_size empty\n");
        failures++;
    }

    /* A reversed range is corrupt input, not a huge module. */
    set_module(&module, "APP.EXE", 0x200400, 0x200000);
    if (boot_module_size(&module) != 0) {
        printf("FAIL boot_module_size reversed\n");
        failures++;
    }
}

static void expect_selected(const char *what, const BootInfo *info, const char *expected_name)
{
    const BootModule *found = boot_info_find_application(info);

    if (expected_name == NULL) {
        if (found != NULL) {
            printf("FAIL %s: selected \"%s\", expected none\n", what, found->name);
            failures++;
        }
        return;
    }

    if (found == NULL) {
        printf("FAIL %s: selected none, expected \"%s\"\n", what, expected_name);
        failures++;
        return;
    }

    expect_string(what, found->name, expected_name);
}

static void test_find_application(void)
{
    BootInfo info;
    memset(&info, 0, sizeof(info));

    expect_selected("no modules", &info, NULL);

    /* A lone module is the application whatever the bootloader called it. */
    set_module(&info.modules[0], "/tmp/build/fixture.bin", 0x200000, 0x200400);
    info.modules_len = 1;
    expect_selected("single module", &info, "/tmp/build/fixture.bin");

    set_module(&info.modules[0], "initrd.img", 0x200000, 0x200400);
    set_module(&info.modules[1], "APP.EXE", 0x300000, 0x300400);
    info.modules_len = 2;
    expect_selected("named among several", &info, "APP.EXE");

    set_module(&info.modules[1], "app.exe", 0x300000, 0x300400);
    expect_selected("case insensitive", &info, "app.exe");

    /* QEMU names a module after the host path it loaded it from. */
    set_module(&info.modules[1], "/workspace/build/tests/APP.EXE", 0x300000, 0x300400);
    expect_selected("path prefixed", &info, "/workspace/build/tests/APP.EXE");

    set_module(&info.modules[1], "APP.EXE --verbose", 0x300000, 0x300400);
    expect_selected("trailing arguments", &info, "APP.EXE --verbose");

    set_module(&info.modules[1], "other.bin", 0x300000, 0x300400);
    expect_selected("no match among several", &info, NULL);
}

int main(void)
{
    test_u32_to_hex8();
    test_u32_to_dec();
    test_strcasecmp();
    test_string_primitives();
    test_boot_module_size();
    test_find_application();

    if (failures != 0) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }

    printf("all host checks passed\n");

    return 0;
}
