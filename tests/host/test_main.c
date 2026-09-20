/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include <stdio.h>
#include <string.h>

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

int main(void)
{
    test_u32_to_hex8();
    test_u32_to_dec();
    test_strcasecmp();
    test_string_primitives();

    if (failures != 0) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }

    printf("all host checks passed\n");

    return 0;
}
